/*
 * config.h - System configuration
 * Range: Note 47-95 (B2-B6), 16-bit timer limited
 */

#ifndef CONFIG_H
#define CONFIG_H

// Output pins (one solenoid per channel)
#define SOLENOID1_PIN  11  // Timer1 (OC1A) - phase 0
#define SOLENOID2_PIN  5   // Timer3 (OC3A) - phase 90
#define SOLENOID3_PIN  6   // Timer4 (OC4A) - phase 180
#define SOLENOID4_PIN  46  // Timer5 (OC5A) - phase 270

// Clock
#define F_CPU 16000000UL
#define TIMER_PRESCALER 8

// MIDI
#define MIN_NOTE 47        // B2 (lowest note representable within 16-bit limit)
#define MAX_NOTE 95        // B6
#define MIDI_CHANNEL 1

// Duty cycle (%)
#define MIN_DUTY 1
#define MAX_DUTY 13

// Pitch bend
#define DEFAULT_BEND_RANGE 2    // +/- semitones
#define MAX_BEND_RANGE 12
#define BEND_RESOLUTION 8192

// Interleave
#define NUM_CHANNELS 4
#define PHASE_OFFSET_DEGREES 90

// Timer value bounds (16-bit)
#define MIN_TIMER_VALUE 200
#define MAX_TIMER_VALUE 65535

#endif // CONFIG_H
