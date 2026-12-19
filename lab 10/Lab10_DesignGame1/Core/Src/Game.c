#include "Game.h"
#include "main.h"
#include "ST7735.h"
#include "GameArt.h"
#include "Button.h"
#include "Sound.h"

/* Source images are compiled into GameArt.h, with RGB565 color on the wire. */
#define UI_DARK          0x38E5U
#define UI_PANEL         0xFFF6U
#define UI_ACCENT        0xF4C5U
#define UI_GREEN         0x7668U
#define UI_BAR_BG        0xDEE9U
#define UI_HUD           0x3D36U
#define BAR_LEFT         23
#define BAR_Y            98
#if ST7735_WIDTH != ART_WIDTH || ST7735_HEIGHT != ART_HEIGHT
#error "Select the 128 x 160 portrait display."
#endif
#define GAME_TOP         16
#define GAME_BOTTOM      148
#define BIRD_X           23
#define BIRD_WIDTH       ART_BIRD_WIDTH
#define BIRD_HEIGHT      ART_BIRD_HEIGHT
#define BIRD_START_Y     70
#define Q8_SCALE         256
#define GRAVITY_Q8       72
#define FLAP_VEL_Q8      (-1000)
#define MAX_FALL_VEL_Q8  1280
#define GATE_COUNT       2
#define GATE_WIDTH       ART_GATE_WIDTH
#define GAP_HEIGHT       56
#define GATE_SPACING     76
#define SPEED_MIN_Q8     256U
#define SPEED_MAX_Q8     768U
#define ADC_MAX_RAW      4095U
#define GAME_FPS         30U
#define SPEED_BAR_WIDTH  82U
#define GAP_MIN_TOP      30
#define GAP_MAX_TOP      78
#define STRIP_ROWS       8

typedef struct
{
    int16_t x;
    int16_t gapTop;
    uint8_t scored;
} Gate;

static GameState state = GAME_READY;
static int32_t birdY_Q8;
static int32_t birdV_Q8;
static uint8_t birdFrame;
static uint8_t wingTick;
static Gate gates[GATE_COUNT];
static uint16_t score;
static uint16_t bestScore; /* Session record, not stored in flash */

/* Latest ADC sample, selected speed and locked round speed */
static uint16_t latestAdc = 2048U;
static uint16_t activeSpeedQ8 = 512U;
static uint16_t speedRemainderQ8;
static int16_t lastMenuFill = -1;
static int16_t lastMenuPps = -1;
static uint32_t rngState = 1U;
static uint8_t seeded;
static uint8_t strip[ST7735_WIDTH * STRIP_ROWS * 2];

/* The LCD accepts RGB565 pixels as high byte, then low byte. */
static inline void PutPixel(uint8_t *dst, uint16_t color)
{
    dst[0] = (uint8_t)(color >> 8);
    dst[1] = (uint8_t)color;
}

static inline uint16_t BackgroundPixel(int16_t x, int16_t y)
{
    uint8_t packed = artBgRows[artBgRowIndex[y]][x >> 1];
    return artBgPalette[(x & 1) ? (packed & 15U) : (packed >> 4)];
}

/* Draw a small clipped strip at a time; never allocate a full framebuffer.
 * First restore the scenery, then composite gates and transparent bird. */
