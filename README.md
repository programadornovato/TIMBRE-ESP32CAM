# TIMBRE CON CÁMARA E IA 🔔🤖 — ESP32-CAM + Telegram

Tocan el botón, **suena el buzzer**, te llega la **foto a Telegram** y la **IA te describe** quién está en la puerta. Sin mensualidad y sin programar.

- 🔔 El buzzer suena al instante, **aunque no haya internet**.
- 📸 La foto llega primero. La IA agrega su descripción unos segundos después, en el mismo mensaje.
- 📶 Si tocan sin internet, te avisa cuántas veces y a qué hora al reconectarse.
- 🔒 Solo te obedece a ti.

> **Privacidad:** las fotos pasan por los servidores de Telegram. Si activas la IA, las de los timbrazos y `/describe` también se mandan a **DeepSeek** (empresa de China). Sin API key o con `/ia off` no se manda nada a DeepSeek.

## 🧰 Materiales

| Componente | Notas |
|---|---|
| ESP32-CAM AI-Thinker (OV2640) | Con PSRAM |
| Base ESP32-CAM-MB (USB) | Para grabar el firmware |
| Botón pulsador | |
| Buzzer **activo** de 5 V | Pequeño, de bajo consumo (unos 20 mA) |
| Fuente de **5 V / 2 A** o más | Con menos corriente, la cámara se reinicia |

## 🔌 Conexiones

![Diagrama](diagrama.png)

| De | A |
|---|---|
| Fuente + / − | 5V / GND |
| Botón | **IO14** y GND |
| Buzzer + | **IO13** |
| Buzzer − | GND |

- El buzzer va **directo** al pin y trabaja a 3.3 V, así que suena más bajo que a 5 V. **No conectes así uno pasivo**: puede dañar el pin.
- Nunca pongas el + del buzzer en 5V y el − en IO13.
- Botón de 4 patas: usa dos en diagonal.
- La base USB tapa los pines: graba primero y luego quita la cámara de la base.
- **Nunca** conectes este botón ni el buzzer a la instalación de un timbre de 127/220 V.

**¿Quieres más volumen, o tu buzzer es pasivo?** Usa un transistor 2N2222: IO13 → 1 kΩ → base, emisor → GND, colector → buzzer −, y buzzer + → 5V. El orden de las patas cambia según el fabricante. El firmware es el mismo; si es pasivo, manda `/buzzer pasivo`.

Paso a paso animado: **[ver la presentación](https://programadornovato.github.io/TIMBRE-ESP32CAM/PRESENTACION_TIMBRE.html)** (ENTER avanza).

## ⚡ Grabar el firmware

> 🚧 **`firmware.bin` se publicará en cuanto termine de compilarse.** Mientras tanto puedes generarlo con `compilar.bat`. El proyecto todavía no se ha probado en una placa real.

1. Pon la ESP32-CAM en su base y conéctala con un cable USB **de datos**.
2. Abre https://esptool.spacehuhn.com en Chrome o Edge y pulsa **Connect**.
3. Pulsa **Erase** y espera. Esto borra lo que tenía la placa.
4. Dirección **`0x0`**, elige `firmware/firmware.bin` y pulsa **Program**.
5. Pulsa **Disconnect** y presiona **RST**.

## 🤖 Crear el bot de Telegram

1. En Telegram busca **@BotFather** y mándale `/newbot`.
2. Escribe un nombre y un usuario que termine en `bot`.
3. Copia el **token**. No lo compartas ni lo enseñes en video.

Usa un bot nuevo: si lo compartes con otra cámara, las dos se roban los mensajes.

## 🧠 API key de DeepSeek (opcional)

1. Crea tu cuenta en https://platform.deepseek.com y agrega saldo.
2. En **API keys** crea una llave (`sk-...`) y cópiala. Tampoco la enseñes en video.

Costo estimado con los precios de diciembre de 2026: **menos de $0.001 USD por timbrazo**. Revisa los [precios actuales](https://api-docs.deepseek.com/quick_start/pricing/).

## 📱 Configurar

1. Conecta el celular a la red **`Timbre-XXXX`** y abre http://192.168.4.1.
2. Elige tu Wi-Fi (**2.4 GHz**), escribe la contraseña, el token y la API key.
3. Deja vacío el chat ID y pulsa **Guardar y reiniciar**.
4. Manda **`/start`** a tu bot enseguida: el primero que lo haga queda como dueño.
5. Prueba `/sonar`, `/foto` y `/describe`. Después toca el botón.

Desde tu red también puedes abrir http://timbre.local. Para volver a configurar, presiona **RST 3 veces seguidas** (una por segundo). Pon la placa dentro de una caja para que nadie en la calle alcance ese botón.

## 💬 Comandos

| Comando | Qué hace |
|---|---|
| `/foto` | Foto sin IA |
| `/describe` | Foto con descripción de la IA |
| `/ia` | Prende o apaga la IA |
| `/silencio` | Calla o activa el buzzer; la foto llega igual |
| `/sonar` | Prueba el buzzer |
| `/buzzer activo` · `pasivo` | Tipo de buzzer |
| `/flash` · `/girar` | Flash en las fotos · rotar 180° |
| `/calidad baja` · `media` · `alta` | Tamaño de la foto |
| `/espera 10` | Segundos entre fotos (3 a 600) |
| `/estado` | Wi-Fi, cámara, IA y timbrazos |
| `/reiniciar` · `/borrar_config SI` | Reiniciar · borrar todo |

## 🩺 Problemas comunes

| Síntoma | Solución |
|---|---|
| Se reinicia sola | Fuente de 5 V / 2 A y cables cortos |
| No toma fotos | Cable plano flojo: levanta la pestaña, mételo bien y ciérrala |
| El buzzer no suena | `/sonar`; revisa que el + vaya a IO13. Si suena muy débil, usa el transistor. Si solo hace "clic", es pasivo: desconéctalo y usa el transistor |
| Suena solo | Cable del botón muy largo: agrega 10 kΩ entre IO14 y **3V3** |
| "Sin descripción" | El mensaje dice el motivo: API key, saldo o conexión |
| Fotos oscuras | `/flash on` |

## 🛠️ Compilar

`compilar.bat` genera `firmware/firmware.bin`. Código en `fuente/TIMBRE_ESP32CAM/`, sin librerías externas. La primera compilación puede tardar más de 10 minutos.

Las conexiones con Telegram y DeepSeek van cifradas, pero el certificado del servidor no se verifica (`setInsecure()`).

---
Hecho por **Programador Novato** 🧡
