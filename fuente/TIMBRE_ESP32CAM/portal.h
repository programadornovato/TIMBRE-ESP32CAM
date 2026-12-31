// =====================================================================
//  portal.h : portal de configuración (punto de acceso Timbre-XXXX)
//             y página local para ver una foto desde la red de la casa
// =====================================================================
#pragma once
#include <WebServer.h>
#include <DNSServer.h>

static WebServer servidor(80);
static DNSServer dns;
static bool   enPortal = false;
static String redesHtml;          // <option> con las redes encontradas
static unsigned long portalDesde = 0;

static const char ESTILO[] PROGMEM = R"CSS(
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<style>
body{font-family:Arial,Helvetica,sans-serif;background:#0b1728;color:#eaf6ff;margin:0;padding:18px}
.c{max-width:460px;margin:auto;background:#12243a;border:1px solid #2c4a66;border-radius:14px;padding:20px}
h1{font-size:22px;margin:0 0 4px}p{color:#9eb5cb;font-size:14px;line-height:1.4}
label{display:block;margin:14px 0 5px;font-weight:bold;font-size:14px}
input,select{width:100%;box-sizing:border-box;padding:11px;border-radius:8px;border:1px solid #3b5a77;background:#0b1a2b;color:#fff;font-size:16px}
button{width:100%;margin-top:20px;padding:13px;border:0;border-radius:9px;background:#19b6d6;color:#04121d;font-size:17px;font-weight:bold}
small{color:#7f98b0}.puesto::placeholder{color:#fff;opacity:1;letter-spacing:2px}.ok{color:#5CFF9D}a{color:#5fe0ff}img{width:100%;border-radius:10px;margin-top:12px}
</style>
)CSS";

static String escaparHtml(const String& s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;"; else if (c == '&') o += "&amp;";
    else if (c == '\'') o += "&#39;"; else o += c;
  }
  return o;
}

static const char* ZONAS[][2] = {
  {"CST6", "México (centro) / Centroamérica"},
  {"MST7", "México Pacífico y Sonora"},
  {"PST8PDT,M3.2.0,M11.1.0", "México Baja California"},
  {"EST5", "México Quintana Roo / Panamá"},
  {"<-05>5", "Colombia / Perú / Ecuador"},
  {"<-04>4", "Venezuela / Bolivia"},
  {"<-04>4<-03>,M9.1.6/24,M4.1.6/24", "Chile"},
  {"<-03>3", "Argentina / Uruguay"},
  {"CET-1CEST,M3.5.0,M10.5.0/3", "España"},
  {"EST5EDT,M3.2.0,M11.1.0", "EE. UU. Este"},
};

// Llave que cambia en cada arranque: solo se puede guardar desde el formulario
// de la cámara, no desde otra página web abierta en el mismo navegador.
static const String& llaveFormulario() {
  static String llave;
  if (llave.isEmpty()) llave = String(esp_random(), HEX) + String(esp_random(), HEX);
  return llave;
}

// "77123...x9Zk": sirve para comparar una llave sin enseñarla completa. El timbre
// queda afuera de la casa, así que ninguna página muestra las llaves guardadas.
static String ocultar(const String& t) {
  if (t.length() < 20) return "***";
  return t.substring(0, 5) + "..." + t.substring(t.length() - 4);
}

// La misma página sirve en la red Timbre-XXXX y, con el botón Configuración,
// en http://timbre.local/config (ahí no se buscan redes).
static void paginaPortal() {
  String h = FPSTR(ESTILO);
  h += F("<title>Configurar timbre</title><div class=c><h1>🔔 Configurar timbre</h1>"
         "<p>Elige tu red Wi-Fi (2.4 GHz) y pega el token de tu bot de Telegram. La IA es opcional.</p>"
         "<form method=post action=/guardar><input type=hidden name=llave value='");
  h += llaveFormulario();
  h += F("'><label>Red Wi-Fi</label>");
  if (enPortal) {
    h += F("<select name=ssid_lista onchange=\"document.getElementById('s').value=this.value\">"
         "<option value=''>-- elige una red --</option>");
    h += redesHtml;
    h += F("</select>");
  }
  h += F("<input id=s name=ssid placeholder='o escribe el nombre' value='");
  h += escaparHtml(ajustes.ssid);
  h += F("'><label>Contraseña del Wi-Fi</label><input name=clave type=password autocomplete=new-password ");
  // Los asteriscos son solo un adorno (placeholder): el campo se manda vacío,
  // y vacío significa "no cambiar". La contraseña real nunca sale de la placa.
  if (ajustes.clave.length()) {
    h += F("class=puesto placeholder='************'><small><span class=ok>✔ Guardada.</span> Escribe solo si quieres cambiarla o si cambias de red.</small>");
  } else {
    h += F("placeholder='contraseña'>");
  }
  h += F("<label>Token del bot de Telegram</label><input name=token autocomplete=off ");
  if (ajustes.token.isEmpty()) {
    h += F("placeholder='123456789:AA...'>");
  } else {
    h += F("class=puesto placeholder='************'><small><span class=ok>✔ Guardado:</span> <b>");
    h += escaparHtml(ocultar(ajustes.token));
    h += F("</b>. Escribe solo si quieres cambiarlo.</small><br>");
  }
  h += F("<small>Te lo da <b>@BotFather</b> al crear el bot con /newbot.</small>"
         "<label>API key de DeepSeek (opcional, para la IA)</label><input name=iakey autocomplete=off ");
  if (ajustes.iaKey.isEmpty()) {
    h += F("placeholder='sk-...'>");
  } else {
    h += F("class=puesto placeholder='************'><small><span class=ok>✔ Guardada:</span> <b>");
    h += escaparHtml(ocultar(ajustes.iaKey));
    h += F("</b>. Escribe solo si quieres cambiarla.</small><br>");
  }
  h += F("<small>Se crea en <b>platform.deepseek.com</b>. Sin ella el timbre funciona igual, pero sin descripción.</small>"
         "<label>Tu chat ID (opcional)</label><input name=chat inputmode=numeric placeholder='vacío = el primero que mande /start' value='");
  h += escaparHtml(ajustes.chatId);
  h += F("'><small>Si lo dejas vacío, la primera persona que le escriba <b>/start</b> al bot queda como dueña.</small>"
         "<label>Zona horaria</label><select name=zona>");
  for (auto& z : ZONAS) {
    h += "<option value='" + escaparHtml(z[0]) + "'" + (ajustes.zona == z[0] ? " selected" : "") + ">" + z[1] + "</option>";
  }
  h += F("</select><button type=submit>Guardar y reiniciar</button></form>");
  if (!enPortal) h += F("<p style='text-align:center'><a href='/'>← Regresar al timbre</a></p>");
  h += F("<p><small>Firmware " VERSION_FIRMWARE "</small></p></div>");
  servidor.sendHeader("Cache-Control", "no-store");
  servidor.send(200, "text/html", h);
}

static void guardarPortal() {
  if (servidor.arg("llave") != llaveFormulario()) {
    servidor.send(403, "text/html", String(FPSTR(ESTILO)) +
      "<div class=c><h1>⚠️ Página vieja</h1><p>El timbre se reinició desde que abriste el formulario. Ábrelo otra vez.</p>"
      "<a href='" + (enPortal ? "/" : "/config") + "'>Abrir configuración</a></div>");
    return;
  }
  String ssid = servidor.arg("ssid");
  ssid.trim();
  if (ssid.isEmpty()) ssid = servidor.arg("ssid_lista");
  String token = servidor.arg("token");
  token.trim();
  if (token.isEmpty()) token = ajustes.token;   // vacío = no cambiarlo
  if (ssid.isEmpty() || token.indexOf(':') < 0) {
    servidor.send(400, "text/html", String(FPSTR(ESTILO)) +
      "<div class=c><h1>⚠️ Faltan datos</h1><p>Escribe la red Wi-Fi y un token válido (tiene la forma 123456789:AA...).</p>"
      "<a href='" + (enPortal ? "/" : "/config") + "'>Volver</a></div>");
    return;
  }
  String chat = servidor.arg("chat");
  chat.trim();
  if (ssid != ajustes.ssid || servidor.arg("clave").length()) ajustes.clave = servidor.arg("clave");
  ajustes.ssid = ssid;
  ajustes.token = token;
  String iaKey = servidor.arg("iakey");
  iaKey.trim();
  if (iaKey.length()) ajustes.iaKey = iaKey;    // vacío = no cambiarla
  ajustes.chatId = chat;
  if (servidor.arg("zona").length()) ajustes.zona = servidor.arg("zona");
  guardarAjustes();
  servidor.send(200, "text/html", String(FPSTR(ESTILO)) +
    "<div class=c><h1>✅ Guardado</h1><p>El timbre se reinicia y se conecta a <b>" + escaparHtml(ssid) +
    "</b>.</p><p><b>1.</b> Regresa tu celular a la red <b>" + escaparHtml(ssid) +
    "</b> y espera un minuto.</p>"
    "<p><b>2.</b> Abre tu bot en Telegram y mándale <b>/start</b>.</p>"
    "<p><b>3.</b> También puedes ver el timbre aquí, conectado a ese mismo Wi-Fi:</p>"
    "<p style='font-size:20px;text-align:center'><a href='http://timbre.local/'><b>http://timbre.local/</b></a></p>"
    "<p><small>Si no abre, manda <b>/estado</b> a tu bot y usa la dirección que dice \"IP local\".</small></p></div>");
  registrar("[PORTAL] Configuracion guardada. Reiniciando...");
  delay(1500);
  ESP.restart();
}

static String nombrePuntoAcceso() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char n[20];
  snprintf(n, sizeof(n), "Timbre-%02X%02X", mac[4], mac[5]);
  return n;
}

static void iniciarPortal() {
  enPortal = true;
  portalDesde = millis();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP_STA);
  delay(100);
  registrar("[PORTAL] Buscando redes Wi-Fi...");
  int n = WiFi.scanNetworks();
  redesHtml = "";
  for (int i = 0; i < n && i < 20; i++) {
    String s = WiFi.SSID(i);
    if (s.isEmpty() || redesHtml.indexOf("'" + escaparHtml(s) + "'") >= 0) continue;
    redesHtml += "<option value='" + escaparHtml(s) + "'>" + escaparHtml(s) + " (" + String(WiFi.RSSI(i)) + " dBm)</option>";
  }
  WiFi.scanDelete();

  String ap = nombrePuntoAcceso();
  WiFi.softAP(ap.c_str());
  delay(200);
  dns.start(53, "*", WiFi.softAPIP());

  servidor.on("/", HTTP_GET, paginaPortal);
  servidor.on("/guardar", HTTP_POST, guardarPortal);
  // Celulares que buscan "internet" al conectarse: los mandamos al formulario.
  servidor.onNotFound([]() {
    servidor.sendHeader("Location", "http://192.168.4.1/", true);
    servidor.send(302, "text/plain", "");
  });
  servidor.begin();

  Serial.println();
  Serial.println("**************************************************************");
  Serial.println("*  MODO CONFIGURACION");
  Serial.printf ("*  1) Conecta tu celular a la red Wi-Fi:  %s\n", ap.c_str());
  Serial.println("*  2) Abre en el navegador:  http://192.168.4.1");
  Serial.println("*  3) Elige tu Wi-Fi y pega el token de tu bot de Telegram");
  Serial.println("**************************************************************");
  Serial.println();
}

static void atenderPortal() {
  dns.processNextRequest();
  servidor.handleClient();
  // Parpadeo rápido del LED rojo mientras se espera la configuración.
  digitalWrite(PIN_LED_ROJO, (millis() / 150) % 2 ? HIGH : LOW);
  if (ajustes.configurado() && millis() - portalDesde > PORTAL_TIMEOUT_MS) {
    registrar("[PORTAL] Nadie configuro en 5 minutos: reintento con la configuracion guardada.");
    ESP.restart();
  }
}

// ---------- Página local (red de la casa): http://IP/ ----------
static const char PAGINA_LOCAL[] PROGMEM = R"HTML(
<title>Timbre</title>
<style>
#mov{margin:12px 0 0;padding:12px;border-radius:9px;background:#0b1a2b;border:1px solid #2c4a66;font-size:15px}
#mov.si{background:#7a1620;border-color:#ff5a5a;font-weight:bold}
#mov small{display:block;margin-top:3px;font-weight:normal;color:#b9c9da}
#deb{height:220px;overflow-y:auto;overscroll-behavior:contain;background:#050d17;border:1px solid #2c4a66;border-radius:9px;padding:10px;font:12px/1.5 Consolas,monospace;color:#9fe8b0}
#deb div{white-space:pre-wrap;overflow-wrap:anywhere}
</style>
<div class=c><h1>🔔 Timbre con cámara</h1>
<p>Foto en vivo dentro de tu red. Las fotos de esta página no se suben a ningún lado.</p>
<div id=mov>Conectando...</div>
<img id=f src='/foto.jpg' alt='❌ No se pudo tomar la foto' onload="this.style.height='auto'" onerror="this.style.height='60px'">
<button onclick="document.getElementById('f').src='/foto.jpg?'+Date.now()">Tomar otra foto</button>
<button style='background:#2c4a66;color:#eaf6ff' onclick="location.href='/config'">⚙️ Configuración</button>
<label>Depuración (lo que está pasando)</label>
<div id=deb></div></div>
<script>
var n=0,up=0,mov=document.getElementById('mov'),deb=document.getElementById('deb');
function hace(s){return s<60?s+' s':s<3600?Math.floor(s/60)+' min':Math.floor(s/3600)+' h'}
function linea(t){
  var abajo=deb.scrollHeight-deb.scrollTop-deb.clientHeight<30,d=document.createElement('div');
  d.textContent=t;deb.appendChild(d);
  while(deb.children.length>200)deb.removeChild(deb.firstChild);
  if(abajo)deb.scrollTop=deb.scrollHeight;
}
function aviso(clase,texto,detalle){
  mov.className=clase;mov.textContent=texto;
  if(detalle){var s=document.createElement('small');s.textContent=detalle;mov.appendChild(s)}
}
function leer(){
  fetch('/datos?desde='+n,{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){
    if(d.up<up){n=0;up=d.up;linea('--- El timbre se reinició ---');return}
    up=d.up;n=d.n;d.lineas.forEach(linea);
    var det='Timbrazos desde que encendió: '+d.total+(d.silencio?' · Buzzer en silencio':'')+(d.ia?' · IA encendida':' · Sin IA');
    if(d.hace>=0&&d.hace<15)aviso('si','🔔 ¡Tocan la puerta!','Hace '+hace(d.hace)+' · '+det);
    else aviso('','🟢 Nadie está tocando'+(d.hace>=0?' (el último toque fue hace '+hace(d.hace)+')':''),det);
  }).catch(function(){aviso('','⚪ Sin conexión con el timbre, reintentando...')}).then(function(){setTimeout(leer,1500)});
}
leer();
</script>
)HTML";

static void paginaLocal() {
  servidor.sendHeader("Cache-Control", "no-store");
  servidor.send(200, "text/html", String(FPSTR(ESTILO)) + FPSTR(PAGINA_LOCAL));
}

// Datos para la página: estado del timbre y los mensajes nuevos a partir de 'desde'.
static void datosLocal() {
  uint32_t desde = strtoul(servidor.arg("desde").c_str(), nullptr, 10);
  uint32_t masVieja = regTotal > LINEAS_REGISTRO ? regTotal - LINEAS_REGISTRO : 0;
  if (desde < masVieja || desde > regTotal) desde = masVieja;
  String j = "{\"up\":" + String(millis() / 1000) + ",\"n\":" + String(regTotal);
  j += ",\"hace\":" + (timbreTotal ? String((millis() - timbreUltimo) / 1000) : String("-1"));
  j += ",\"total\":" + String(timbreTotal);
  j += ",\"silencio\":" + String(ajustes.silencio ? "true" : "false");
  j += ",\"ia\":" + String(iaLista() ? "true" : "false") + ",\"lineas\":[";
  for (uint32_t i = desde; i < regTotal; i++) {
    if (i > desde) j += ",";
    j += "\"" + jsonEscapar(regLineas[i % LINEAS_REGISTRO]) + "\"";
  }
  j += "]}";
  servidor.sendHeader("Cache-Control", "no-store");
  servidor.send(200, "application/json", j);
}

static void fotoLocal() {
  camera_fb_t* fb = tomarFoto(ajustes.flash);
  if (!fb) {
    registrar("[WEB] No se pudo tomar la foto (error 0x%x)", errorCamara);
    servidor.send(503, "text/plain", "No se pudo tomar la foto");
    return;
  }
  registrar("[WEB] Foto tomada desde la pagina (%u KB)", (unsigned)(fb->len / 1024));
  servidor.sendHeader("Cache-Control", "no-store");
  servidor.send_P(200, "image/jpeg", (const char*)fb->buf, fb->len);
  esp_camera_fb_return(fb);
}

static void iniciarPaginaLocal() {
  servidor.on("/", HTTP_GET, paginaLocal);
  servidor.on("/foto.jpg", HTTP_GET, fotoLocal);
  servidor.on("/datos", HTTP_GET, datosLocal);
  servidor.on("/config", HTTP_GET, paginaPortal);
  servidor.on("/guardar", HTTP_POST, guardarPortal);
  servidor.begin();
}
