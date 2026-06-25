/*
 * duty_tables.h - Per-note initial duty cycle (%)
 * Note 47 (B2) to Note 95 (B6), 49 entries, range 1-13%
 */

#ifndef DUTY_TABLES_H
#define DUTY_TABLES_H

#include <avr/pgmspace.h>

const uint8_t dutyTable[] PROGMEM = {
    // B2 (47)
    1,
    // C3 - B3 (48-59)
    1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3,
    // C4 - B4 (60-71)
    3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 8,
    // C5 - B5 (72-83)
    8, 9, 9, 9, 10, 10, 10, 11, 11, 11, 11, 11,
    // C6 - B6 (84-95)
    11, 12, 12, 12, 12, 13, 13, 13, 13, 13, 13, 13
};

#endif // DUTY_TABLES_H
