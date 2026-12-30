// =====================================================================
//  TIMBRE CON CÁMARA E IA con ESP32-CAM
//  Tocan el botón -> suena el buzzer -> llega la FOTO a tu Telegram ->
//  la IA agrega una descripción de quién está en la puerta.
//
//  Placa:   ESP32-CAM AI-Thinker (OV2640, 4 MB PSRAM)
//  Botón:   GPIO14 -> GND     Buzzer activo: + a GPIO13, - a GND
//  Arduino: core esp32 3.3.x · Placa "AI Thinker ESP32-CAM"
//           Partition Scheme: "Huge APP (3MB No OTA/1MB SPIFFS)"
//
//  Primera vez: el timbre crea la red Wi-Fi "Timbre-XXXX".
//  Conéctate con el celular, abre http://192.168.4.1 y escribe tu Wi-Fi,
//  el token de tu bot y (opcional) tu API key de DeepSeek. Para volver a
//  configurar: presiona RST 3 veces seguidas (o manda /borrar_config SI).
// =====================================================================
#include <WiFi.h>
#include <ESPmDNS.h>
#include "time.h"
#include "config.h"
#include "registro.h"
#include "ajustes.h"
#include "camara.h"
#include "telegram.h"
#include "ia.h"
#include "timbre.h"
#include "portal.h"

static uint32_t timbreAtendido = 0;        // toques que ya procesó loop()
static bool huboFoto = false;
static unsigned long ultimaFoto = 0;       // toque que generó la última foto
static uint32_t fotosEnviadas = 0;
static uint32_t toquesSinInternet = 0;
static String   horaSinInternet;
static unsigned long ultimoSondeo = 0;
static unsigned long wifiPerdidoDesde = 0;
static bool reinicioRapidoLimpio = false;

// ---------------------------------------------------------------------
static String fechaHora() {
  struct tm t;
  if (!getLocalTime(&t, 50)) return "";
  char b[32];
  strftime(b, sizeof(b), "%d/%m/%Y %H:%M:%S", &t);
  return b;
}

static String tiempoEncendido() {
  unsigned long s = millis() / 1000;
  char b[32];
  snprintf(b, sizeof(b), "%lud %02lu:%02lu:%02lu", s / 86400, (s / 3600) % 24, (s / 60) % 60, s % 60);
  return b;
}

// Manda la foto y, si se pide, después le agrega lo que dice la IA.
// La foto nunca espera a la IA: si la IA falla, el aviso ya llegó.
static bool enviarFotoA(const String& chat, const String& pie, bool conIA) {
  camera_fb_t* fb = tomarFoto(ajustes.flash);
  if (!fb) {
    enviarMensaje(chat, pie + "\n❌ No se pudo tomar la foto, ni reiniciando la cámara (error 0x" + String(errorCamara, HEX) + "). Revisa el cable plano y la alimentación.");
    return false;
  }
  String id;
  bool enviada = enviarFoto(chat, fb->buf, fb->len, conIA ? pie + "\n🤖 Analizando..." : pie, &id);
  if (!enviada) enviarMensaje(chat, pie + "\n❌ La foto no se pudo enviar.");
  if (conIA) {
    String texto;
    bool bien = describirFoto(fb->buf, fb->len, texto);
    String nuevo = pie + (bien ? "\n🤖 " : "\n⚠️ Sin descripción: ") + texto;
    if (!enviada || !editarPie(chat, id, nuevo)) { if (bien) enviarMensaje(chat, "🤖 " + texto); }
  }
  esp_camera_fb_return(fb);
  return enviada;
}

static String textoAyuda() {
  return String("🔔 Timbre con cámara e IA\n\n") +
    "/foto - tomar una foto ahora\n"
    "/describe - foto con descripción de la IA\n"
    "/ia - prender o apagar la IA\n"
    "/silencio - callar o activar el buzzer (la foto llega igual)\n"
    "/sonar - probar el buzzer\n"
    "/buzzer activo | pasivo - tipo de buzzer\n"
    "/flash - prender o apagar el flash\n"
    "/girar - rotar la imagen 180°\n"
    "/calidad baja | media | alta\n"
    "/espera 10 - segundos entre fotos\n"
    "/estado - ver cómo está el timbre\n"
    "/reiniciar - reiniciar el timbre\n"
    "/borrar_config SI - borrar Wi-Fi, bot y API key";
}

