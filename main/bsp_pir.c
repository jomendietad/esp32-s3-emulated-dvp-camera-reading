#include "bsp_pir.h"
#include "driver/gpio.h"

// Define the GPIO pin where the PIR sensor 'OUT' pin is connected.
// Adjust this according to your physical wiring.
#define PIR_GPIO_PIN GPIO_NUM_4

void BSP_PIR_Init(void) 
{
    // Configure the GPIO pin as an input
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << PIR_GPIO_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE, // Prevents floating values
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);
}

bool BSP_PIR_IsMotionDetected(void) 
{
    // HC-SR501 outputs HIGH (1) when motion is detected
    return (gpio_get_level(PIR_GPIO_PIN) == 1);
}