/*
 * Interleaved solenoid synth - 4 channels
 *
 * A single solenoid valve cannot open and close fast enough to reproduce
 * higher notes. Four valves are driven 90 degrees out of phase, each timer
 * running at 1/4 of the target frequency; their combined pulsation reaches
 * the target frequency, so the ensemble plays above any single valve's limit.
 *
 * Hardware: Arduino Mega 2560
 *   Pin 11 (Timer1) - Solenoid 1 (0 deg)
 *   Pin 5  (Timer3) - Solenoid 2 (90 deg)
 *   Pin 6  (Timer4) - Solenoid 3 (180 deg)
 *   Pin 46 (Timer5) - Solenoid 4 (270 deg)
 *   Pin 13 - status LED
 *
 * MIDI: Serial 38400 bps, channel 1 only. No serial debug output.
 */

#include "config.h"
#include "midi_tables.h"
#include "duty_tables.h"

volatile uint8_t  currentNote = 0;
volatile uint8_t  currentDuty = 10;
volatile bool     outputEnabled = false;
volatile int16_t  pitchBendValue = 0;
volatile uint8_t  pitchBendRange = 2;   // +/- semitones

volatile uint16_t timer_tops[4] = {0, 0, 0, 0};
volatile uint16_t timer_compares[4] = {0, 0, 0, 0};

// MIDI parser state
byte midiChannel = 0;
byte midiCommand = 0;
byte midiNote = 0;
byte midiVelocity = 0;
int  midiDataCount = 0;
byte pitchBendLSB = 0;
byte pitchBendMSB = 0;

unsigned long lastLedUpdate = 0;

void setupTimers();
void updateFrequencyWithBend(uint8_t note, int16_t bendValue);
void updateDuty(uint8_t duty);
void updateDutyForFrequency(float frequency);
void startOutput();
void stopOutput();
void handleNoteOn(byte channel, byte pitch, byte velocity);
void handleNoteOff(byte channel, byte pitch, byte velocity);
void handlePitchBend(byte channel, int16_t bendValue);
void handleControlChange(byte channel, byte controller, byte value);
float calculateBentFrequency(uint8_t note, int16_t bendValue);
uint16_t frequencyToTimerValue(float frequency);
uint8_t calculateOptimalDuty(float frequency);
void updateStatusLED();

void setup() {
    pinMode(SOLENOID1_PIN, OUTPUT);
    pinMode(SOLENOID2_PIN, OUTPUT);
    pinMode(SOLENOID3_PIN, OUTPUT);
    pinMode(SOLENOID4_PIN, OUTPUT);
    digitalWrite(SOLENOID1_PIN, LOW);
    digitalWrite(SOLENOID2_PIN, LOW);
    digitalWrite(SOLENOID3_PIN, LOW);
    digitalWrite(SOLENOID4_PIN, LOW);
    pinMode(13, OUTPUT);

    setupTimers();

    Serial.begin(38400);  // Hairless MIDI + loopMIDI

    for (int i = 0; i < 5; i++) {
        digitalWrite(13, HIGH); delay(80);
        digitalWrite(13, LOW);  delay(80);
    }
    digitalWrite(13, LOW);
}

void loop() {
    if (Serial.available() > 0) {
        byte incomingByte = Serial.read();

        if (incomingByte >= 0xF8) {
            // System real-time bytes (clock, active sensing, etc.): ignore so they don't corrupt running status
        } else if (incomingByte >= 0x80) {   // status byte
            midiCommand = incomingByte & 0xF0;
            midiChannel = incomingByte & 0x0F;
            midiDataCount = 0;
        } else {                             // data byte
            if (midiDataCount == 0) {
                if (midiCommand == 0xE0) { pitchBendLSB = incomingByte; midiDataCount = 1; }
                else                     { midiNote = incomingByte;     midiDataCount = 1; }
            } else if (midiDataCount == 1) {
                if (midiCommand == 0xE0) {   // pitch bend
                    pitchBendMSB = incomingByte;
                    int16_t bendValue = ((int16_t)pitchBendMSB << 7) | pitchBendLSB;
                    bendValue -= 8192;       // 0..16383 -> -8192..+8191
                    handlePitchBend(midiChannel, bendValue);
                    midiDataCount = 0;
                } else {
                    midiVelocity = incomingByte;
                    midiDataCount = 0;
                    if (midiCommand == 0x90 && midiVelocity > 0) {
                        handleNoteOn(midiChannel, midiNote, midiVelocity);
                    } else if (midiCommand == 0x80 || (midiCommand == 0x90 && midiVelocity == 0)) {
                        handleNoteOff(midiChannel, midiNote, midiVelocity);
                    } else if (midiCommand == 0xB0) {
                        handleControlChange(midiChannel, midiNote, midiVelocity);
                    }
                }
            }
        }
    }

    updateStatusLED();
}