static String textoEstado() {
  String s = "📊 Estado\n";
  s += String("Buzzer: ") + (ajustes.silencio ? "en silencio 🔕" : "suena 🔔") + (ajustes.buzzerPasivo ? " (pasivo)" : " (activo)") + "\n";
  s += "IA: ";
  if (ajustes.iaKey.isEmpty()) s += "falta la API key de DeepSeek";
  else if (!ajustes.ia) s += "apagada";
  else if (iaUltimoCodigo != 0 && iaUltimoCodigo != 200) s += "falla ❌ (" + iaError(iaUltimoCodigo) + ")";
  else s += "encendida 🤖";
  s += "\n";
  s += camaraLista ? String("Cámara: bien ✅") : "Cámara: falla ❌ (error 0x" + String(errorCamara, HEX) + ")";
  if (recuperaciones) s += " · se reinició " + String(recuperaciones) + " veces";
  s += "\n";
  s += String("Flash: ") + (ajustes.flash ? "sí" : "no") + "\n";
  s += String("Imagen girada: ") + (ajustes.girar ? "sí" : "no") + "\n";
  s += String("Calidad: ") + nombreCalidad(ajustes.calidad) + "\n";
  s += "Espera entre fotos: " + String(ajustes.espera) + " s\n";
  s += "Timbrazos: " + String(timbreTotal) + "\n";
  s += "Fotos de timbrazos enviadas: " + String(fotosEnviadas) + "\n";
  s += "Wi-Fi: " + WiFi.SSID() + " (" + String(WiFi.RSSI()) + " dBm)\n";
  s += "IP local: http://" + WiFi.localIP().toString() + "\n";
  s += "Encendida: " + tiempoEncendido() + "\n";
  s += "Memoria libre: " + String(ESP.getFreeHeap() / 1024) + " KB";
  if (psramFound()) s += " · PSRAM " + String(ESP.getFreePsram() / 1024) + " KB";
  s += "\nFirmware " VERSION_FIRMWARE;
  return s;
}

