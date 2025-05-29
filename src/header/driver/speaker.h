#ifndef _SPEAKER_H
#define _SPEAKER_H

#include <stdint.h>
#include <stdbool.h>

/* -- PC Speaker constants -- */

// PC Speaker ports
#define SPEAKER_PORT 0x61
#define PIT_CHANNEL_2_DATA 0x42
#define PIT_COMMAND_PORT 0x43

// PIT Channel 2 configuration
#define PIT_CHANNEL_2_SELECT 0x80
#define PIT_ACCESS_MODE_LOHI 0x30
#define PIT_OPERATING_MODE_3 0x06

// Speaker control bits
#define SPEAKER_ENABLE_BIT 0x01
#define SPEAKER_GATE_BIT 0x02

// Base frequency for PIT (Programmable Interval Timer)
#define PIT_BASE_FREQUENCY 1193180

/* -- Common musical note frequencies (Hz) -- */
// Octave 3
#define NOTE_C3     131
#define NOTE_CS3    139
#define NOTE_D3     147
#define NOTE_DS3    156
#define NOTE_E3     165
#define NOTE_F3     175
#define NOTE_FS3    185
#define NOTE_G3     196
#define NOTE_GS3    208
#define NOTE_A3     220
#define NOTE_AS3    233
#define NOTE_B3     247

// Octave 4 (Middle octave)
#define NOTE_C4     262
#define NOTE_CS4    277
#define NOTE_D4     294
#define NOTE_DS4    311
#define NOTE_E4     330
#define NOTE_F4     349
#define NOTE_FS4    370
#define NOTE_G4     392
#define NOTE_GS4    415
#define NOTE_A4     440
#define NOTE_AS4    466
#define NOTE_B4     494

// Octave 5
#define NOTE_C5     523
#define NOTE_CS5    554
#define NOTE_D5     587
#define NOTE_DS5    622
#define NOTE_E5     659
#define NOTE_F5     698
#define NOTE_FS5    740
#define NOTE_G5     784
#define NOTE_GS5    831
#define NOTE_A5     880
#define NOTE_AS5    932
#define NOTE_B5     988

/**
 * Initialize the PC speaker driver
 */
void speaker_init(void);

/**
 * Play a tone with specified frequency
 * @param frequency Frequency in Hz (20-20000 Hz range recommended)
 */
void speaker_play_tone(uint32_t frequency);

/**
 * Stop the speaker (turn off sound)
 */
void speaker_stop(void);

/**
 * Play a beep sound (default frequency)
 */
void speaker_beep(void);

/**
 * Play a tone for a specific duration (blocking)
 * @param frequency Frequency in Hz
 * @param duration_ms Duration in milliseconds
 */
void speaker_play_tone_duration(uint32_t frequency, uint32_t duration_ms);

/**
 * Check if speaker is currently playing
 * @return true if speaker is active, false otherwise
 */
bool speaker_is_playing(void);

#endif
