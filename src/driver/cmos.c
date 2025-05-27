#include "header/driver/cmos.h"
#include "header/cpu/portio.h"

#define CMOS_ADDRESS_PORT 0x70
#define CMOS_DATA_PORT    0x71

// CMOS register addresses
#define CMOS_SECONDS      0x00
#define CMOS_MINUTES      0x02
#define CMOS_HOURS        0x04
#define CMOS_DAY          0x07
#define CMOS_MONTH        0x08
#define CMOS_YEAR         0x09
#define CMOS_STATUS_A     0x0A
#define CMOS_STATUS_B     0x0B

static uint8_t cmos_read_register(uint8_t reg) {
  out(CMOS_ADDRESS_PORT, reg);
  return in(CMOS_DATA_PORT);
}

static uint8_t bcd_to_binary(uint8_t bcd) {
  return ((bcd >> 4) * 10) + (bcd & 0x0F);
}

static bool is_update_in_progress(void) {
  return (cmos_read_register(CMOS_STATUS_A) & 0x80) != 0;
}

void cmos_get_time(struct CMOSTime* time) {
  // Wait until update is not in progress
  while (is_update_in_progress());
  
  uint8_t status_b = cmos_read_register(CMOS_STATUS_B);
  bool is_24_hour = (status_b & 0x02) != 0;
  bool is_binary = (status_b & 0x04) != 0;
  
  // Read time values
  uint8_t seconds = cmos_read_register(CMOS_SECONDS);
  uint8_t minutes = cmos_read_register(CMOS_MINUTES);
  uint8_t hours = cmos_read_register(CMOS_HOURS);
  
  // Convert from BCD to binary if needed
  if (!is_binary) {
    seconds = bcd_to_binary(seconds);
    minutes = bcd_to_binary(minutes);
    hours = bcd_to_binary(hours);
  }
  
  // Handle 12-hour format
  if (!is_24_hour && (hours & 0x80)) {
    hours = ((hours & 0x7F) + 12) % 24;
  }
  
  time->seconds = seconds;
  time->minutes = minutes;
  time->hours = hours;
}

void cmos_get_date(struct CMOSDate* date) {
  while (is_update_in_progress());
  
  uint8_t status_b = cmos_read_register(CMOS_STATUS_B);
  bool is_binary = (status_b & 0x04) != 0;
  
  uint8_t day = cmos_read_register(CMOS_DAY);
  uint8_t month = cmos_read_register(CMOS_MONTH);
  uint8_t year = cmos_read_register(CMOS_YEAR);
  
  if (!is_binary) {
      day = bcd_to_binary(day);
      month = bcd_to_binary(month);
      year = bcd_to_binary(year);
  }
  
  date->day = day;
  date->month = month;
  date->year = 2000 + year;
}