// ---------------------------------------------------------------------
static void procesarComando(const MensajeTelegram& m) {
  String txt = m.texto;
  txt.trim();
  registrar("[TELEGRAM] Mensaje de %s (%s): %s", m.nombre.c_str(), m.chatId.c_str(), txt.c_str());

  // Sin dueño todavía: el primero que mande /start se queda con el timbre.
  if (ajustes.chatId.isEmpty()) {
    if (txt.startsWith("/start")) {
      ajustes.chatId = m.chatId;
      guardarAjustes();
      registrar("[TELEGRAM] Dueno registrado: %s (chat %s)", m.nombre.c_str(), m.chatId.c_str());
      enviarMensaje(m.chatId, "✅ Listo " + m.nombre + ", este timbre ahora es tuyo.\nTe mandaré una foto cada vez que toquen.\n\n" + textoAyuda());
    } else {
      enviarMensaje(m.chatId, "Manda /start para vincular este timbre contigo.");
    }
    return;
  }
  if (m.chatId != ajustes.chatId) {
    registrar("[TELEGRAM] Ignorado: el chat %s no es el dueno", m.chatId.c_str());
    enviarMensaje(m.chatId, "⛔ Este timbre es privado.");
    return;
  }

  // Comandos: sin distinguir mayúsculas y quitando el @NombreDelBot.
  String cmd = txt, arg = "";
  int esp = txt.indexOf(' ');
  if (esp > 0) { cmd = txt.substring(0, esp); arg = txt.substring(esp + 1); arg.trim(); }
  int arroba = cmd.indexOf('@');
  if (arroba > 0) cmd = cmd.substring(0, arroba);
  cmd.toLowerCase();
  String argMin = arg; argMin.toLowerCase();

  const String& chat = m.chatId;
  if (cmd == "/start" || cmd == "/ayuda" || cmd == "/help") {
    enviarMensaje(chat, textoAyuda());
  } else if (cmd == "/foto") {
    enviarFotoA(chat, "📸 Foto a pedido\n" + fechaHora(), false);
  } else if (cmd == "/describe") {
    if (ajustes.iaKey.isEmpty()) { enviarMensaje(chat, "Falta la API key de DeepSeek. Agrégala desde tu Wi-Fi en http://timbre.local/config"); return; }
    enviarFotoA(chat, "📸 Foto a pedido\n" + fechaHora(), true);
  } else if (cmd == "/ia") {
    if (argMin == "on" || argMin == "si") ajustes.ia = true;
    else if (argMin == "off" || argMin == "no") ajustes.ia = false;
    else ajustes.ia = !ajustes.ia;
    guardarAjustes();
    enviarMensaje(chat, !ajustes.ia ? "⏸️ IA apagada. Llegará solo la foto." :
      ajustes.iaKey.isEmpty() ? "IA encendida, pero falta la API key. Agrégala desde tu Wi-Fi en http://timbre.local/config" :
      "🤖 IA encendida. Describiré a quien toque.");
  } else if (cmd == "/silencio") {
    if (argMin == "on" || argMin == "si") ajustes.silencio = true;
    else if (argMin == "off" || argMin == "no") ajustes.silencio = false;
    else ajustes.silencio = !ajustes.silencio;
    guardarAjustes();
    enviarMensaje(chat, ajustes.silencio ? "🔕 Buzzer en silencio. La foto te sigue llegando." : "🔔 El buzzer vuelve a sonar.");
  } else if (cmd == "/sonar") {
    timbreProbar = true;
    enviarMensaje(chat, "🔔 Sonando el buzzer...");
  } else if (cmd == "/buzzer") {
    if (argMin == "activo") ajustes.buzzerPasivo = false;
    else if (argMin == "pasivo") ajustes.buzzerPasivo = true;
    else { enviarMensaje(chat, "Usa: /buzzer activo o /buzzer pasivo"); return; }
    guardarAjustes();
    timbreProbar = true;
    enviarMensaje(chat, String("🔊 Buzzer ") + (ajustes.buzzerPasivo ? "pasivo" : "activo") + ". Lo estoy probando...");
  } else if (cmd == "/flash") {
    if (argMin == "on" || argMin == "si") ajustes.flash = true;
    else if (argMin == "off" || argMin == "no") ajustes.flash = false;
    else ajustes.flash = !ajustes.flash;
    guardarAjustes();
    enviarMensaje(chat, ajustes.flash ? "💡 Flash ENCENDIDO en cada foto." : "🌑 Flash apagado.");
  } else if (cmd == "/girar") {
    ajustes.girar = !ajustes.girar; guardarAjustes(); aplicarAjustesCamara();
    enviarFotoA(chat, ajustes.girar ? "🔄 Imagen girada 180°" : "🔄 Imagen normal", false);
  } else if (cmd == "/calidad") {
    if (argMin == "baja") ajustes.calidad = 0;
    else if (argMin == "media") ajustes.calidad = 1;
    else if (argMin == "alta") ajustes.calidad = 2;
    else { enviarMensaje(chat, "Usa: /calidad baja, /calidad media o /calidad alta"); return; }
    guardarAjustes(); aplicarAjustesCamara();
    enviarMensaje(chat, String("🖼️ Calidad: ") + nombreCalidad(ajustes.calidad));
  } else if (cmd == "/espera") {
    long s = arg.toInt();
    if (s < 3 || s > 600) { enviarMensaje(chat, "Usa: /espera 10   (de 3 a 600 segundos)"); return; }
    ajustes.espera = s; guardarAjustes();
    enviarMensaje(chat, "⏱️ Esperaré " + String(s) + " s entre una foto y otra. El buzzer suena siempre.");
  } else if (cmd == "/estado") {
    enviarMensaje(chat, textoEstado());
  } else if (cmd == "/reiniciar") {
    enviarMensaje(chat, "🔁 Reiniciando...");
    confirmarMensajes();
    delay(500);
    ESP.restart();
  } else if (cmd == "/borrar_config") {
    if (arg != "SI") { enviarMensaje(chat, "⚠️ Esto borra el Wi-Fi y el bot. Para confirmar manda:\n/borrar_config SI"); return; }
    enviarMensaje(chat, "🧹 Configuración borrada. Conéctate a la red Timbre-XXXX para configurarlo de nuevo.");
    confirmarMensajes();
    borrarAjustes();
    delay(500);
    ESP.restart();
  } else {
    enviarMensaje(chat, "No conozco ese comando.\n\n" + textoAyuda());
  }
}

// ---------------------------------------------------------------------
static bool conectarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname("timbre-telegram");
  WiFi.begin(ajustes.ssid.c_str(), ajustes.clave.c_str());
  registrar("[WIFI] Conectando a %s", ajustes.ssid.c_str());
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < WIFI_TIMEOUT_MS) {
    digitalWrite(PIN_LED_ROJO, (millis() / 500) % 2 ? HIGH : LOW);
    Serial.print('.');
    delay(250);
  }
  Serial.println();
  if (WiFi.status() != WL_CONNECTED) {
    registrar("[WIFI] No se pudo conectar. Revisa la contrasena y que la red sea de 2.4 GHz.");
    return false;
  }
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);  // respuesta más rápida del bot
  registrar("[WIFI] Conectado. IP: %s (senal %d dBm)", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  return true;
}