static void RenderRegion(int16_t x0, int16_t y0,
                         int16_t x1, int16_t y1, uint8_t drawObjects)
{
    if (x0 < 0) x0 = 0;
    if (x1 > ST7735_WIDTH) x1 = ST7735_WIDTH;
    if (y0 < 0) y0 = 0;
    if (y1 > ST7735_HEIGHT) y1 = ST7735_HEIGHT;
    if (x0 >= x1 || y0 >= y1) return;

    int16_t width = x1 - x0;
    int16_t birdY = birdY_Q8 / Q8_SCALE;

    for (int16_t row = y0; row < y1; )
    {
        int16_t h = y1 - row;
        if (h > STRIP_ROWS) h = STRIP_ROWS;

        for (int16_t y = row; y < row + h; y++)
        {
            uint8_t *dst = strip + (y - row) * width * 2;
            const uint8_t *bg = artBgRows[artBgRowIndex[y]];

            /* Decode two pixels at a time when the region starts aligned. */
            int16_t x = x0;
            uint8_t *out = dst;
            if (x & 1)
            {
                PutPixel(out, artBgPalette[bg[x >> 1] & 15U]);
                x++;
                out += 2;
            }
            for (; x + 1 < x1; x += 2, out += 4)
            {
                uint8_t p = bg[x >> 1];
                PutPixel(out, artBgPalette[p >> 4]);
                PutPixel(out + 2, artBgPalette[p & 15U]);
            }
            if (x < x1)
                PutPixel(out, artBgPalette[bg[x >> 1] >> 4]);

            if (!drawObjects || y < GAME_TOP || y >= GAME_BOTTOM)
                continue;

            /* Overlay the gate tile only on its solid parts. */
            for (uint8_t i = 0; i < GATE_COUNT; i++)
            {
                const Gate *g = &gates[i];
                int16_t left = g->x > x0 ? g->x : x0;
                int16_t right = g->x + GATE_WIDTH;
                if (right > x1) right = x1;
                int16_t gapBottom = g->gapTop + GAP_HEIGHT;
                if (left >= right || (y >= g->gapTop && y < gapBottom))
                    continue;

                const uint16_t *tile = artGateBody[y % ART_GATE_TILE_HEIGHT];
                if (y < g->gapTop && y >= g->gapTop - ART_GATE_TIP_HEIGHT)
                    tile = artGateTip[y - (g->gapTop - ART_GATE_TIP_HEIGHT)];
                else if (y >= gapBottom && y < gapBottom + ART_GATE_TIP_HEIGHT)
                    tile = artGateTip[ART_GATE_TIP_HEIGHT - 1 - (y - gapBottom)];

                out = dst + (left - x0) * 2;
                for (x = left; x < right; x++, out += 2)
                {
                    uint16_t c = tile[x - g->x];
                    if (c != 0xFFFFU) PutPixel(out, c);
                }
            }

            /* Index zero is transparent; no solid background behind bird. */
            if (y >= birdY && y < birdY + BIRD_HEIGHT)
            {
                int16_t left = BIRD_X > x0 ? BIRD_X : x0;
                int16_t right = BIRD_X + BIRD_WIDTH;
                if (right > x1) right = x1;
                if (left < right)
                {
                    const uint8_t *pixels = artBird[birdFrame][y - birdY];
                    out = dst + (left - x0) * 2;
                    for (x = left; x < right; x++, out += 2)
                    {
                        uint8_t p = pixels[x - BIRD_X];
                        if (p != 0) PutPixel(out, artBirdPalette[p]);
                    }
                }
            }
        }

        ST7735_DrawImage(x0, row, width, h, strip);
        row += h;
    }
}

static void DrawRegion(int16_t x0, int16_t y0,
                       int16_t x1, int16_t y1)
{
    if (y0 < GAME_TOP) y0 = GAME_TOP;
    if (y1 > GAME_BOTTOM) y1 = GAME_BOTTOM;
    RenderRegion(x0, y0, x1, y1, 1);
}

static void DrawPanel(uint16_t x, uint16_t y,
                      uint16_t w, uint16_t h)
{
    ST7735_FillRect(x, y, w, h, UI_DARK);
    ST7735_FillRect(x + 2, y + 2, w - 4, h - 4, UI_PANEL);
}

/* All labels share a packed 16-row uppercase font. Draw just once
 * on state change, in strips using the existing LCD buffer. */
static int LetterWidth(char ch, uint8_t title)
{
    if (ch == ' ') return title ? 5 : 3;
    if (ch == 'M' || ch == 'W') return title ? 16 : 13;
    return title ? 10 : 8;
}

