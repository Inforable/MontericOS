#include "header/driver/speaker.h"
#include "header/cpu/portio.h"

// Internal state
static bool speaker_initialized = false;
static bool speaker_active = false;

void speaker_init(void)
{
  if (speaker_initialized)
    return;

  // Configure PIT Channel 2 for speaker control
  // Command: Channel 2, Access mode lo/hi byte, Operating mode 3 (square wave)
  out(PIT_COMMAND_PORT, PIT_CHANNEL_2_SELECT | PIT_ACCESS_MODE_LOHI | PIT_OPERATING_MODE_3);

  // Ensure speaker is initially off
  speaker_stop();

  speaker_initialized = true;
}

void speaker_play_tone(uint32_t frequency)
{
  if (!speaker_initialized)
  {
    speaker_init();
  }

  // Prevent division by zero and invalid frequencies
  if (frequency == 0 || frequency < 20 || frequency > 20000)
  {
    speaker_stop();
    return;
  }

  // Calculate divisor for PIT
  uint32_t divisor = PIT_BASE_FREQUENCY / frequency;

  // Send divisor to PIT Channel 2 (low byte first, then high byte)
  out(PIT_CHANNEL_2_DATA, (uint8_t)(divisor & 0xFF));
  out(PIT_CHANNEL_2_DATA, (uint8_t)((divisor >> 8) & 0xFF));

  // Enable speaker: set bits 0 and 1 of port 0x61
  uint8_t speaker_control = in(SPEAKER_PORT);
  speaker_control |= (SPEAKER_ENABLE_BIT | SPEAKER_GATE_BIT);
  out(SPEAKER_PORT, speaker_control);

  speaker_active = true;
}

void speaker_stop(void)
{
  // Disable speaker: clear bits 0 and 1 of port 0x61
  uint8_t speaker_control = in(SPEAKER_PORT);
  speaker_control &= ~(SPEAKER_ENABLE_BIT | SPEAKER_GATE_BIT);
  out(SPEAKER_PORT, speaker_control);

  speaker_active = false;
}

void speaker_beep(void)
{
  speaker_play_tone(NOTE_A4); // Default beep at 440 Hz
}

void speaker_play_tone_duration(uint32_t frequency, uint32_t duration_ms)
{
  speaker_play_tone(frequency);

  for (volatile uint32_t i = 0; i < duration_ms * 1000; i++)
  {
    // Busy wait - adjust multiplier based on CPU speed
    for (volatile uint32_t j = 0; j < 100; j++)
    {
      __asm__ volatile("nop");
    }
  }

  speaker_stop();
}

bool speaker_is_playing(void)
{
  return speaker_active;
}
