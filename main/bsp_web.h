#pragma once
#include <stdint.h>
#include <stddef.h>

// Definir un tipo para la función de callback
typedef void (*BSP_Web_ResetCallback_t)(void);

// Ahora la inicialización recibe las credenciales
void BSP_Web_Init(BSP_Web_ResetCallback_t reset_cb, const char* username, const char* password);
void BSP_Web_UpdateFrame(const uint8_t* new_frame, size_t length);