static void DrawWord(int center, int top, const char *text, uint8_t title)
{
    int height = title ? 20 : 16;
    int spacing = title ? 2 : 1;
    int width = -spacing;
    for (const char *p = text; *p; ++p)
        width += LetterWidth(*p, title) + spacing;
    int left = center - width / 2;
    if (width <= 0 || left < 0 || left + width > ART_WIDTH ||
        top < 0 || top + height > ART_HEIGHT) return;

    for (int start = 0; start < height; start += STRIP_ROWS)
    {
        int h = height - start;
        if (h > STRIP_ROWS) h = STRIP_ROWS;
        for (int j = 0; j < h; j++)
        {
            int row = (2 * (start + j) + 1) * 16 / (2 * height);
            uint16_t face = title && row >= 11 ? 0xFE4AU : ST7735_WHITE;
            uint8_t *dst = strip + j * width * 2;
            int at = 0;
            for (const char *p = text; *p; ++p)
            {
                int w = LetterWidth(*p, title);
                int sourceWidth = LetterWidth(*p, 0);
                uint32_t bits = (*p >= 'A' && *p <= 'Z')
                    ? artLetters[*p - 'A'][row] : 0;
                for (int x = 0; x < w; x++)
                {
                    int col = (2*x + 1) * sourceWidth / (2*w);
                    unsigned v = (bits >> (2*col)) & 3U;
                    uint16_t c = v == 1 ? UI_DARK : v == 2 ? face : UI_PANEL;
                    PutPixel(dst + 2*at++, c);
                }
                if (p[1])
                    for (int k = 0; k < spacing; k++)
                        PutPixel(dst + 2*at++, UI_PANEL);
            }
        }
        ST7735_DrawImage(left, top + start, width, h, strip);
    }
}

/* The logo is packed as four 2-bit samples per byte. */
static void DrawLogo(void)
{
    enum { X = (ART_WIDTH - ART_LOGO_W) / 2, Y = 15 };
    for (int start = 0; start < ART_LOGO_H; start += STRIP_ROWS)
    {
        int h = ART_LOGO_H - start;
        if (h > STRIP_ROWS) h = STRIP_ROWS;
        uint8_t *out = strip;
        for (int j = start; j < start + h; j++)
            for (int i = 0; i < ART_LOGO_W; i++, out += 2)
            {
                uint8_t index = (artLogo[j][i/4] >> (6 - 2*(i%4))) & 3U;
                PutPixel(out, index == 1 ? UI_DARK :
                         index == 2 ? ST7735_WHITE : BackgroundPixel(X+i, Y+j));
            }
        ST7735_DrawImage(X, Y + start, ART_LOGO_W, h, strip);
    }
}

/* Render a centered score in a fixed rectangle, including blank margins.
 * Refreshing that rectangle also erases the last value when its width changes. */
static void DrawNumber(int center, int top, int width, unsigned value,
                       uint16_t bg, uint8_t compact)
{
    int height = compact ? 16 : 20;
    uint8_t d[4];
    int n = 0, total = 0;
    do {
        d[n] = value % 10U;
        value /= 10U;
        total += (d[n] == 1 ? (compact ? 8 : 10) : (compact ? 12 : 15));
        n++;
    } while (value && n < 4);
    total += (n - 1) * 2;
    if (total > width || width * height > (int)(sizeof strip / 2U)) return;

    for (int i = 0; i < width * height; i++) PutPixel(strip + 2*i, bg);
    int x = (width - total) / 2;
    for (int i = n-1; i >= 0; i--)
    {
        int srcW = d[i] == 1 ? 10 : 15;
        int w = compact ? (srcW * 4 / 5) : srcW;
        for (int j = 0; j < height; j++)
        {
            /* Keep the narrow stroke rows/columns when fitting the 16px HUD. */
            static const uint8_t rows[16] = {0,1,3,4,5,6,7,9,10,11,12,13,14,16,18,19};
            static const uint8_t cols[12] = {0,1,2,4,5,6,7,8,10,12,13,14};
            static const uint8_t thin[8] = {0,1,2,3,4,6,8,9};
            const uint16_t *mask = artDigits[d[i]][compact ? rows[j] : j];
            for (int k = 0; k < w; k++)
            {
                int sx = compact ? (srcW == 10 ? thin[k] : cols[k]) : k;
                uint16_t bit = 1U << sx;
                if ((mask[0] | mask[1]) & bit)
                    PutPixel(strip + 2*(j*width+x+k),
                             (mask[0] & bit) ? UI_DARK : ST7735_WHITE);
            }
        }
        x += w + 2;
    }
    ST7735_DrawImage(center - width/2, top, width, height, strip);
}

