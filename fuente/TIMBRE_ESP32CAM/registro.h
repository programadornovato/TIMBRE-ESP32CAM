// =====================================================================
//  registro.h : mensajes de depuración
//  Cada mensaje sale por el Monitor Serie y en http://timbre.local/
//  Solo se guardan los últimos LINEAS_REGISTRO, para no llenar la memoria.
// =====================================================================
#pragma once
#include <stdarg.h>
#include <time.h>

#define LINEAS_REGISTRO 50

static String   regLineas[LINEAS_REGISTRO];
static uint32_t regTotal = 0;             // mensajes desde que encendió

static void registrar(const char* formato, ...) __attribute__((format(printf, 1, 2)));
static void registrar(const char* formato, ...) {
  char b[260];
  va_list args;
  va_start(args, formato);
  vsnprintf(b, sizeof(b), formato, args);
  va_end(args);
  for (char* p = b; *p; p++) if ((uint8_t)*p < 0x20) *p = ' ';   // una sola línea
  Serial.println(b);

  char hora[16];
  time_t ahora = time(nullptr);
  if (ahora > 1600000000) {
    struct tm t;
    localtime_r(&ahora, &t);
    strftime(hora, sizeof(hora), "%H:%M:%S ", &t);
  } else {
    snprintf(hora, sizeof(hora), "+%lus ", millis() / 1000);     // todavía sin hora de internet
  }
  regLineas[regTotal % LINEAS_REGISTRO] = String(hora) + b;
  regTotal++;
}
