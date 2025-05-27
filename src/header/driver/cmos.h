#ifndef __CMOS_H__
#define __CMOS_H__

#include <stdint.h>
#include <stdbool.h>

struct CMOSTime {
  uint8_t seconds;
  uint8_t minutes;
  uint8_t hours;
};

struct CMOSDate {
  uint8_t day;
  uint8_t month;
  uint16_t year;
};

struct CMOSDateTime {
  struct CMOSTime time;
  struct CMOSDate date;
};

void cmos_get_time(struct CMOSTime* time);
void cmos_get_date(struct CMOSDate* date);

#endif // __CMOS_H__