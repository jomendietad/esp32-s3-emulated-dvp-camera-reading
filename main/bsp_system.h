#pragma once
#include <stdint.h>

void BSP_System_DelayMs(uint32_t ms);
uint8_t* BSP_Memory_AllocatePSRAM(uint32_t size);