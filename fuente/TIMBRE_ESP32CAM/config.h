// =====================================================================
//  Timbre con cámara e IA: ESP32-CAM -> foto a Telegram
//  config.h : pines y valores por defecto
// =====================================================================
#pragma once

#define VERSION_FIRMWARE "1.0.1"

// ---------- Botón y buzzer ----------
// Estos pines están libres en la ESP32-CAM AI-Thinker porque no usamos la microSD.
#define PIN_BOTON      14   // botón entre GPIO14 y GND (sin resistencia externa)
#define PIN_BUZZER     13   // al + de un buzzer activo pequeño (el - va a GND)
#define REBOTE_LECTURAS 6   // 6 lecturas iguales cada 5 ms = 30 ms

// ---------- Inteligencia artificial ----------
#define IA_URL         "https://api.deepseek.com/chat/completions"
#define IA_MODELO      "deepseek-flash"
#define IA_TIMEOUT_MS  25000

// ---------- LEDs de la placa ----------
#define PIN_FLASH      4    // LED blanco grande (flash). Activo en HIGH.
#define PIN_LED_ROJO   33   // LED rojo pequeño de la parte trasera. Activo en LOW.

// ---------- Tiempos ----------
#define ESPERA_POR_DEFECTO_S  10   // segundos mínimos entre dos fotos (el buzzer suena siempre)
#define SONDEO_TELEGRAM_MS    1500 // cada cuánto se revisan mensajes nuevos
#define WIFI_TIMEOUT_MS       30000
#define PORTAL_TIMEOUT_MS     (5UL * 60UL * 1000UL) // solo si ya había configuración
#define REINICIOS_PARA_PORTAL 3    // presionar RST 3 veces seguidas abre el portal

// ---------- Cámara ESP32-CAM AI-Thinker ----------
#define PWDN_GPIO_NUM   32
#define RESET_GPIO_NUM  -1
#define XCLK_GPIO_NUM    0
#define SIOD_GPIO_NUM   26
#define SIOC_GPIO_NUM   27
#define Y9_GPIO_NUM     35
#define Y8_GPIO_NUM     34
#define Y7_GPIO_NUM     39
#define Y6_GPIO_NUM     36
#define Y5_GPIO_NUM     21
#define Y4_GPIO_NUM     19
#define Y3_GPIO_NUM     18
#define Y2_GPIO_NUM      5
#define VSYNC_GPIO_NUM  25
#define HREF_GPIO_NUM   23
#define PCLK_GPIO_NUM   22
