#include "bsp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void BSP_System_DelayMs(uint32_t ms) 
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

uint8_t* BSP_Memory_AllocatePSRAM(uint32_t size) 
{
    return (uint8_t*)heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}