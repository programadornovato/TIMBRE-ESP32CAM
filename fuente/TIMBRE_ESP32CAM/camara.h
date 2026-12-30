// =====================================================================
//  camara.h : inicialización de la OV2640 y captura de fotos
// =====================================================================
#pragma once
#include "esp_camera.h"

static bool camaraLista = false;
static esp_err_t errorCamara = ESP_OK;     // último error al iniciar
static uint32_t recuperaciones = 0;        // veces que hubo que reiniciar la cámara

static framesize_t tamanoPorCalidad(uint8_t calidad) {
  if (!psramFound()) return FRAMESIZE_SVGA;          // sin PSRAM no cabe más
  switch (calidad) {
    case 0:  return FRAMESIZE_VGA;    // 640x480
    case 2:  return FRAMESIZE_UXGA;   // 1600x1200
    default: return FRAMESIZE_XGA;    // 1024x768
  }
}

static const char* nombreCalidad(uint8_t calidad) {
  switch (calidad) {
    case 0:  return "baja (640x480)";
    case 2:  return "alta (1600x1200)";
    default: return "media (1024x768)";
  }
}

static void aplicarAjustesCamara() {
  sensor_t* s = esp_camera_sensor_get();
  if (!s) return;
  s->set_framesize(s, tamanoPorCalidad(ajustes.calidad));
  s->set_vflip(s, ajustes.girar ? 1 : 0);
  s->set_hmirror(s, ajustes.girar ? 1 : 0);
}

// Una foto sirve si es un JPEG con inicio correcto y tamaño razonable.
static bool fotoValida(const camera_fb_t* fb) {
  return fb && fb->len > 500 && fb->buf[0] == 0xFF && fb->buf[1] == 0xD8;
}

// Apaga y enciende el sensor. Hace falta porque al reiniciar la placa (RST o
// ESP.restart) la cámara no se apaga y puede quedarse trabada.
static void apagarYEncenderCamara() {
  pinMode(PWDN_GPIO_NUM, OUTPUT);
  digitalWrite(PWDN_GPIO_NUM, HIGH);
  delay(150);
  digitalWrite(PWDN_GPIO_NUM, LOW);
  delay(150);
}

static bool intentarCamara(int mhz) {
  camera_config_t c = {};
  c.ledc_channel = LEDC_CHANNEL_0;
  c.ledc_timer   = LEDC_TIMER_0;
  c.pin_d0 = Y2_GPIO_NUM;  c.pin_d1 = Y3_GPIO_NUM;
  c.pin_d2 = Y4_GPIO_NUM;  c.pin_d3 = Y5_GPIO_NUM;
  c.pin_d4 = Y6_GPIO_NUM;  c.pin_d5 = Y7_GPIO_NUM;
  c.pin_d6 = Y8_GPIO_NUM;  c.pin_d7 = Y9_GPIO_NUM;
  c.pin_xclk = XCLK_GPIO_NUM;   c.pin_pclk = PCLK_GPIO_NUM;
  c.pin_vsync = VSYNC_GPIO_NUM; c.pin_href = HREF_GPIO_NUM;
  c.pin_sccb_sda = SIOD_GPIO_NUM; c.pin_sccb_scl = SIOC_GPIO_NUM;
  c.pin_pwdn = PWDN_GPIO_NUM;   c.pin_reset = RESET_GPIO_NUM;
  c.xclk_freq_hz = mhz * 1000000;
  c.pixel_format = PIXFORMAT_JPEG;
  c.grab_mode    = CAMERA_GRAB_LATEST;   // siempre la imagen más reciente

  if (psramFound()) {
    c.frame_size   = FRAMESIZE_UXGA;     // reserva para el tamaño máximo
    c.jpeg_quality = 12;
    c.fb_count     = 2;
    c.fb_location  = CAMERA_FB_IN_PSRAM;
  } else {
    c.frame_size   = FRAMESIZE_SVGA;
    c.jpeg_quality = 14;
    c.fb_count     = 1;
    c.fb_location  = CAMERA_FB_IN_DRAM;
  }

  errorCamara = esp_camera_init(&c);
  if (errorCamara != ESP_OK) {
    registrar("[CAMARA] ERROR 0x%x al iniciar a %d MHz", errorCamara, mhz);
    return false;
  }
  aplicarAjustesCamara();
  // Deja que el sensor ajuste exposición y blancos, y comprueba que sí entregue fotos.
  int buenas = 0, malas = 0;
  while (buenas < 3 && malas < 2) {
    camera_fb_t* fb = esp_camera_fb_get();
    if (fotoValida(fb)) buenas++; else malas++;
    if (fb) esp_camera_fb_return(fb);
    delay(100);
  }
  if (buenas < 3) {
    registrar("[CAMARA] Inicia a %d MHz, pero no entrega fotos", mhz);
    errorCamara = ESP_ERR_TIMEOUT;
    return false;
  }
  registrar("[CAMARA] Lista a %d MHz. PSRAM: %s", mhz, psramFound() ? "si" : "NO (calidad limitada)");
  return true;
}

// Varios intentos: primero a velocidad normal y luego más lento, que tolera
// mejor un cable plano que hace mal contacto.
static bool iniciarCamara() {
  static const int VELOCIDADES[] = {20, 20, 10, 10};
  camaraLista = false;
  for (int mhz : VELOCIDADES) {
    esp_camera_deinit();
    apagarYEncenderCamara();
    if (intentarCamara(mhz)) { camaraLista = true; return true; }
  }
  esp_camera_deinit();
  registrar("[CAMARA] No respondio. Revisa el cable plano y la alimentacion.");
  return false;
}

// Toma una foto nueva (descarta la que ya estaba en memoria). Si la cámara
// falla, la reinicia y lo intenta una vez más.
// Quien la recibe debe devolverla con esp_camera_fb_return().
static camera_fb_t* capturar(bool usarFlash) {
  if (usarFlash) {
    digitalWrite(PIN_FLASH, HIGH);
    delay(150);
  }
  camera_fb_t* vieja = esp_camera_fb_get();
  if (vieja) esp_camera_fb_return(vieja);
  camera_fb_t* fb = esp_camera_fb_get();
  if (usarFlash) digitalWrite(PIN_FLASH, LOW);
  if (fotoValida(fb)) return fb;
  if (fb) esp_camera_fb_return(fb);
  return nullptr;
}

static camera_fb_t* tomarFoto(bool usarFlash) {
  if (camaraLista) {
    camera_fb_t* fb = capturar(usarFlash);
    if (fb) return fb;
  }
  registrar("[CAMARA] Sin foto: reiniciando la camara...");
  recuperaciones++;
  return iniciarCamara() ? capturar(usarFlash) : nullptr;
}
