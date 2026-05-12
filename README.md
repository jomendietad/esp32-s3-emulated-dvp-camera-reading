# ESP32-S3 Facial Recognition Access Control

Este repositorio contiene el firmware para un sistema de control de acceso biométrico basado en una placa de desarrollo ESP32-S3 UNO N16R8. El sistema recibe un flujo de video en bruto vía TCP desde un entorno Linux (Fedora), procesa los fotogramas en la memoria PSRAM y utiliza heurísticas de visión computacional pura en C para la detección y el reconocimiento facial, validando físicamente el acceso mediante un sensor PIR.

## Características Principales

*   **Flujo de Video en Tiempo Real:** Emulación de acceso directo a memoria (DMA) inyectando fotogramas RGB565 desde la red (TCP puro en el puerto 5001) directamente a la memoria externa PSRAM.
*   **Visión Computacional Ligera (`app_cv`):**
    *   Detección de rostros mediante análisis matemático heurístico de agrupaciones de color de piel.
    *   Reconocimiento facial basado en el cálculo de la Suma de Diferencias al Cuadrado (SSD) contra una matriz de características de 10x10.
*   **Validación Física de Dos Factores:** El sistema requiere tanto una coincidencia biométrica visual como la detección de movimiento térmico a través de un sensor PIR (HC-SR501) para conceder el acceso (previniendo *spoofing* con fotografías).
*   **Persistencia No Volátil (NVS):** Las plantillas faciales se escriben de manera segura en la memoria Flash interna de 16 MB, sobreviviendo a reinicios físicos y cortes de energía.
*   **Autenticación Web Segura:** Implementación de *HTTP Basic Authentication* (codificación Base64 mediante `mbedtls`) estructurada mediante *middleware* para proteger los endpoints de video (`/raw`) y administración (`/reset`) contra accesos no autorizados en la red local.
*   **Concurrencia y RTOS:** Implementación nativa con temporizadores no bloqueantes de FreeRTOS (`xTaskGetTickCount`) y directivas *Yield* (`vTaskDelay`) para maximizar los fotogramas por segundo (FPS) sin disparar el Watchdog Timer.

## Arquitectura Modular de 3 Capas

El proyecto sigue un estándar de codificación riguroso mediante una arquitectura modular de tres niveles, aislando el hardware de la lógica de negocio:

1.  **Capa BSP (Board Support Package):**
    *   Gestiona el hardware, las interfaces, la criptografía y la red. Es el único nivel autorizado para interactuar con los registros o utilizar bibliotecas nativas del fabricante de ESP-IDF.
    *   *Módulos:* `bsp_system`, `bsp_wifi`, `bsp_tcp`, `bsp_web`, `bsp_pir`, `bsp_storage`. Todo agrupado y expuesto a través de `bsp_placa.h`.
2.  **Capa App (Business Logic):**
    *   Contiene la inteligencia del sistema y el enrutamiento de red de alto nivel. Totalmente agnóstica al hardware.
    *   *Módulos:* `app_dvp` (controlador del flujo de red principal), `app_cv` (motor de visión computacional). Agrupados en `app.h`.
3.  **Capa Main:**
    *   Un archivo de entrada estrictamente limpio que incluye únicamente la capa de aplicación e inicializa el bucle infinito ejecutando `App_Init()` y `App_Task()`.

## Requisitos de Hardware

*   **Microcontrolador:** ESP32-S3 (Formato UNO N16R8).
*   **Sensor Físico:** Módulo HC-SR501 PIR (Señal de salida conectada al GPIO 4).
*   **Estación de Transmisión:** Computadora portátil ejecutando Fedora Linux con un script de Python que empaqueta y emite el flujo de la cámara web.

## Configuración y Privacidad

Para compilar el proyecto y evitar la filtración de credenciales en el control de versiones, es indispensable crear un archivo `secrets.h` en el directorio `main/`.

1. Copia el archivo de plantilla proporcionado:
   ```bash
   cp main/secrets.example.h main/secrets.h

2. Edita `main/secrets.h` con las credenciales reales de tu red, la IP de tu estación de transmisión y las credenciales de administrador para el portal web:
```c
#pragma once

// Wi-Fi Credentials
#define WIFI_SSID       "TU_RED"
#define WIFI_PASS       "TU_PASSWORD"

// Server Configuration
#define FEDORA_SERVER_IP "TU_IP_DEL_SERVIDOR"

// Web Portal Credentials
#define WEB_USER "TU_USUARIO"
#define WEB_PASS "TU_CONTRASENA"
```
## Compilación y Ejecución

El código fuente está diseñado para ser compilado bajo el entorno de **ESP-IDF v6.0.1**.

```bash
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor

```

## Guía de Interfaz Visual

1. **Seguridad de Acceso:** Al ingresar a la IP asignada a la placa, el navegador desplegará una solicitud nativa de autenticación. Ingrese el usuario y contraseña definidos en el archivo de configuración.
2. **Fase de Registro (Caja Azul):** Al encender con la memoria NVS vacía, colóquese frente a la lente. El sistema extraerá un mapa de características y lo fijará en la memoria Flash.
3. **Fase de Reconocimiento:**
* **Caja Amarilla ('W' - Esperando):** Se reconoce el rostro visualmente, pero el sensor PIR no registra alteración térmica (presencia física no validada).
* **Caja Verde ('A' - Acceso):** Rostro conocido y movimiento físico confirmado. Acceso concedido.
* **Caja Roja ('U' - Desconocido):** La Suma de Diferencias al Cuadrado (SSD) supera el umbral matemático permitido.


4. **Restablecimiento Administrativo:** Para forzar el aprendizaje de un nuevo rostro, presione el botón "Retrain Face" en el portal web autenticado. Esto desencadenará el borrado asíncrono de la memoria Flash.

## Autor

Desarrollado por Johan Sebastian Mendieta Dilbert como un proyecto de prueba de concepto abarcando diseño de sistemas embebidos, procesamiento digital de imágenes en C, redes TCP en bruto, seguridad web y arquitecturas RTOS de alta eficiencia.