#include "Packet.h"
static uint8_t Buffer[8];
static uint8_t Index = 0;
void Packet_Init(void){
    Index = 0;
}
uint8_t Packet_Feed(uint8_t data, uint32_t *position){
    if (data == '<'){
        Index = 0;
    }
    else if (Index == 0){
        return 0;
    }
    Buffer[Index++] = data;
    if (Index < 8){
        return 0;
    }
    Index = 0;
    if (Buffer[2] != '.' ||Buffer[6] != '>' ||Buffer[7] != '\n'){
        return 0;
    }
    uint32_t value = 0;
    for (uint8_t i = 1; i <= 5; i++){
        if (i == 2)
            continue;
        if (Buffer[i] < '0' || Buffer[i] > '9')
            return 0;
        value = value * 10 + (Buffer[i] - '0');
    }
    *position = value;
    return 1;
}
