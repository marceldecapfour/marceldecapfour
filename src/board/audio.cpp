#include <Arduino.h>
#include <Wire.h>
#include <stdio.h>
#include <string.h>
#include "driver/i2s_std.h"
#include "config.h"
#include "audio.h"

#define ES8311_ADDR 0x18
#define ES7210_ADDR 0x40
#define AUDIO_SAMPLE_RATE 16000

static i2s_chan_handle_t tx_chan = NULL;
static i2s_chan_handle_t rx_chan = NULL;
static bool audio_ready = false;

static bool codec_write(uint8_t addr, uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

static uint8_t codec_read(uint8_t addr, uint8_t reg) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return 0;
    Wire.requestFrom(addr, (uint8_t)1);
    return Wire.available() ? Wire.read() : 0;
}

static void codec_update(uint8_t addr, uint8_t reg, uint8_t mask, uint8_t val) {
    uint8_t v = codec_read(addr, reg);
    v = (v & ~mask) | (val & mask);
    codec_write(addr, reg, v);
}

static void es8311_init() {
    codec_write(ES8311_ADDR, 0x44, 0x08);
    codec_write(ES8311_ADDR, 0x44, 0x08);
    codec_write(ES8311_ADDR, 0x01, 0x30);
    codec_write(ES8311_ADDR, 0x02, 0x00);
    codec_write(ES8311_ADDR, 0x03, 0x10);
    codec_write(ES8311_ADDR, 0x16, 0x24);
    codec_write(ES8311_ADDR, 0x04, 0x10);
    codec_write(ES8311_ADDR, 0x05, 0x00);
    codec_write(ES8311_ADDR, 0x0B, 0x00);
    codec_write(ES8311_ADDR, 0x0C, 0x00);
    codec_write(ES8311_ADDR, 0x10, 0x1F);
    codec_write(ES8311_ADDR, 0x11, 0x7F);
    codec_write(ES8311_ADDR, 0x00, 0x80);
    codec_update(ES8311_ADDR, 0x00, 0x40, 0x00);
    codec_write(ES8311_ADDR, 0x01, 0x3F);
    codec_update(ES8311_ADDR, 0x06, 0x20, 0x00);
    codec_write(ES8311_ADDR, 0x13, 0x10);
    codec_write(ES8311_ADDR, 0x1B, 0x0A);
    codec_write(ES8311_ADDR, 0x1C, 0x6A);
    codec_write(ES8311_ADDR, 0x44, 0x58);
    codec_write(ES8311_ADDR, 0x00, 0x80);
    codec_write(ES8311_ADDR, 0x01, 0x3F);
    codec_update(ES8311_ADDR, 0x09, 0xFF, 0x00);
    codec_update(ES8311_ADDR, 0x0A, 0xFF, 0x40);
    codec_write(ES8311_ADDR, 0x17, 0xBF);
    codec_write(ES8311_ADDR, 0x0E, 0x02);
    codec_write(ES8311_ADDR, 0x12, 0x00);
    codec_write(ES8311_ADDR, 0x14, 0x1A);
    codec_write(ES8311_ADDR, 0x0D, 0x01);
    codec_write(ES8311_ADDR, 0x15, 0x40);
    codec_write(ES8311_ADDR, 0x37, 0x08);
    codec_write(ES8311_ADDR, 0x45, 0x00);
    codec_write(ES8311_ADDR, 0x02, 0x00);
    codec_write(ES8311_ADDR, 0x05, 0x00);
    codec_write(ES8311_ADDR, 0x03, 0x00);
    codec_write(ES8311_ADDR, 0x04, 0xFF);
    codec_write(ES8311_ADDR, 0x07, 0x04);
    codec_write(ES8311_ADDR, 0x08, 0x10);
    codec_update(ES8311_ADDR, 0x09, 0xFF, 0x0C);
    codec_update(ES8311_ADDR, 0x0A, 0xFF, 0x4C);
    codec_update(ES8311_ADDR, 0x31, 0x60, 0x00);
    codec_write(ES8311_ADDR, 0x32, 0xFF);
}