void setup() {
  prepararPinesTimbre();              // lo primero: que el buzzer no suene al encender
  Serial.begin(115200);
  delay(300);
  pinMode(PIN_FLASH, OUTPUT);
  digitalWrite(PIN_FLASH, LOW);
  pinMode(PIN_LED_ROJO, OUTPUT);
  digitalWrite(PIN_LED_ROJO, HIGH);   // apagado (activo en LOW)

  Serial.println();
  Serial.println("==============================================");
  Serial.println("  TIMBRE ESP32-CAM -> FOTO + IA A TELEGRAM  v" VERSION_FIRMWARE);
  Serial.println("==============================================");

  registrar("[INICIO] Firmware " VERSION_FIRMWARE);
  cargarAjustes();
  iniciarTimbre();                    // desde aquí el timbre ya suena, aun sin Wi-Fi
  int reinicios = contarReinicioRapido();
  bool forzarPortal = false;
  if (reinicios >= REINICIOS_PARA_PORTAL) {
    registrar("[INICIO] 3 reinicios seguidos: abriendo el modo configuracion.");
    limpiarReinicioRapido();
    forzarPortal = true;
  }

  iniciarCamara();

  if (!ajustes.configurado() || forzarPortal || !conectarWiFi()) {
    iniciarPortal();
    return;
  }

  configTzTime(ajustes.zona.c_str(), "pool.ntp.org", "time.google.com");
  if (MDNS.begin("timbre")) registrar("[WIFI] Tambien en http://timbre.local");
  iniciarPaginaLocal();
  iniciarTelegram();
  descartarMensajesViejos();

  digitalWrite(PIN_LED_ROJO, HIGH);

  if (ajustes.chatId.isEmpty()) {
    registrar("[TELEGRAM] Falta vincular: abre tu bot y mandale /start");
    Serial.println();
    Serial.println("**************************************************************");
    Serial.println("*  FALTA VINCULAR TU TELEGRAM");
    Serial.println("*  Abre tu bot en Telegram y mandale  /start");
    Serial.println("**************************************************************");
  } else {
    enviarMensaje(ajustes.chatId, String("✅ Timbre encendido\n") +
      (camaraLista ? "" : "⚠️ La cámara no respondió: revisa el cable plano.\n") +
      (iaLista() ? "🤖 IA encendida\n" : "") +
      "Ver en tu red: http://" + WiFi.localIP().toString() + "\n/ayuda para ver los comandos");
  }
  registrar("[TIMBRE] Listo. Esperando a que toquen...");
}

// Atiende los toques que anotó la tarea del timbre (el buzzer ya sonó).
static void atenderTimbre() {
  uint32_t total = timbreTotal;
  if (total == timbreAtendido) return;
  timbreAtendido = total;
  unsigned long toque = timbreUltimo;
  if (ajustes.chatId.isEmpty()) {
    registrar("[TIMBRE] Tocaron, pero falta mandar /start al bot");
    return;
  }
  if (huboFoto && toque - ultimaFoto < ajustes.espera * 1000UL) {
    registrar("[TIMBRE] Tocaron otra vez (en espera entre fotos)");
    return;
  }
  huboFoto = true;
  ultimaFoto = toque;
  registrar("[TIMBRE] ¡TOCAN LA PUERTA! Tomando foto...");
  digitalWrite(PIN_LED_ROJO, LOW);
  if (enviarFotoA(ajustes.chatId, "🔔 ¡Tocan la puerta!\n" + fechaHora(), iaLista())) fotosEnviadas++;
  digitalWrite(PIN_LED_ROJO, HIGH);
}

void loop() {
  if (!reinicioRapidoLimpio && millis() > 8000) {
    limpiarReinicioRapido();
    reinicioRapidoLimpio = true;
  }

  if (enPortal) { atenderPortal(); return; }

  servidor.handleClient();

  // Wi-Fi caído más de 5 minutos: reiniciar.
  if (WiFi.status() != WL_CONNECTED) {
    if (!wifiPerdidoDesde) { wifiPerdidoDesde = millis(); registrar("[WIFI] Conexion perdida, reintentando..."); }
    if (millis() - wifiPerdidoDesde > 5UL * 60UL * 1000UL) ESP.restart();
    if (timbreTotal != timbreAtendido) {
      toquesSinInternet += timbreTotal - timbreAtendido;
      timbreAtendido = timbreTotal;
      horaSinInternet = fechaHora();
      registrar("[TIMBRE] Tocaron sin internet: avisare al reconectar");
    }
    digitalWrite(PIN_LED_ROJO, (millis() / 500) % 2 ? HIGH : LOW);
    delay(20);
    return;
  }
  if (wifiPerdidoDesde) { wifiPerdidoDesde = 0; digitalWrite(PIN_LED_ROJO, HIGH); registrar("[WIFI] Reconectado"); }

  atenderTimbre();

  if (toquesSinInternet && enviarMensaje(ajustes.chatId, "🔔 Tocaron " + String(toquesSinInternet) +
      (toquesSinInternet == 1 ? " vez" : " veces") + " mientras no había internet.\nÚltima: " + horaSinInternet)) {
    toquesSinInternet = 0;
  }

  // ---- Comandos de Telegram ----
  if (millis() - ultimoSondeo > SONDEO_TELEGRAM_MS) {
    ultimoSondeo = millis();
    MensajeTelegram m;
    if (leerMensaje(m) && m.texto.length()) procesarComando(m);
  }
  delay(10);
}
