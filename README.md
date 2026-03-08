# ESP32 Audio Bluetooth – Receptor A2DP + DAC

Firmware para ESP32 que actúa como **receptor de audio Bluetooth (A2DP sink)**. El audio recibido por Bluetooth se envía por I2S a un DAC PCM5102A y se escucha por su salida analógica (jack 3,5 mm o amplificador TPA3128).

## Qué hace el programa

- **Receptor Bluetooth A2DP:** el ESP32 se anuncia como dispositivo de audio «ESP32_Audio». Puedes emparejarlo desde el móvil o el PC y enviar música o cualquier audio.
- **Salida por I2S:** el flujo de audio se envía al DAC PCM5102A a 44,1 kHz, 16 bit, estéreo.
- **Auto-reconexión:** intenta reconectarse al último dispositivo emparejado (hasta 3 intentos, 2 s entre intentos).
- **Indicación por LED (GPIO2):** parpadeo lento = esperando conexión; LED fijo = conectado sin audio; parpadeo rápido = reproduciendo.
- **Sonidos de estado:** al conectar se reproducen dos tonos ascendentes (660 Hz + 880 Hz); al desconectar, un tono corto a 440 Hz. El volumen se pone a 0 en los cambios de estado para evitar pops.
- **Mute del amplificador TPA3128:** si conectas el pin MUTE del TPA3128 a GPIO16, el amplificador se mutea cuando no hay audio y se desmutea al reproducir (evita estática).

Proyecto para **PlatformIO** (framework Arduino, placa ESP32).

---

## Hardware

### Placas utilizadas

| Componente | Descripción |
|------------|-------------|
| **ESP32** | Placa de desarrollo con módulo ESP-WROOM-32 / ESP-32S (formato NodeMCU). Alimentación por USB (5 V). |
| **DAC** | Módulo PCM5102A (conversor digital-analógico I2S). Entrada I2S (LCK, DIN, BCK), salida jack 3,5 mm estéreo. Alimentación 5 V. |

### Conexiones ESP32 ↔ PCM5102A

| DAC (PCM5102A) | ESP32 |
|----------------|--------|
| **LCK** | **P12** (GPIO12) – Word Select |
| **DIN** | **P14** (GPIO14) – Datos I2S |
| **BCK** | **P27** (GPIO27) – Bit Clock |
| **GND** | **GND** |
| **VIN** | **5 V** (desde la placa ESP32) |

Compartir **GND** entre ESP32 y DAC. La salida de audio del DAC (jack 3,5 mm) puede ir a auriculares o a la entrada de un amplificador (p. ej. TPA3128).

### LED de placa

- El **LED integrado** de la placa (habitualmente en **GPIO2**) indica estado de conexión y reproducción; no hace falta conectar ningún LED externo.

### Opcional: amplificador TPA3128 y mute

- La salida del DAC puede conectarse a un amplificador basado en **TPA3128** (por ejemplo la placa 2x30W Amp click). Salida analógica del DAC (jack o L/R) → entrada de línea del amplificador TPA3128.
- **Mute automático:** para evitar estática cuando no hay audio, conecta el pin **MUTE** del TPA3128 (en 2x30W Amp click es el pin **CS** del conector mikroBUS) al **GPIO16** del ESP32. El firmware mutea el TPA3128 cuando no hay conexión BT o no hay flujo de audio, y lo desmutea al reproducir (incluidos los tonos de conexión/desconexión).
- **Niveles:** ESP32 HIGH en GPIO16 → TPA3128 muteado; ESP32 LOW → salida activa. El TPA3128 acepta 3.3V como HIGH en MUTE (datasheet: >2V = HIGH, <0.8V = LOW), por lo que no hace falta level shifter. Si tu placa de amplificador requiere lógica a 5V en el pin de mute, usa un level shifter 3.3V→5V (módulo BSS138 o MOSFET + pull-up a 5V) entre GPIO16 y el pin MUTE.

---

## Compilar y subir

```bash
# Compilar
pio run

# Subir firmware (puerto por defecto: COM3; ver platformio.ini)
pio run -t upload
```

Para entrar en modo bootloader: mantener pulsado **BOOT** (IO0), pulsar **EN** (Reset), soltar **BOOT**.

**Monitor serie:** a 115200 baud se muestra el estado de conexión y eventos BT (`[BT]`, `[I2S]`); útil para depurar.

---

## Uso

1. Conectar ESP32 y DAC según la tabla anterior y alimentar la placa (USB).
2. En el móvil o PC: **Ajustes → Bluetooth**, buscar **«ESP32_Audio»** y emparejar.
3. Seleccionar el ESP32 como dispositivo de audio/salida y reproducir. El audio sale por el jack del DAC (o por el amplificador TPA3128 si está conectado).