static void DrawPreviewBird(uint16_t x, uint16_t y)
{
    for (uint16_t j = 0; j < BIRD_HEIGHT; j++)
        for (uint16_t i = 0; i < BIRD_WIDTH; i++)
        {
            uint8_t p = artBird[0][j][i];
            uint16_t c = p ? artBirdPalette[p] : BackgroundPixel(x+i, y+j);
            PutPixel(strip + (j * BIRD_WIDTH + i) * 2U, c);
        }
    ST7735_DrawImage(x, y, BIRD_WIDTH, BIRD_HEIGHT, strip);
}

/* Continuous speed mapping: 30 to 90 pixels per second */
static uint16_t MapSpeedQ8(uint16_t raw)
{
    if (raw > ADC_MAX_RAW)
        raw = ADC_MAX_RAW;

    return SPEED_MIN_Q8 +
        ((uint32_t)raw * (SPEED_MAX_Q8 - SPEED_MIN_Q8) +
         ADC_MAX_RAW / 2U) / ADC_MAX_RAW;
}

static void DrawMenuSpeed(void)
{
    int16_t pps = (MapSpeedQ8(latestAdc) * GAME_FPS + 128U) / 256U;
    int16_t fill = ((uint32_t)latestAdc * SPEED_BAR_WIDTH +
                    ADC_MAX_RAW / 2U) / ADC_MAX_RAW;
    if (pps != lastMenuPps)
    {
        DrawNumber(85, 73, 36, pps, UI_PANEL, 0);
        lastMenuPps = pps;
    }
    if (lastMenuFill < 0)
    {
        ST7735_FillRect(BAR_LEFT, BAR_Y, SPEED_BAR_WIDTH, 5, UI_BAR_BG);
        lastMenuFill = 0;
    }
    if (fill > lastMenuFill)
        ST7735_FillRect(BAR_LEFT + lastMenuFill, BAR_Y,
                        fill - lastMenuFill, 5, UI_GREEN);
    else if (fill < lastMenuFill)
        ST7735_FillRect(BAR_LEFT + fill, BAR_Y,
                        lastMenuFill - fill, 5, UI_BAR_BG);
    lastMenuFill = fill;
}

static void ShowReadyScreen(void)
{
    state = GAME_READY;
    RenderRegion(0, 0, ST7735_WIDTH, ST7735_HEIGHT, 0);
    DrawLogo();
    DrawPreviewBird((ST7735_WIDTH - BIRD_WIDTH) / 2, 48);
    DrawPanel(14, 68, 100, 41);
    DrawWord(43, 75, "SPEED", 0);
    ST7735_FillRect(BAR_LEFT-1, BAR_Y-1, SPEED_BAR_WIDTH+2, 7, UI_DARK);
    lastMenuFill = -1;
    lastMenuPps = -1;
    DrawMenuSpeed();
}

void Game_SetSpeedFromADC(uint16_t raw)
{
    if (raw > ADC_MAX_RAW)
        raw = ADC_MAX_RAW;

    latestAdc = raw;

    if (state == GAME_READY)
        DrawMenuSpeed();
}

static int16_t NewGap(int16_t previous)
{
    int16_t low = previous - 24;
    int16_t high = previous + 24;
    if (low < GAP_MIN_TOP) low = GAP_MIN_TOP;
    if (high > GAP_MAX_TOP) high = GAP_MAX_TOP;

    rngState = rngState * 1664525U + 1013904223U;
    return low + ((rngState >> 16) % (uint32_t)(high - low + 1));
}

