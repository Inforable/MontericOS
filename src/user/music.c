#include "header/user/syscall.h"
#include "header/stdlib/string.h"

#define EIGHTH_NOTE_DURATION 130
#define QUARTER_NOTE_DURATION (EIGHTH_NOTE_DURATION * 2)
#define DOTTED_EIGHTH_NOTE_DURATION (EIGHTH_NOTE_DURATION * 1.5)
#define SIXTEENTH_NOTE_DURATION (EIGHTH_NOTE_DURATION / 2)
#define HALF_NOTE_DURATION (QUARTER_NOTE_DURATION * 2)
#define WHOLE_NOTE_DURATION (HALF_NOTE_DURATION * 2)

#define NYAN_CAT_NOTE_DURATION 120 // Duration for each note in ms (adjust for speed)
#define NYAN_CAT_SHORT_PAUSE 20   // Very short pause, almost continuous

// Music notes frequencies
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
#define NOTE_A4     440  // Concert pitch A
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

#define NOTE_REST   0

void delay(uint32_t ms)
{
  for (volatile uint32_t i = 0; i < ms * 1000; i++)
  {
    for (volatile uint32_t j = 0; j < 100; j++)
    {
      __asm__ volatile("nop");
    }
  }
}

void play_note(uint32_t frequency, uint32_t duration)
{
  int8_t result;
  syscall(SYS_SPEAKER_PLAY, frequency, (uint32_t)&result, 0);
  delay(duration);
  syscall(SYS_SPEAKER_STOP, 0, (uint32_t)&result, 0);
  delay(50);
}

void play_twinkle_twinkle()
{
  // Twinkle twinkle little star
  play_note(NOTE_C4, 300);
  play_note(NOTE_C4, 300);
  play_note(NOTE_G4, 300);
  play_note(NOTE_G4, 300);
  play_note(NOTE_A4, 300);
  play_note(NOTE_A4, 300);
  play_note(NOTE_G4, 600);

  // How I wonder what you are
  play_note(NOTE_F4, 300);
  play_note(NOTE_F4, 300);
  play_note(NOTE_E4, 300);
  play_note(NOTE_E4, 300);
  play_note(NOTE_D4, 300);
  play_note(NOTE_D4, 300);
  play_note(NOTE_C4, 600);
}

// Play startup jingle
void play_startup_jingle()
{
  play_note(NOTE_C4, 150);
  play_note(NOTE_E4, 150);
  play_note(NOTE_G4, 150);
  play_note(NOTE_C5, 300);
  play_note(NOTE_G4, 150);
  play_note(NOTE_C5, 400);
}

// Play error sound
void play_error_sound()
{
  play_note(200, 100);
  play_note(150, 100);
  play_note(100, 200);
}

void play_success_sound()
{
  play_note(NOTE_C5, 100);
  play_note(NOTE_E5, 100);
  play_note(NOTE_G4, 100);
  play_note(NOTE_C5, 200);
}

void test_beep()
{
  int8_t result;
  syscall(SYS_SPEAKER_BEEP, 0, (uint32_t)&result, 0);
  delay(500);
  syscall(SYS_SPEAKER_STOP, 0, (uint32_t)&result, 0);
}

void play_nyan_cat() {
  // Nyan Cat melody - more accurate version
  // Main melody phrase (repeated multiple times)
  
  // Phrase 1 - Main melody
  play_note(NOTE_FS5, NYAN_CAT_NOTE_DURATION); // F#5
  play_note(NOTE_GS5, NYAN_CAT_NOTE_DURATION); // G#5
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION); // C#5
  play_note(NOTE_DS5, NYAN_CAT_NOTE_DURATION); // D#5
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION); // C#5
  play_note(NOTE_GS4, NYAN_CAT_NOTE_DURATION); // G#4
  play_note(NOTE_B4,  NYAN_CAT_NOTE_DURATION); // B4
  play_note(NOTE_GS4, NYAN_CAT_NOTE_DURATION); // G#4
  
  // Phrase 2 - Same as phrase 1
  play_note(NOTE_FS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_GS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_DS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_GS4, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_B4,  NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_GS4, NYAN_CAT_NOTE_DURATION);
  
  // Phrase 3 - Higher variation
  play_note(NOTE_B5,  NYAN_CAT_NOTE_DURATION); // B5
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION); // C#5
  play_note(NOTE_FS5, NYAN_CAT_NOTE_DURATION); // F#5
  play_note(NOTE_GS5, NYAN_CAT_NOTE_DURATION); // G#5
  play_note(NOTE_FS5, NYAN_CAT_NOTE_DURATION); // F#5
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION); // C#5
  play_note(NOTE_DS5, NYAN_CAT_NOTE_DURATION); // D#5
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION); // C#5
  
  // Phrase 4 - Same as phrase 3
  play_note(NOTE_B5,  NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_FS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_GS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_FS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_DS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION);
  
  // Phrase 5 - Back to main melody
  play_note(NOTE_FS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_GS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_DS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_GS4, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_B4,  NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_GS4, NYAN_CAT_NOTE_DURATION);
  
  // Phrase 6 - Final repetition
  play_note(NOTE_FS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_GS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_DS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_CS5, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_GS4, NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_B4,  NYAN_CAT_NOTE_DURATION);
  play_note(NOTE_GS4, NYAN_CAT_NOTE_DURATION * 2); // Longer final note
  
  // Small pause before potential repeat
  delay(NYAN_CAT_NOTE_DURATION * 2);
}