static void es7210_init() {
    codec_write(ES7210_ADDR, 0x00, 0xFF);
    codec_write(ES7210_ADDR, 0x00, 0x41);
    codec_write(ES7210_ADDR, 0x01, 0x3F);
    codec_write(ES7210_ADDR, 0x09, 0x30);
    codec_write(ES7210_ADDR, 0x0A, 0x30);
    codec_write(ES7210_ADDR, 0x22, 0x0A);
    codec_write(ES7210_ADDR, 0x23, 0x2A);
    codec_write(ES7210_ADDR, 0x20, 0x0A);
    codec_write(ES7210_ADDR, 0x21, 0x2A);
    codec_write(ES7210_ADDR, 0x08, 0x40);
    codec_write(ES7210_ADDR, 0x11, 0x60);
    codec_write(ES7210_ADDR, 0x01, 0x00);
    codec_write(ES7210_ADDR, 0x06, 0x00);
    codec_write(ES7210_ADDR, 0x40, 0x43);
    codec_write(ES7210_ADDR, 0x47, 0x08);
    codec_write(ES7210_ADDR, 0x48, 0x08);
    codec_write(ES7210_ADDR, 0x49, 0x08);
    codec_write(ES7210_ADDR, 0x4A, 0x08);
    codec_update(ES7210_ADDR, 0x43, 0x10, 0x00);
    codec_update(ES7210_ADDR, 0x44, 0x10, 0x00);
    codec_write(ES7210_ADDR, 0x4B, 0x00);
    codec_write(ES7210_ADDR, 0x4C, 0xFF);
    codec_write(ES7210_ADDR, 0x43, 0x08);
    codec_write(ES7210_ADDR, 0x44, 0x08);
    codec_write(ES7210_ADDR, 0x40, 0x43);
    codec_write(ES7210_ADDR, 0x00, 0x71);
    codec_write(ES7210_ADDR, 0x00, 0x41);
}

bool audio_init() {
    pinMode(PIN_SPK_AMP_EN, OUTPUT);
    digitalWrite(PIN_SPK_AMP_EN, HIGH);

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.dma_frame_num = 512;
    chan_cfg.dma_desc_num = 4;
    if (i2s_new_channel(&chan_cfg, &tx_chan, &rx_chan) != ESP_OK) return false;

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(AUDIO_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = (gpio_num_t)PIN_I2S_MCLK,
            .bclk = (gpio_num_t)PIN_I2S_BCLK,
            .ws = (gpio_num_t)PIN_I2S_WS,
            .dout = (gpio_num_t)PIN_I2S_DOUT,
            .din = (gpio_num_t)PIN_I2S_DIN,
            .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false },
        },
    };
    std_cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    if (i2s_channel_init_std_mode(tx_chan, &std_cfg) != ESP_OK) return false;
    if (i2s_channel_init_std_mode(rx_chan, &std_cfg) != ESP_OK) return false;
    if (i2s_channel_enable(tx_chan) != ESP_OK) return false;
    if (i2s_channel_enable(rx_chan) != ESP_OK) return false;

    es8311_init();
    es7210_init();
    audio_ready = true;
    return true;
}

void audio_set_volume(uint8_t pct) {
    if (pct > 100) pct = 100;
    codec_write(ES8311_ADDR, 0x32, (uint8_t)(pct * 255 / 100));
}

static void write_le32(FILE *f, uint32_t v) {
    uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    fwrite(b, 1, 4, f);
}

static void write_le16(FILE *f, uint16_t v) {
    uint8_t b[2] = {(uint8_t)v, (uint8_t)(v >> 8)};
    fwrite(b, 1, 2, f);
}

static bool write_wav_header(FILE *f, uint32_t data_len) {
    fwrite("RIFF", 1, 4, f);
    write_le32(f, 36 + data_len);
    fwrite("WAVEfmt ", 1, 8, f);
    write_le32(f, 16);
    write_le16(f, 1);
    write_le16(f, 2);
    write_le32(f, AUDIO_SAMPLE_RATE);
    write_le32(f, AUDIO_SAMPLE_RATE * 4);
    write_le16(f, 4);
    write_le16(f, 16);
    fwrite("data", 1, 4, f);
    write_le32(f, data_len);
    return true;
}

bool audio_play_wav(const char *path) {
    if (!audio_ready) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    uint8_t hdr[44];
    if (fread(hdr, 1, 44, f) != 44 || memcmp(hdr, "RIFF", 4) != 0 || memcmp(hdr + 8, "WAVE", 4) != 0) {
        fclose(f);
        return false;
    }
    uint8_t buf[2048];
    size_t got;
    while ((got = fread(buf, 1, sizeof(buf), f)) > 0) {
        size_t written = 0;
        i2s_channel_write(tx_chan, buf, got, &written, portMAX_DELAY);
    }
    fclose(f);
    return true;
}

bool audio_record_wav(const char *path, uint8_t seconds) {
    if (!audio_ready) return false;
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    write_wav_header(f, (uint32_t)seconds * AUDIO_SAMPLE_RATE * 4);
    uint8_t buf[2048];
    uint32_t total = (uint32_t)seconds * AUDIO_SAMPLE_RATE * 4;
    uint32_t done = 0;
    while (done < total) {
        size_t got = 0;
        i2s_channel_read(rx_chan, buf, sizeof(buf), &got, portMAX_DELAY);
        if (got == 0) continue;
        fwrite(buf, 1, got, f);
        done += got;
    }
    fclose(f);
    f = fopen(path, "r+b");
    if (f) {
        write_wav_header(f, done);
        fclose(f);
    }
    return true;
}
