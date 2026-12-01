#ifndef AUDIO_H
#define AUDIO_H

#include <stddef.h>
#include <stdint.h>

bool audio_init();
void audio_set_volume(uint8_t pct);
bool audio_play_wav(const char *path);
bool audio_record_wav(const char *path, uint8_t seconds);

#endif