void speaker_play_nyan_cat(void)
{
  // Nyan Cat melody - simplified version for PC speaker
  // Each note duration: 200ms for quarter notes, 100ms for eighth notes
  
  // First phrase: "Nya-nya-nya-nya-nya-nya-nya"
  play_note(NOTE_FS4, 200);
  play_note(NOTE_GS4, 200);
  play_note(NOTE_DS4, 100);
  play_note(NOTE_DS4, 100);
  play_note(NOTE_B3, 100);
  play_note(NOTE_D4, 100);
  play_note(NOTE_CS4, 100);
  play_note(NOTE_B3, 100);
  play_note(NOTE_B3, 400);
  
  play_note(NOTE_REST, 100);
  
  // Second phrase
  play_note(NOTE_B3, 100);
  play_note(NOTE_CS4, 100);
  play_note(NOTE_D4, 100);
  play_note(NOTE_D4, 100);
  play_note(NOTE_CS4, 100);
  play_note(NOTE_B3, 100);
  play_note(NOTE_CS4, 100);
  play_note(NOTE_DS4, 100);
  play_note(NOTE_FS4, 200);
  play_note(NOTE_GS4, 200);
  play_note(NOTE_DS4, 100);
  play_note(NOTE_DS4, 100);
  play_note(NOTE_B3, 100);
  play_note(NOTE_D4, 100);
  play_note(NOTE_CS4, 100);
  play_note(NOTE_B3, 100);
  play_note(NOTE_B3, 400);
  
  play_note(NOTE_REST, 200);
  
  // Third phrase - higher octave
  play_note(NOTE_FS4, 200);
  play_note(NOTE_GS4, 200);
  play_note(NOTE_DS4, 100);
  play_note(NOTE_DS4, 100);
  play_note(NOTE_B3, 100);
  play_note(NOTE_D4, 100);
  play_note(NOTE_CS4, 100);
  play_note(NOTE_B3, 100);
  play_note(NOTE_B3, 200);
  play_note(NOTE_CS4, 100);
  play_note(NOTE_D4, 100);
  play_note(NOTE_B3, 100);
  play_note(NOTE_CS4, 100);
  play_note(NOTE_DS4, 100);
  play_note(NOTE_FS4, 200);
  play_note(NOTE_G4, 100);
  play_note(NOTE_E4, 400);
  
  play_note(NOTE_REST, 200);
  
  // Fourth phrase - descending
  play_note(NOTE_CS4, 100);
  play_note(NOTE_AS3, 100);
  play_note(NOTE_B3, 400);
  play_note(NOTE_REST, 100);
  play_note(NOTE_FS4, 200);
  play_note(NOTE_GS4, 200);
  play_note(NOTE_DS4, 100);
  play_note(NOTE_DS4, 100);
  play_note(NOTE_B3, 100);
  play_note(NOTE_D4, 100);
  play_note(NOTE_CS4, 100);
  play_note(NOTE_B3, 100);
  play_note(NOTE_B3, 400);
  
  play_note(NOTE_REST, 100);
  
  // Final phrase
  play_note(NOTE_B3, 100);
  play_note(NOTE_CS4, 100);
  play_note(NOTE_D4, 100);
  play_note(NOTE_B3, 100);
  play_note(NOTE_CS4, 100);
  play_note(NOTE_DS4, 100);
  play_note(NOTE_FS4, 200);
  play_note(NOTE_GS4, 200);
  play_note(NOTE_DS4, 100);
  play_note(NOTE_DS4, 100);
  play_note(NOTE_B3, 100);
  play_note(NOTE_D4, 100);
  play_note(NOTE_CS4, 100);
  play_note(NOTE_B3, 100);
  play_note(NOTE_B3, 600);
}