// Timer1/3/4/5: 16-bit Fast PWM, TOP = ICRx, prescaler 8
void setupTimers() {
    cli();
    TCCR1A = 0; TCCR1B = 0;
    TCCR1A |= (1 << WGM11);
    TCCR1B |= (1 << WGM12) | (1 << WGM13) | (1 << CS11);

    TCCR3A = 0; TCCR3B = 0;
    TCCR3A |= (1 << WGM31);
    TCCR3B |= (1 << WGM32) | (1 << WGM33) | (1 << CS31);

    TCCR4A = 0; TCCR4B = 0;
    TCCR4A |= (1 << WGM41);
    TCCR4B |= (1 << WGM42) | (1 << WGM43) | (1 << CS41);

    TCCR5A = 0; TCCR5B = 0;
    TCCR5A |= (1 << WGM51);
    TCCR5B |= (1 << WGM52) | (1 << WGM53) | (1 << CS51);

    ICR1 = 1000; ICR3 = 1000; ICR4 = 1000; ICR5 = 1000;
    OCR1A = 0; OCR3A = 0; OCR4A = 0; OCR5A = 0;
    sei();
}

void handleNoteOn(byte channel, byte pitch, byte velocity) {
    if (channel != 0) return;   // channel 1 only
    if (pitch >= MIN_NOTE && pitch <= MAX_NOTE && velocity > 0) {
        currentNote = pitch;
        currentDuty = pgm_read_byte(&dutyTable[pitch - MIN_NOTE]);
        updateFrequencyWithBend(pitch, pitchBendValue);
        updateDuty(currentDuty);
        startOutput();
        digitalWrite(13, HIGH);
    }
}

void handleNoteOff(byte channel, byte pitch, byte velocity) {
    if (channel != 0) return;
    if (pitch == currentNote) {
        stopOutput();
        digitalWrite(13, LOW);
    }
}

void handlePitchBend(byte channel, int16_t bendValue) {
    if (channel != 0) return;
    pitchBendValue = bendValue;
    if (outputEnabled && currentNote > 0) {
        updateFrequencyWithBend(currentNote, pitchBendValue);
    }
}

void handleControlChange(byte channel, byte controller, byte value) {
    if (channel != 0) return;
    switch (controller) {
        case 6:   // bend range, 1-12 semitones
            if (value >= 1 && value <= 12) {
                pitchBendRange = value;
                for (int i = 0; i < value && i < 5; i++) {
                    digitalWrite(13, HIGH); delay(50);
                    digitalWrite(13, LOW);  delay(50);
                }
            }
            break;
        case 1:   // modulation -> duty (experimental)
            if (outputEnabled) {
                uint8_t newDuty = map(value, 0, 127, MIN_DUTY, MAX_DUTY);
                updateDuty(newDuty);
            }
            break;
        case 16:  // quick set +/- 1
            pitchBendRange = 1;
            digitalWrite(13, HIGH); delay(100); digitalWrite(13, LOW);
            break;
        case 17:  // quick set +/- 2
            pitchBendRange = 2;
            for (int i = 0; i < 2; i++) { digitalWrite(13, HIGH); delay(100); digitalWrite(13, LOW); delay(100); }
            break;
        case 18:  // quick set +/- 4
            pitchBendRange = 4;
            for (int i = 0; i < 3; i++) { digitalWrite(13, HIGH); delay(100); digitalWrite(13, LOW); delay(100); }
            break;
        case 19:  // quick set +/- 12
            pitchBendRange = 12;
            for (int i = 0; i < 4; i++) { digitalWrite(13, HIGH); delay(100); digitalWrite(13, LOW); delay(100); }
            break;
    }
}

