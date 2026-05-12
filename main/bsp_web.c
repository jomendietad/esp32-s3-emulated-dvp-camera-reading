#include "bsp_web.h"
#include "bsp_system.h"
#include "esp_http_server.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "mbedtls/base64.h"
#include <string.h>
#include <stdio.h>

static uint8_t* web_frame_buffer = NULL;
static size_t web_frame_length = 0;
static SemaphoreHandle_t frame_mutex = NULL;
static BSP_Web_ResetCallback_t g_reset_callback = NULL;

/* 
 * Aumentamos el tamaño a 256 para evitar errores de truncamiento 
 * y dar espacio de sobra al prefijo "Basic " + el hash Base64.
 */
static char expected_auth_header[256] = {0};

static bool web_client_waiting = false;

static const char* HTML_CANVAS_PAGE = 
    "<!DOCTYPE html><html><head><title>ESP32 RAW DVP</title></head>"
    "<body style=\"background:#222; color:white; text-align:center; font-family:sans-serif;\">"
    "<h2>Access Control Monitor</h2>"
    "<canvas id=\"c\" style=\"border:2px solid #555; transform:scale(2); transform-origin:top center; margin-bottom: 200px;\"></canvas>"
    "<br>"
    "<button onclick=\"resetFace()\" style=\"padding:15px 30px; font-size:18px; cursor:pointer; background-color:#d9534f; color:white; border:none; border-radius:5px;\">Retrain Face</button>"
    "<script>"
    "const cvs=document.getElementById('c'), ctx=cvs.getContext('2d');"
    "cvs.width=160; cvs.height=120;"
    "const img=ctx.createImageData(160, 120);"
    "async function fetchFrame(){"
    "  try{"
    "    const res=await fetch('/raw');"
    "    if(res.status !== 200) throw new Error();"
    "    const buf=await res.arrayBuffer();"
    "    const view=new DataView(buf);"
    "    let ptr=0;"
    "    for(let i=0; i<19200; i++){"
    "      let px=view.getUint16(ptr, true); ptr+=2;"
    "      let r=(px>>11)&0x1F, g=(px>>5)&0x3F, b=px&0x1F;"
    "      img.data[i*4+0]=(r<<3)|(r>>2);"
    "      img.data[i*4+1]=(g<<2)|(g>>4);"
    "      img.data[i*4+2]=(b<<3)|(b>>2);"
    "      img.data[i*4+3]=255;"
    "    }"
    "    ctx.putImageData(img,0,0);"
    "  }catch(e){}"
    "  setTimeout(fetchFrame, 50);"
    "}"
    "function resetFace() {"
    "  fetch('/reset').then(() => alert('Memory cleared. Please look at the camera.'));"
    "}"
    "fetchFrame();"
    "</script></body></html>";

static esp_err_t check_auth(httpd_req_t *req) {
    char auth_hdr[256] = {0};
    esp_err_t res = httpd_req_get_hdr_value_str(req, "Authorization", auth_hdr, sizeof(auth_hdr));
    if (res == ESP_OK && strcmp(auth_hdr, expected_auth_header) == 0) return ESP_OK;
    
    httpd_resp_set_status(req, "401 Unauthorized");
    httpd_resp_set_hdr(req, "WWW-Authenticate", "Basic realm=\"ESP32 Access Control\"");
    httpd_resp_send(req, NULL, 0);
    return ESP_FAIL;
}

static esp_err_t html_handler(httpd_req_t *req) {
    if (check_auth(req) != ESP_OK) return ESP_OK;
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, HTML_CANVAS_PAGE, strlen(HTML_CANVAS_PAGE));
    return ESP_OK;
}

static esp_err_t raw_handler(httpd_req_t *req) {
    if (check_auth(req) != ESP_OK) return ESP_OK;
    web_client_waiting = true;
    httpd_resp_set_type(req, "application/octet-stream");
    if (xSemaphoreTake(frame_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        if (web_frame_buffer != NULL && web_frame_length > 0) {
            httpd_resp_send(req, (const char*)web_frame_buffer, web_frame_length);
        } else {
            httpd_resp_send_404(req);
        }
        xSemaphoreGive(frame_mutex);
    }
    return ESP_OK;
}

static esp_err_t reset_handler(httpd_req_t *req) {
    if (check_auth(req) != ESP_OK) return ESP_OK;
    if (g_reset_callback != NULL) g_reset_callback();
    httpd_resp_send(req, "OK", 2);
    return ESP_OK;
}

void BSP_Web_Init(BSP_Web_ResetCallback_t reset_cb, const char* username, const char* password) {
    g_reset_callback = reset_cb;
    frame_mutex = xSemaphoreCreateMutex();
    
    // Aumentamos los buffers locales para evitar advertencias de truncamiento
    char credentials[128];
    snprintf(credentials, sizeof(credentials), "%s:%s", username, password);
    
    unsigned char base64_buf[128];
    size_t olen = 0;
    mbedtls_base64_encode(base64_buf, sizeof(base64_buf), &olen, (const unsigned char*)credentials, strlen(credentials));
    
    /* 
     * Aquí ocurría el error: concatenar "Basic " (6 bytes) con un buffer de 128 
     * en un destino de 128. Ahora el destino es de 256. 
     */
    snprintf(expected_auth_header, sizeof(expected_auth_header), "Basic %s", base64_buf);

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 8;
    httpd_handle_t server = NULL;
    
    if (httpd_start(&server, &config) == ESP_OK) {
        httpd_uri_t uri_html  = { .uri = "/", .method = HTTP_GET, .handler = html_handler };
        httpd_uri_t uri_raw   = { .uri = "/raw", .method = HTTP_GET, .handler = raw_handler };
        httpd_uri_t uri_reset = { .uri = "/reset", .method = HTTP_GET, .handler = reset_handler };
        httpd_register_uri_handler(server, &uri_html);
        httpd_register_uri_handler(server, &uri_raw);
        httpd_register_uri_handler(server, &uri_reset);
    }
}

void BSP_Web_UpdateFrame(const uint8_t* new_frame, size_t length) {
    if (!web_client_waiting) return;

    if (web_frame_buffer == NULL) {
        web_frame_buffer = BSP_Memory_AllocatePSRAM(length);
    }
    
    if (web_frame_buffer != NULL && xSemaphoreTake(frame_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        memcpy(web_frame_buffer, new_frame, length);
        web_frame_length = length;
        web_client_waiting = false;
        xSemaphoreGive(frame_mutex);
    }
}