void play_never_gonna_give_you_up() {
    // Simplified Chorus melody:
    // "Never gonna give you up"
    // A4, B4, D5, B4, F#5, F#5, E5
    play_note(NOTE_A4, DOTTED_EIGHTH_NOTE_DURATION);  // Ne-
    play_note(NOTE_B4, DOTTED_EIGHTH_NOTE_DURATION);  // ver gon-
    play_note(NOTE_D5, QUARTER_NOTE_DURATION);     // na give
    play_note(NOTE_B4, EIGHTH_NOTE_DURATION);       // you
    play_note(NOTE_FS5, QUARTER_NOTE_DURATION);    // up
    play_note(NOTE_FS5, EIGHTH_NOTE_DURATION);       // (hold)
    play_note(NOTE_E5, HALF_NOTE_DURATION);         // up_

    // "Never gonna let you down"
    // A4, B4, D5, B4, E5, E5, D5, C#5, B4
    play_note(NOTE_A4, DOTTED_EIGHTH_NOTE_DURATION);  // Ne-
    play_note(NOTE_B4, DOTTED_EIGHTH_NOTE_DURATION);  // ver gon-
    play_note(NOTE_D5, QUARTER_NOTE_DURATION);     // na let
    play_note(NOTE_B4, EIGHTH_NOTE_DURATION);       // you
    play_note(NOTE_E5, QUARTER_NOTE_DURATION);     // down
    play_note(NOTE_E5, EIGHTH_NOTE_DURATION);       // (hold)
    play_note(NOTE_D5, EIGHTH_NOTE_DURATION);       // down_
    play_note(NOTE_CS5,EIGHTH_NOTE_DURATION);      // (passing note)
    play_note(NOTE_B4, HALF_NOTE_DURATION);         // down__

    // "Never gonna run around and desert you"
    // A4, B4, D5, B4, D5, E5, C#5, A4, A4, E5, D5
    play_note(NOTE_A4, DOTTED_EIGHTH_NOTE_DURATION);  // Ne-
    play_note(NOTE_B4, DOTTED_EIGHTH_NOTE_DURATION);  // ver gon-
    play_note(NOTE_D5, QUARTER_NOTE_DURATION);     // na run
    play_note(NOTE_B4, EIGHTH_NOTE_DURATION);       // a-
    play_note(NOTE_D5, EIGHTH_NOTE_DURATION);       // round
    play_note(NOTE_E5, QUARTER_NOTE_DURATION);     // and
    play_note(NOTE_CS5,EIGHTH_NOTE_DURATION);      // de-
    play_note(NOTE_A4, EIGHTH_NOTE_DURATION);       // sert
    play_note(NOTE_A4, EIGHTH_NOTE_DURATION);       // you
    play_note(NOTE_E5, EIGHTH_NOTE_DURATION);       // (passing)
    play_note(NOTE_D5, HALF_NOTE_DURATION);         // you__

    // "Never gonna make you cry"
    // A4, B4, D5, B4, C#5, C#5, B4
    play_note(NOTE_A4, DOTTED_EIGHTH_NOTE_DURATION);  // Ne-
    play_note(NOTE_B4, DOTTED_EIGHTH_NOTE_DURATION);  // ver gon-
    play_note(NOTE_D5, QUARTER_NOTE_DURATION);     // na make
    play_note(NOTE_B4, EIGHTH_NOTE_DURATION);       // you
    play_note(NOTE_CS5, QUARTER_NOTE_DURATION);    // cry
    play_note(NOTE_CS5, EIGHTH_NOTE_DURATION);       // (hold)
    play_note(NOTE_B4, HALF_NOTE_DURATION);         // cry__

    // "Never gonna say goodbye"
    // A4, B4, D5, B4, B4, C#5, D5, C#5, B4
    play_note(NOTE_A4, DOTTED_EIGHTH_NOTE_DURATION);  // Ne-
    play_note(NOTE_B4, DOTTED_EIGHTH_NOTE_DURATION);  // ver gon-
    play_note(NOTE_D5, QUARTER_NOTE_DURATION);     // na say
    play_note(NOTE_B4, EIGHTH_NOTE_DURATION);       // good-
    play_note(NOTE_B4, EIGHTH_NOTE_DURATION);       // bye
    play_note(NOTE_CS5,EIGHTH_NOTE_DURATION);      // (passing)
    play_note(NOTE_D5, EIGHTH_NOTE_DURATION);       // (passing)
    play_note(NOTE_CS5,EIGHTH_NOTE_DURATION);      // (passing)
    play_note(NOTE_B4, HALF_NOTE_DURATION);         // bye__


    // "Never gonna tell a lie and hurt you"
    // A4, B4, D5, B4, D5, E5, C#5, A4, A4, E5, D5
    play_note(NOTE_A4, DOTTED_EIGHTH_NOTE_DURATION);  // Ne-
    play_note(NOTE_B4, DOTTED_EIGHTH_NOTE_DURATION);  // ver gon-
    play_note(NOTE_D5, QUARTER_NOTE_DURATION);     // na tell
    play_note(NOTE_B4, EIGHTH_NOTE_DURATION);       // a
    play_note(NOTE_D5, EIGHTH_NOTE_DURATION);       // lie
    play_note(NOTE_E5, QUARTER_NOTE_DURATION);     // and
    play_note(NOTE_CS5,EIGHTH_NOTE_DURATION);      // hurt
    play_note(NOTE_A4, EIGHTH_NOTE_DURATION);       // you
    play_note(NOTE_A4, EIGHTH_NOTE_DURATION);       // (passing)
    play_note(NOTE_E5, EIGHTH_NOTE_DURATION);       // (passing)
    play_note(NOTE_D5, HALF_NOTE_DURATION);         // you__
}

int main()
{
  test_beep();
  delay(1000);

  play_startup_jingle();
  delay(1000);

  play_nyan_cat();
  delay(1000);

  return 0;
}
