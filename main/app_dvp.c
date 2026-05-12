#include "app_dvp.h"
#include "app_cv.h"
#include "bsp_placa.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "secrets.h"
#include <stddef.h>

#define FEDORA_TCP_PORT  5001
#define FRAME_WIDTH      160
#define FRAME_HEIGHT     120
#define FRAME_SIZE       (FRAME_WIDTH * FRAME_HEIGHT * 2)
#define RECONNECT_INTERVAL_MS 1000

static uint8_t* rx_buffer = NULL;
static uint32_t last_conn_attempt_ticks = 0;

void App_Init(void) {
    BSP_WiFi_Init();
    BSP_Web_Init(App_CV_ResetMemory, WEB_USER, WEB_PASS);
    BSP_PIR_Init();
    BSP_LED_Init();
    rx_buffer = BSP_Memory_AllocatePSRAM(FRAME_SIZE);
}

// Esta función es el punto de entrada de una Task, NUNCA debe retornar.
void App_Task(void) {
    
    // Bucle maestro de la tarea
    while(1) {
        
        // 1. Verificación de estado inicial
        if (!BSP_WiFi_IsConnected() || rx_buffer == NULL) {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue; // En lugar de return, usamos continue para reintentar
        }

        uint32_t current_ticks = xTaskGetTickCount();
        
        // 2. Lógica de reconexión no bloqueante
        if ((current_ticks - last_conn_attempt_ticks) > pdMS_TO_TICKS(RECONNECT_INTERVAL_MS)) {
            last_conn_attempt_ticks = current_ticks;
            
            BSP_TCP_SocketHandle_t sock = BSP_TCP_Connect(FEDORA_SERVER_IP, FEDORA_TCP_PORT);
            
            if (sock >= 0) {
                // Bucle de streaming (se rompe si se cae el socket)
                while (1) {
                    uint16_t sync_word = 0;
                    uint32_t payload_size = 0;
                    
                    if (!BSP_TCP_ReadExact(sock, (uint8_t*)&sync_word, 2)) break;
                    
                    if (sync_word == 0xAA55) {
                        if (!BSP_TCP_ReadExact(sock, (uint8_t*)&payload_size, 4)) break;
                        
                        if (payload_size == FRAME_SIZE) {
                            if (BSP_TCP_ReadExact(sock, rx_buffer, payload_size)) {
                                bool motion = BSP_PIR_IsMotionDetected();
                                App_CV_ProcessFrame(rx_buffer, FRAME_WIDTH, FRAME_HEIGHT, motion);
                                BSP_Web_UpdateFrame(rx_buffer, payload_size);
                            } else {
                                break; 
                            }
                        }
                    }
                    // Yield de cortesía para el sistema (Core 0)
                    vTaskDelay(pdMS_TO_TICKS(5));
                }
                BSP_TCP_Close(sock);
            }
        }

        // 3. Yield obligatorio al final del bucle maestro
        // Esto permite que otras tareas de igual prioridad respiren si no hay conexión
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}