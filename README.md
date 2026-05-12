# ESP32-S3 Facial Recognition & Biometric Access Control

Este repositorio contiene el firmware de alto rendimiento para un sistema de control de acceso biométrico basado en la placa **ESP32-S3 UNO N16R8**. El sistema procesa un flujo de video RGB565 inyectado vía TCP, utilizando una arquitectura multihilo para garantizar la estabilidad del streaming y la precisión del reconocimiento facial en tiempo real.

## Características Principales

### **Optimización Multicore (Dual-Core RTOS):**
* **Core 0:** Gestiona exclusivamente la conectividad (Stack Wi-Fi, Stack TCP/IP y Servidor Web). Esto evita latencias en la red causadas por el procesamiento de imagen.
* **Core 1:** Dedicado al motor de Visión Computacional (`app_cv`) y la captura de datos. Se eliminan los reinicios por Watchdog al aislar la carga computacional pesada.


### **Visión Computacional Ligera (`app_cv`):**
* Detección de rostros mediante análisis heurístico de color de piel.
* Reconocimiento facial basado en el cálculo de la Suma de Diferencias al Cuadrado (SSD) contra matrices de características de 10x10.


### **Retroalimentación Visual (LED RGB Inteligente):** Integración del LED direccionable WS2812 (GPIO 48) para indicar el estado del sistema sin necesidad de monitores externos:
* 🔵 **Azul:** Modo de entrenamiento (extrayendo características a NVS).
* 🟡 **Amarillo:** Rostro reconocido, esperando validación física del sensor PIR.
* 🟢 **Verde:** Acceso concedido (Biometría + Presencia confirmadas).
* 🔴 **Rojo:** Rostro desconocido o acceso denegado.


### **Validación Física (Anti-Spoofing):** Uso de sensor PIR (HC-SR501) para asegurar que el sujeto sea una entidad térmica real, evitando el bypass mediante fotografías.
* **Persistencia en NVS:** Almacenamiento seguro de plantillas faciales en la Flash de 16MB, persistentes a reinicios.
* **Seguridad Web:** Panel de monitoreo protegido con **HTTP Basic Authentication** (mbedtls) para los endpoints de streaming (`/raw`) y control (`/reset`).

## Arquitectura Modular de 3 Capas

El proyecto sigue un estándar de diseño estrictamente modular:

### 1. **BSP (Board Support Package):** Única capa con acceso a registros y librerías del fabricante.
* *Módulos:* `bsp_system`, `bsp_wifi`, `bsp_tcp`, `bsp_web`, `bsp_pir`, `bsp_storage`, `bsp_led` (control de `led_strip`).


### 2. **App (Business Logic):** Lógica de procesamiento y flujo de datos, agnóstica al hardware.
* *Módulos:* `app_dvp` (gestor de flujo de red), `app_cv` (motor de visión).


### 3. **Main:** Inicializa el hardware y lanza la tarea de aplicación anclada al Core 1 mediante `xTaskCreatePinnedToCore`.

## Requisitos de Hardware

* **MCU:** ESP32-S3 (8MB PSRAM / 16MB Flash).
* **Sensor PIR:** Conectado al **GPIO 4**.
* **LED RGB (Integrado):** WS2812 conectado al **GPIO 48**.
* **Estación de Video:** Computadora con Fedora Linux emitiendo flujo RAW RGB565 por TCP al puerto 5001.

## Configuración y Privacidad

Es indispensable crear el archivo `main/secrets.h` para habilitar la compilación:

```c
#pragma once
#define WIFI_SSID       "YOUR_SSID"
#define WIFI_PASS   "YOUR_PASSWORD"
#define FEDORA_SERVER_IP "TU_IP_DEL_SERVIDOR"
// Web Portal Credentials
#define WEB_USER "TU_USUARIO"
#define WEB_PASS "TU_CONTRASENA"

```

## Compilación y Despliegue

El proyecto utiliza **ESP-IDF v6.0.1**. Es necesario añadir la dependencia para el LED direccionable antes de compilar:

```bash
# Añadir componente de LED Strip
idf.py add-dependency "espressif/led_strip^3.0.0"

# Compilar y Flashear
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor

```

## Guía de Estados (Interfaz Visual y LED)

| Estado | Color LED | UI (Bounding Box) | Descripción |
| --- | --- | --- | --- |
| **Standby** | Apagado | Gris | Esperando conexión de streaming. |
| **Training** | Azul | Azul | Capturando mapa de características faciales. |
| **Waiting** | Amarillo | Amarillo ('W') | Rostro validado, esperando pulso del PIR. |
| **Granted** | Verde | Verde ('A') | Acceso concedido; relevador/seguro activado. |
| **Denied** | Rojo | Rojo ('U') | Rostro no coincide con la base de datos. |

## Autor

Desarrollado por **Johan Sebastian Mendieta Dilbert**. Este proyecto es una Prueba de Concepto (PoC) avanzada que integra procesamiento distribuido, seguridad de red y sistemas embebidos de tiempo real bajo estándares de ingeniería electrónica.