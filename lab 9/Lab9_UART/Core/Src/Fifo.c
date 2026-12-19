#include "Fifo.h"
static volatile uint8_t Buffer[32];
static volatile uint8_t PutIndex = 0;
static volatile uint8_t GetIndex = 0;
void Fifo_Init(void){
    PutIndex = 0;
    GetIndex = 0;
}
uint8_t Fifo_Put(uint8_t data){
    uint8_t NextIndex;
    NextIndex = (PutIndex + 1) % 32;
    if (NextIndex == GetIndex){
        return 0;
    }
    Buffer[PutIndex] = data;
    PutIndex = NextIndex;
    return 1;
}
uint8_t Fifo_Get(uint8_t *data){
    if (PutIndex == GetIndex){
        return 0;
    }
    *data = Buffer[GetIndex];
    GetIndex = (GetIndex + 1) % 32;
    return 1;
}
