#include "app_dvp.h"
#include "app_cv.h"
#include "bsp_placa.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stddef.h>
#include "secrets.h"

#define FEDORA_TCP_PORT  5001
#define FRAME_WIDTH      160
#define FRAME_HEIGHT     120
#define FRAME_SIZE       (FRAME_WIDTH * FRAME_HEIGHT * 2) // 38400 bytes

// Interval for connection retries (in milliseconds)
#define RECONNECT_INTERVAL_MS 1000

static uint8_t* rx_buffer = NULL;
static uint32_t last_conn_attempt_ticks = 0;

void App_Init(void) 
{
    // 1. Initialize WiFi network
    BSP_WiFi_Init();
    
    // 2. Initialize web server with the reset callback
    BSP_Web_Init(App_CV_ResetMemory, WEB_USER, WEB_PASS);
    
    // 3. Initialize PIR sensor
    BSP_PIR_Init();
    
    // 4. Initialize LED
    BSP_LED_Init();

    // 5. Allocate PSRAM memory
    rx_buffer = BSP_Memory_AllocatePSRAM(FRAME_SIZE);
}

void App_Task(void) 
{
    // Check network and memory. If not ready, yield and return immediately.
    if (!BSP_WiFi_IsConnected() || rx_buffer == NULL) 
    {
        vTaskDelay(pdMS_TO_TICKS(10));
        return;
    }

    uint32_t current_ticks = xTaskGetTickCount();
    uint32_t interval_ticks = pdMS_TO_TICKS(RECONNECT_INTERVAL_MS);

    // Non-blocking timer: Only attempt to connect if the interval has passed
    if ((current_ticks - last_conn_attempt_ticks) > interval_ticks) 
    {
        last_conn_attempt_ticks = current_ticks;
        
        BSP_TCP_SocketHandle_t sock = BSP_TCP_Connect(FEDORA_SERVER_IP, FEDORA_TCP_PORT);
        
        if (sock >= 0) 
        {
            // Successfully connected. Process the video stream continuously.
            while (1) 
            {
                uint16_t sync_word = 0;
                uint32_t payload_size = 0;
                
                // Emulate VSYNC
                if (!BSP_TCP_ReadExact(sock, (uint8_t*)&sync_word, 2)) break;
                
                if (sync_word == 0xAA55) 
                {
                    if (!BSP_TCP_ReadExact(sock, (uint8_t*)&payload_size, 4)) break;
                    
                    if (payload_size == FRAME_SIZE) 
                    {
                        // Emulate DMA
                        if (BSP_TCP_ReadExact(sock, rx_buffer, payload_size)) 
                        {
                            bool motion_detected = BSP_PIR_IsMotionDetected();
                            
                            // Process frame via Computer Vision
                            App_CV_ProcessFrame(rx_buffer, FRAME_WIDTH, FRAME_HEIGHT, motion_detected);
                            
                            // Send to Web Server
                            BSP_Web_UpdateFrame(rx_buffer, payload_size);
                        }
                        else break;
                    }
                }
                
                // --- RTOS Yield (Crucial for high-speed loops) ---
                // Pauses this specific task for 1 tick (1ms) to let the WiFi stack, 
                // the HTTP server, and the Watchdog Timer execute. 
                // This prevents the ESP32 from crashing while maintaining high FPS.
                vTaskDelay(pdMS_TO_TICKS(1));
            }
            BSP_TCP_Close(sock);
        }
    }
    else
    {
        // If the interval hasn't passed, yield CPU to prevent a tight blocking loop
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}