static void ResetObjects(void)
{
    score = 0;
    birdY_Q8 = BIRD_START_Y * Q8_SCALE;
    birdV_Q8 = 0;
    birdFrame = 0;
    wingTick = 0;

    gates[0] = (Gate){104, NewGap(54), 0};
    gates[1] = (Gate){104 + GATE_SPACING,
                     NewGap(gates[0].gapTop), 0};
}

static void DrawGateArea(const Gate *g, int16_t x0, int16_t x1)
{
    DrawRegion(x0, GAME_TOP, x1, g->gapTop);
    DrawRegion(x0, g->gapTop + GAP_HEIGHT, x1, GAME_BOTTOM);
}

static void DrawGateMovement(const Gate *old, const Gate *now)
{
    if (now->x == old->x && now->gapTop == old->gapTop)
        return;

    if (now->x < old->x && now->gapTop == old->gapTop)
    {
        DrawGateArea(now, now->x, old->x + GATE_WIDTH);
    }
    else
    {
        DrawGateArea(old, old->x, old->x + GATE_WIDTH);
        DrawGateArea(now, now->x, now->x + GATE_WIDTH);
    }
}

static void DrawScoreValues(void)
{
    /* No label or leading zeros. The value stays in its reserved 16-pixel band. */
    int w = (score < 10 ? 12 : score < 100 ? 26 : score < 1000 ? 40 : 54);
    DrawNumber(64, 0, w, score, UI_HUD, 1);
}

static void DrawFullScene(void)
{
    RenderRegion(0, GAME_TOP, ST7735_WIDTH, ST7735_HEIGHT, 1);
    ST7735_FillRect(0, 0, ST7735_WIDTH, GAME_TOP, UI_HUD);
    DrawScoreValues();
}

#define PAUSE_X 20
#define PAUSE_Y 61
#define PAUSE_W 88
#define PAUSE_H 30

static void DrawPausePanel(void)
{
    DrawPanel(PAUSE_X, PAUSE_Y, PAUSE_W, PAUSE_H);
    DrawWord(64, 66, "PAUSED", 1);
}

static void DrawGameOverPanel(void)
{
    DrawPanel(6, 39, 116, 82);
    DrawWord(64, 43, "GAME OVER", 1);
    ST7735_FillRect(13, 65, 102, 1, UI_ACCENT);
    DrawWord(34, 70, "SCORE", 0);
    DrawWord(34, 95, "BEST", 0);
    DrawNumber(88, 70, 56, score, UI_PANEL, 1);
    DrawNumber(88, 95, 56, bestScore, UI_PANEL, 1);
}

static void StartRound(void)
{
    if (!seeded)
    {
        rngState = HAL_GetTick() ^ (uint32_t)SysTick->VAL;
        seeded = 1;
    }
    ResetObjects();

    /* Latch speed once: pot changes do not affect this round. */
    activeSpeedQ8 = MapSpeedQ8(latestAdc);
    speedRemainderQ8 = 0U;

    state = GAME_PLAYING;
    birdV_Q8 = FLAP_VEL_Q8;
    DrawFullScene();
    Sound_Play(SOUND_FLAP);
}

void Game_Init(void)
{
    ShowReadyScreen();
}

void Game_HandleButtons(uint8_t events)
{
    if (events & BUTTON_PAUSE_EVENT)
    {
        if (state == GAME_PLAYING)
        {
            state = GAME_PAUSED;
            Sound_Stop();
            DrawPausePanel();
            return;
        }
        if (state == GAME_PAUSED)
        {
            state = GAME_PLAYING;
            DrawRegion(PAUSE_X, PAUSE_Y, PAUSE_X + PAUSE_W, PAUSE_Y + PAUSE_H);
            return;
        }
    }

    if (events & BUTTON_FLAP_EVENT)
    {
        if (state == GAME_READY)
            StartRound();
        else if (state == GAME_OVER)
            ShowReadyScreen();
        else if (state == GAME_PLAYING)
        {
            birdV_Q8 = FLAP_VEL_Q8;
            Sound_Play(SOUND_FLAP);
        }
    }
}

