// =====================================================================
//  timbre.h : botón y buzzer
//  Corren en su propia tarea, aparte del resto del programa: el timbre
//  suena al instante aunque la placa esté ocupada mandando una foto,
//  esperando a la IA, sin internet o en modo configuración.
// =====================================================================
#pragma once

static volatile uint32_t      timbreTotal  = 0;      // veces que tocaron
static volatile unsigned long timbreUltimo = 0;      // millis() del último toque
static volatile bool          timbreProbar = false;  // pedido por /sonar

// Un tono. El buzzer activo ignora la frecuencia: solo se prende y se apaga.
static void tono(bool pasivo, int hz, int ms) {
  if (pasivo) {
    // Canal 4: la cámara ya usa el canal 0 y su temporizador.
    ledcAttachChannel(PIN_BUZZER, hz, 10, 4);
    ledcWriteTone(PIN_BUZZER, hz);
    vTaskDelay(pdMS_TO_TICKS(ms));
    ledcWriteTone(PIN_BUZZER, 0);
    ledcDetach(PIN_BUZZER);
    pinMode(PIN_BUZZER, OUTPUT);
  } else {
    digitalWrite(PIN_BUZZER, HIGH);
    vTaskDelay(pdMS_TO_TICKS(ms));
  }
  digitalWrite(PIN_BUZZER, LOW);
}

static void sonarTimbre() {           // ding... dong
  bool pasivo = ajustes.buzzerPasivo;
  tono(pasivo, 988, 250);
  vTaskDelay(pdMS_TO_TICKS(100));
  tono(pasivo, 784, 550);
}

static void tareaTimbre(void*) {
  bool presionado = false;
  int  iguales = 0;                   // lecturas seguidas distintas al estado actual
  for (;;) {
    bool lectura = digitalRead(PIN_BOTON) == LOW;
    iguales = (lectura != presionado) ? iguales + 1 : 0;
    if (iguales >= REBOTE_LECTURAS) {
      presionado = lectura;
      iguales = 0;
      if (presionado) {               // un toque cuenta una vez, aunque lo dejen apretado
        timbreUltimo = millis();
        timbreTotal = timbreTotal + 1;
        if (!ajustes.silencio) sonarTimbre();
      }
    }
    if (timbreProbar) { timbreProbar = false; sonarTimbre(); }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

static void prepararPinesTimbre() {
  digitalWrite(PIN_BUZZER, LOW);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  pinMode(PIN_BOTON, INPUT_PULLUP);
}

static void iniciarTimbre() {
  xTaskCreatePinnedToCore(tareaTimbre, "timbre", 4096, nullptr, 5, nullptr, 1);
}
