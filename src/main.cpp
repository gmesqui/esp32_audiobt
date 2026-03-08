#include <Arduino.h>
#include <cmath>
#include "AudioTools.h"
#include "BluetoothA2DPSink.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

// LED de la placa (GPIO2 en NodeMCU ESP32)
#define LED_PIN 2

// Mute del amplificador (TPA3128: HIGH = mute, LOW = sin mute; 3.3V compatible)
#define AMP_MUTE_GPIO 16

// Sonidos de conexión/desconexión: 44.1 kHz, 16 bit estéreo
const int TONE_SAMPLE_RATE = 44100;
const int TONE_BUF_SAMPLES = 512;
const float TONE_AMPLITUDE = 0.22f;
const int VOLUME_DEFAULT = 80;

// Búfer precomputado para el sonido de desconexión (se reproduce en el callback BT, sin usar pila)
#define DISCONNECT_BEEP_MS 80
#define DISCONNECT_BEEP_SAMPLES ((TONE_SAMPLE_RATE * DISCONNECT_BEEP_MS / 1000) * 2)
static int16_t disconnect_beep[DISCONNECT_BEEP_SAMPLES];
static bool disconnect_beep_ready = false;

I2SStream i2s;
BluetoothA2DPSink a2dp_sink(i2s);

// Estado para la indicación LED (actualizado en callbacks)
volatile bool bt_connected = false;
volatile bool audio_playing = false;

// Sonido pendiente: 0=nada, 1=conectar, 2=desconectar (reproducir desde loop, no en callback BT)
volatile int sound_to_play = 0;

// Parpadeo no bloqueante
const unsigned long BLINK_SLOW_MS = 500;   // desconectado
const unsigned long BLINK_FAST_MS = 100;   // reproduciendo
unsigned long last_toggle = 0;
bool led_state = false;

// Genera y reproduce un tono sinusoidal (estéreo, 16 bit). Buffer estático para no usar pila.
static void play_tone(float freq_hz, int duration_ms) {
    const int total_samples = (TONE_SAMPLE_RATE * duration_ms / 1000) * 2; // estéreo
    int written = 0;
    static int16_t buf[TONE_BUF_SAMPLES * 2];
    while (written < total_samples) {
        int to_gen = (total_samples - written) > (TONE_BUF_SAMPLES * 2)
                     ? (TONE_BUF_SAMPLES * 2) : (total_samples - written);
        for (int i = 0; i < to_gen; i += 2) {
            float t = (float)(written + i) / (TONE_SAMPLE_RATE * 2);
            int16_t s = (int16_t)(TONE_AMPLITUDE * 32767.0f * sinf(2.0f * (float)M_PI * freq_hz * t));
            buf[i] = s;
            buf[i + 1] = s;
        }
        i2s.write((const uint8_t*)buf, (size_t)(to_gen * sizeof(int16_t)));
        written += to_gen;
    }
}

// Sonido al conectar: dos tonos ascendentes (positivo)
static void play_connected_sound() {
    play_tone(660.0f, 90);
    delay(30);
    play_tone(880.0f, 90);
}

// Sonido al desconectar: dos tonos descendentes (despedida)
static void play_disconnected_sound() {
    play_tone(660.0f, 90);
    delay(30);
    play_tone(440.0f, 90);
}

// Llamado desde la tarea Bluetooth (BtAppT): no bloquear ni usar mucha pila. Solo flags y mute.
// El sonido de desconexión se reproduce aquí con búfer precomputado para que suene antes de que
// la pila BT pueda desconfigurar I2S.
void connection_state_changed(esp_a2d_connection_state_t state, void*) {
    Serial.printf("[BT] [%lu] connection_state_changed -> %s\n",
                  millis(), a2dp_sink.to_str(state));
    if (state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
        bt_connected = true;
        a2dp_sink.set_volume(0);
        sound_to_play = 1;
    } else if (state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
        bt_connected = false;
        a2dp_sink.set_volume(0);
        if (disconnect_beep_ready) {
            i2s.write((const uint8_t*)disconnect_beep, sizeof(disconnect_beep));
        }
        digitalWrite(AMP_MUTE_GPIO, HIGH);
        sound_to_play = 0;
    } else {
        bt_connected = (state == ESP_A2D_CONNECTION_STATE_CONNECTED);
    }
}

