// hw.h - peripheral setup and PWM outputs of the F280049C

#ifndef HW_H
#define HW_H

#include <stdint.h>

void HW_init(void);                 // ePWM, ADC, CMPSS trips, GPIO

// Fast leg A. d = duty of the active (boost) switch, polarity +1/-1, 0 = off.
// syncOn = 0 keeps the synchronous switch off (soft start).
void PWM_fastLeg(float d, int16_t polarity, int16_t syncOn);
// Slow leg: +1 low side on, -1 high side on, 0 both off
void PWM_slowLeg(int16_t polarity);
void PWM_allOff(void);

int16_t TRIP_active(void);          // 1 if a hardware trip (or software trip) happened
uint16_t TRIP_source(void);         // CMPSS flags: bit0 I>+trip, bit1 I<-trip, bit2 Vbus>trip
void TRIP_force(void);              // software trip (e.g. gate-driver fault)
void TRIP_clear(void);

#endif