static uint8_t GateCollision(int16_t birdY)
{
    int16_t left = BIRD_X + 4;
    int16_t right = BIRD_X + BIRD_WIDTH - 4;
    int16_t top = birdY + 2;
    int16_t bottom = birdY + BIRD_HEIGHT - 2;

    for (uint8_t i = 0; i < GATE_COUNT; i++)
    {
        Gate *g = &gates[i];
        if (left < g->x + GATE_WIDTH &&
            right > g->x &&
            (top < g->gapTop ||
             bottom > g->gapTop + GAP_HEIGHT))
            return 1;
    }
    return 0;
}

void Game_Update(void)
{
    if (state != GAME_PLAYING) return;

    int16_t oldY = birdY_Q8 / Q8_SCALE;
    Gate oldGates[GATE_COUNT] = {gates[0], gates[1]};
    uint8_t hit = 0;
    uint8_t point = 0;

    birdV_Q8 += GRAVITY_Q8;
    if (birdV_Q8 > MAX_FALL_VEL_Q8)
        birdV_Q8 = MAX_FALL_VEL_Q8;
    birdY_Q8 += birdV_Q8;

    if (birdY_Q8 <= GAME_TOP * Q8_SCALE)
    {
        birdY_Q8 = GAME_TOP * Q8_SCALE;
        hit = 1;
    }
    if (birdY_Q8 >= (GAME_BOTTOM - BIRD_HEIGHT) * Q8_SCALE)
    {
        birdY_Q8 = (GAME_BOTTOM - BIRD_HEIGHT) * Q8_SCALE;
        hit = 1;
    }

    int16_t newY = birdY_Q8 / Q8_SCALE;
    /* Two wing poses, animated independently of the physics. */
    wingTick = (wingTick + 1U) & 7U;
    birdFrame = wingTick >> 2;

    /* Fractional speed accumulator, shared by both gates. */
    speedRemainderQ8 += activeSpeedQ8;
    int16_t step = speedRemainderQ8 / Q8_SCALE;
    speedRemainderQ8 %= Q8_SCALE;

    for (uint8_t i = 0; i < GATE_COUNT; i++)
        gates[i].x -= step;
    for (uint8_t i = 0; i < GATE_COUNT; i++)
    {
        if (gates[i].x + GATE_WIDTH <= 0)
        {
            uint8_t other = 1U - i;
            gates[i].x = gates[other].x + GATE_SPACING;
            gates[i].gapTop = NewGap(gates[other].gapTop);
            gates[i].scored = 0;
        }
    }

    if (GateCollision(newY)) hit = 1;
    if (!hit)
    {
        for (uint8_t i = 0; i < GATE_COUNT; i++)
        {
            if (!gates[i].scored &&
                gates[i].x + GATE_WIDTH <= BIRD_X + 1)
            {
                gates[i].scored = 1;
                if (score < 9999) score++;
                if (score > bestScore) bestScore = score;
                point = 1;
            }
        }
    }

    if (hit)
    {
        state = GAME_OVER;
        birdV_Q8 = 0;
        Sound_Play(SOUND_HIT);
    }
    else if (point)
        Sound_Play(SOUND_SCORE);

    for (uint8_t i = 0; i < GATE_COUNT; i++)
        DrawGateMovement(&oldGates[i], &gates[i]);

    int16_t y0 = oldY < newY ? oldY : newY;
    int16_t y1 = oldY > newY ? oldY : newY;
    DrawRegion(BIRD_X, y0, BIRD_X + BIRD_WIDTH, y1 + BIRD_HEIGHT);

    if (point) DrawScoreValues();
    if (hit) DrawGameOverPanel();
}