void updateFrequencyWithBend(uint8_t note, int16_t bendValue) {
    if (note < MIN_NOTE || note > MAX_NOTE) return;

    float targetFrequency = calculateBentFrequency(note, bendValue);
    uint16_t timerValue = frequencyToTimerValue(targetFrequency);

    if (timerValue < MIN_TIMER_VALUE) timerValue = MIN_TIMER_VALUE;
    if (timerValue > MAX_TIMER_VALUE) timerValue = MAX_TIMER_VALUE;

    cli();
    timer_tops[0] = timer_tops[1] = timer_tops[2] = timer_tops[3] = timerValue;
    ICR1 = ICR3 = ICR4 = ICR5 = timerValue;

    uint16_t phase90  = timerValue / 4;        // 90 deg
    uint16_t phase180 = timerValue / 2;        // 180 deg
    uint16_t phase270 = timerValue - phase90;  // 270 deg

    TCNT1 = 0;
    TCNT3 = phase90;
    TCNT4 = phase180;
    TCNT5 = phase270;
    sei();

    updateDutyForFrequency(targetFrequency);
}

float calculateBentFrequency(uint8_t note, int16_t bendValue) {
    float baseFrequency = pgm_read_float(&noteFrequencies[note - MIN_NOTE]);
    float semitoneOffset = (float)bendValue * pitchBendRange / 8192.0;
    float frequencyMultiplier = pow(2.0, semitoneOffset / 12.0);
    return baseFrequency * frequencyMultiplier;
}

// Each timer runs at 1/4 of the target frequency. Do not remove the /4.0.
uint16_t frequencyToTimerValue(float frequency) {
    uint32_t timerValue = (uint32_t)((F_CPU / (TIMER_PRESCALER * frequency / 4.0)) - 1);
    if (timerValue > 65535) timerValue = 65535;
    return (uint16_t)timerValue;
}

// Log-scale duty mapping across the B2-B6 range
uint8_t calculateOptimalDuty(float frequency) {
    uint8_t calculatedDuty;
    if (frequency <= 123.47) {
        calculatedDuty = 1;
    } else if (frequency >= 1975.5) {
        calculatedDuty = 13;
    } else {
        float logFreq = log(frequency);
        float logMin  = log(123.47);
        float logMax  = log(1975.5);
        float ratio = (logFreq - logMin) / (logMax - logMin);
        calculatedDuty = (uint8_t)(1 + ratio * 12);
    }
    if (calculatedDuty < MIN_DUTY) calculatedDuty = MIN_DUTY;
    if (calculatedDuty > MAX_DUTY) calculatedDuty = MAX_DUTY;
    return calculatedDuty;
}

void updateDutyForFrequency(float frequency) {
    updateDuty(calculateOptimalDuty(frequency));
}

void updateDuty(uint8_t duty) {
    if (duty < MIN_DUTY) duty = MIN_DUTY;
    if (duty > MAX_DUTY) duty = MAX_DUTY;
    currentDuty = duty;

    cli();
    timer_compares[0] = (uint32_t)timer_tops[0] * duty / 100;
    timer_compares[1] = (uint32_t)timer_tops[1] * duty / 100;
    timer_compares[2] = (uint32_t)timer_tops[2] * duty / 100;
    timer_compares[3] = (uint32_t)timer_tops[3] * duty / 100;
    OCR1A = timer_compares[0];
    OCR3A = timer_compares[1];
    OCR4A = timer_compares[2];
    OCR5A = timer_compares[3];
    sei();
}

void startOutput() {
    if (!outputEnabled) {
        cli();
        TCCR1A |= (1 << COM1A1);
        TCCR3A |= (1 << COM3A1);
        TCCR4A |= (1 << COM4A1);
        TCCR5A |= (1 << COM5A1);
        outputEnabled = true;
        sei();
    }
}

void stopOutput() {
    cli();
    TCCR1A &= ~(1 << COM1A1);
    TCCR3A &= ~(1 << COM3A1);
    TCCR4A &= ~(1 << COM4A1);
    TCCR5A &= ~(1 << COM5A1);
    digitalWrite(SOLENOID1_PIN, LOW);
    digitalWrite(SOLENOID2_PIN, LOW);
    digitalWrite(SOLENOID3_PIN, LOW);
    digitalWrite(SOLENOID4_PIN, LOW);
    outputEnabled = false;
    sei();
}

// Idle heartbeat blink
void updateStatusLED() {
    unsigned long currentTime = millis();
    if (!outputEnabled && (currentTime - lastLedUpdate) > 2000) {
        digitalWrite(13, HIGH); delay(10);
        digitalWrite(13, LOW);
        lastLedUpdate = currentTime;
    }
}