void audio_state_changed(esp_a2d_audio_state_t state, void*) {
    Serial.printf("[BT] [%lu] audio_state_changed -> %s\n",
                  millis(), a2dp_sink.to_str(state));
    audio_playing = (state == ESP_A2D_AUDIO_STATE_STARTED);
}

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n[INICIO] ESP32 Audio BT - arranque");
    Serial.printf("[INICIO] free heap: %u\n", ESP.getFreeHeap());

    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);

    pinMode(AMP_MUTE_GPIO, OUTPUT);
    digitalWrite(AMP_MUTE_GPIO, HIGH);

    Serial.println("[I2S] Configurando I2S...");
    auto cfg = i2s.defaultConfig(TX_MODE);
    cfg.pin_bck = 27;   // P27 -> BCK del DAC
    cfg.pin_ws = 12;    // P12 -> LCK del DAC
    cfg.pin_data = 14;  // P14 -> DIN del DAC
    cfg.sample_rate = 44100;
    cfg.bits_per_sample = 16;
    cfg.channels = 2;
    i2s.begin(cfg);
    Serial.println("[I2S] OK");

    // Precomputar sonido de desconexión: 80 ms, 440 Hz (tono descendente de despedida)
    for (int i = 0; i < DISCONNECT_BEEP_SAMPLES / 2; i++) {
        float t = (float)i / (float)TONE_SAMPLE_RATE;
        int16_t s = (int16_t)(TONE_AMPLITUDE * 32767.0f * sinf(2.0f * (float)M_PI * 440.0f * t));
        disconnect_beep[i * 2] = s;
        disconnect_beep[i * 2 + 1] = s;
    }
    disconnect_beep_ready = true;

    a2dp_sink.set_on_connection_state_changed(connection_state_changed);
    a2dp_sink.set_on_audio_state_changed(audio_state_changed);
    a2dp_sink.set_auto_reconnect(true, 3);
    a2dp_sink.set_reconnect_delay(2000);
    Serial.println("[BT] Iniciando A2DP sink 'ESP32_Audio'...");
    a2dp_sink.start("ESP32_Audio");
    Serial.println("[INICIO] Setup listo. Esperando conexion BT.");
}

void loop() {
    // Reproducir sonidos de conexión/desconexión fuera del callback BT (evita stack overflow en BtAppT)
    int s = sound_to_play;
    if (s == 1) {
        sound_to_play = 0;
        Serial.println("[BT] Reproduciendo sonido conexion...");
        digitalWrite(AMP_MUTE_GPIO, LOW);
        delay(30);
        play_connected_sound();
        a2dp_sink.set_volume(VOLUME_DEFAULT);
        Serial.println("[BT] Volumen restaurado.");
        return;
    }
    if (s == 2) {
        sound_to_play = 0;
        Serial.println("[BT] Sonido desconexion (ya reproducido en callback).");
        return;
    }

    bool want_amp_mute = !bt_connected || (!audio_playing && sound_to_play == 0);
    static bool last_amp_muted = true;
    if (want_amp_mute != last_amp_muted) {
        digitalWrite(AMP_MUTE_GPIO, want_amp_mute ? HIGH : LOW);
        last_amp_muted = want_amp_mute;
    }

    unsigned long now = millis();
    unsigned long period;

    if (!bt_connected) {
        period = BLINK_SLOW_MS;  // Parpadeo lento: esperando conexión
    } else if (audio_playing) {
        period = BLINK_FAST_MS;  // Parpadeo rápido: reproduciendo
    } else {
        // Conectado pero sin audio: LED fijo encendido
        digitalWrite(LED_PIN, HIGH);
        delay(10);
        return;
    }

    if (now - last_toggle >= period) {
        last_toggle = now;
        led_state = !led_state;
        digitalWrite(LED_PIN, led_state ? HIGH : LOW);
    }
    delay(10);
}
