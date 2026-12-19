/*
 * Sound.h
 *
 *  Created on: Dec 19, 2026
 *      Author: ADMIN
 */

#ifndef INC_SOUND_H_
#define INC_SOUND_H_

#include <stdint.h>

typedef enum
{
    SOUND_FLAP,
    SOUND_SCORE,
    SOUND_HIT
} SoundEffect;

void Sound_Init(void);
void Sound_Play(SoundEffect effect);
void Sound_Stop(void);
void Sound_Tick(void);



#endif /* INC_SOUND_H_ */
