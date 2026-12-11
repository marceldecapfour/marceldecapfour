#include <Arduino.h>
#include <string.h>
#include "config.h"
#include "board/sdcard.h"
#include "board/audio.h"
#include "voice.h"

static uint32_t last_announce_ms = 0;
static uint8_t cycle_idx = 0;
static bool first_announce = true;

static void announce_next() {
    char path[32];
    snprintf(path, sizeof(path), "/sd/voice/cmd%u.wav", cycle_idx + 1);
    if (!audio_play_wav(path)) {
        Serial.printf("[VOICE] fichier absent: %s\n", path);
    } else {
        Serial.printf("[VOICE] lecture %s\n", path);
    }
    cycle_idx = (cycle_idx + 1) % VOICE_NB_CMDS;
}

void voice_cmd_next() {
    if (sd_ok()) announce_next();
}

void voice_init() {
    last_announce_ms = millis();
}

void voice_service() {
    while (Serial.available()) {
        String line = Serial.readStringUntil('\n');
        line.trim();
        if (line.length() == 0) continue;
        if (line == "rec1" || line == "rec2" || line == "rec3" || line == "rec4") {
            int n = line.charAt(3) - '0';
            char path[32];
            snprintf(path, sizeof(path), "/sd/voice/cmd%d.wav", n);
            Serial.printf("[VOICE] enregistrement 4s -> %s (parlez)\n", path);
            audio_record_wav(path, 4);
            Serial.println("[VOICE] enregistre");
        } else if (line == "play1" || line == "play2" || line == "play3" || line == "play4") {
            int n = line.charAt(4) - '0';
            char path[32];
            snprintf(path, sizeof(path), "/sd/voice/cmd%d.wav", n);
            audio_play_wav(path);
        } else if (line.startsWith("vol ")) {
            audio_set_volume((uint8_t)line.substring(4).toInt());
        } else if (line == "help") {
            Serial.println("Commandes: rec1..rec4 (enregistre 4s), play1..play4, vol 0-100");
            Serial.println("Appui long sur KEY = joue la commande vocale suivante");
        }
    }
    uint32_t now = millis();
    if (first_announce || now - last_announce_ms >= (uint32_t)VOICE_PERIOD_S * 1000UL) {
        first_announce = false;
        last_announce_ms = now;
        if (sd_ok()) announce_next();
    }
}
