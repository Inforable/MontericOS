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

// Status Register B bit flags
#define STATUS_B_24_HOUR  0x02  // Bit 1: 0=12-hour, 1=24-hour
#define STATUS_B_BINARY   0x04  // Bit 2: 0=BCD, 1=Binary
#define HOUR_PM_FLAG      0x80  // Bit 7: PM flag in 12-hour mode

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
  while (is_update_in_progress());
  
  uint8_t seconds = cmos_read_register(CMOS_SECONDS);
  uint8_t minutes = cmos_read_register(CMOS_MINUTES);  
  uint8_t hours = cmos_read_register(CMOS_HOURS);
  
  // Force BCD conversion (most CMOS use BCD)
  seconds = bcd_to_binary(seconds);
  minutes = bcd_to_binary(minutes);
  hours = bcd_to_binary(hours & 0x7F); // Remove any flags
  
  time->seconds = seconds;
  time->minutes = minutes;
  time->hours = hours;
}

// ✅ FIXED: Same consistency check for date
void cmos_get_date(struct CMOSDate* date) {
    uint8_t day, month, year;
    uint8_t last_day, last_month, last_year;
    
    do {
        while (is_update_in_progress());
        
        day = cmos_read_register(CMOS_DAY);
        month = cmos_read_register(CMOS_MONTH);
        year = cmos_read_register(CMOS_YEAR);
        
        last_day = day;
        last_month = month;
        last_year = year;
        
        while (is_update_in_progress());
        
        day = cmos_read_register(CMOS_DAY);
        month = cmos_read_register(CMOS_MONTH);
        year = cmos_read_register(CMOS_YEAR);
        
    } while (day != last_day || month != last_month || year != last_year);
    
    uint8_t status_b = cmos_read_register(CMOS_STATUS_B);
    bool is_binary = (status_b & STATUS_B_BINARY) != 0;
    
    if (!is_binary) {
        day = bcd_to_binary(day);
        month = bcd_to_binary(month);
        year = bcd_to_binary(year);
    }
    
    date->day = day;
    date->month = month;
    date->year = 2000 + year;
}