#include "app.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void app_main(void) 
{
    // Initialize application logic and hardware
    App_Init();

    /* 
     * We create the main task pinned to CORE 1.
     * Core 0 will handle WiFi, TCP stack, and HTTP Server background tasks.
     * Core 1 will handle heavy Computer Vision and Frame Processing.
     */
    xTaskCreatePinnedToCore(
        (TaskFunction_t)App_Task, 
        "app_task", 
        8192, 
        NULL, 
        5, 
        NULL, 
        1
    );
}