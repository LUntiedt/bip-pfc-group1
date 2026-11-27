// main.c - SiC totem-pole PFC, one phase (TIDA-01604 board, F280049C)
// Group 1: L. Untiedt, D. Eckert, J. Rollmann
//
// Structure:
//   adcIsr()  100 kHz, started by ePWM2 at counter = 0:
//             read ADC -> control (control.c) -> PWM (hw.c)
//   main()    initialisation, then the state machine in the background loop
//
// Operation from the CCS watch window:
//   start = 1 / 0           start / stop the converter
//   ctrl.dutyOpenLoop       build 1: duty of the boost switch
//   ctrl.pCmd               build 2: power command [W]
//   clearFault = 1          reset a latched fault

#include "driverlib.h"
#include "device.h"
#include "config.h"
#include "control.h"
#include "hw.h"

enum { ST_IDLE, ST_PRECHARGE, ST_RELAY_ON, ST_RUN, ST_FAULT };

// --- watch window ---
volatile int16_t  state = ST_IDLE;
volatile int16_t  start = 0;
volatile int16_t  clearFault = 0;
volatile uint16_t tripSource = 0;     // bit0 I>+20 A, bit1 I<-20 A, bit2 Vbus>450 V, bit3 driver
volatile float    calVac  = 1.0f;     // gain correction after calibration in build 1
volatile float    calVbus = 1.0f;
Ctrl ctrl;

// --- internal ---
static float iOffset = 2048.0f;       // ADC counts of the current sensor at 0 A
static volatile uint32_t tick = 0;    // counts ISR calls (10 us)
static uint16_t slowCount = 0;

#define MS(x)  ((uint32_t)(x) * 100U)  // milliseconds -> ISR ticks

// ---------------------------------------------------------------------------
__interrupt void adcIsr(void)
{
    GPIO_writePin(GPIO_ISR_TIME, 1);    // scope: pulse width = ISR time (must be < 10 us)

    // 1. Measurements in physical units
    float rawIL = ADC_readResult(ADCARESULT_BASE, ADC_SOC_NUMBER0);
    float rawVN = ADC_readResult(ADCARESULT_BASE, ADC_SOC_NUMBER1);
    float rawVL = ADC_readResult(ADCBRESULT_BASE, ADC_SOC_NUMBER0);
    float rawVB = ADC_readResult(ADCBRESULT_BASE, ADC_SOC_NUMBER1);

    const float toVolt = ADC_VREF / ADC_COUNTS;
    ctrl.iL   = (rawIL - iOffset) * toVolt / I_SENS_GAIN;
    ctrl.vin  = (rawVL - rawVN) * toVolt * K_VAC * calVac;
    ctrl.vbus = rawVB * toVolt * K_VBUS * calVbus;

    // 2. While idle (no current): learn the offset of the current sensor
    if (state == ST_IDLE)
        iOffset += 0.0001f * (rawIL - iOffset);

    // 3. Control and PWM
    if (++slowCount >= 10) {
        slowCount = 0;
        Ctrl_slow(&ctrl, BUILD_LEVEL);
    }
    if (state == ST_RUN) {
        Ctrl_fast(&ctrl, BUILD_LEVEL);
        PWM_slowLeg(ctrl.softStart >= SLOW_LEG_DELAY ? ctrl.polarity : 0);
        PWM_fastLeg(ctrl.duty, ctrl.polarity, ctrl.softStart >= SOFTSTART_STEPS);
    } else {
        PWM_allOff();
    }

    tick++;
    GPIO_writePin(GPIO_ISR_TIME, 0);
    ADC_clearInterruptStatus(ADCB_BASE, ADC_INT_NUMBER1);
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);
}

// Short reset pulse for the latched faults on the gate-driver cards
static void resetDrivers(void)
{
    GPIO_writePin(GPIO_DRV_RST, 1);
    DEVICE_DELAY_US(1000);
    GPIO_writePin(GPIO_DRV_RST, 0);
}

// ---------------------------------------------------------------------------
void main(void)
{
    Device_init();              // clock 100 MHz, peripheral clocks (TI device.c)
    Device_initGPIO();
    Interrupt_initModule();
    Interrupt_initVectorTable();

    HW_init();
    Ctrl_init(&ctrl);
    resetDrivers();

    Interrupt_register(INT_ADCB1, &adcIsr);
    ADC_clearInterruptStatus(ADCB_BASE, ADC_INT_NUMBER1);
    Interrupt_enable(INT_ADCB1);
    EINT;   // enable interrupts
    ERTM;   // enable debug events (watch window while running)

    uint32_t t0 = 0;

    for (;;) {
        // Faults: hardware trip (CMPSS) or gate-driver fault -> latched
        if (CHECK_DRIVER_FAULT &&
            (GPIO_readPin(GPIO_FLT_LEG_A) || GPIO_readPin(GPIO_FLT_SLOW))) {
            TRIP_force();
            tripSource |= 8;
        }
        if (TRIP_active() && state != ST_FAULT) {
            tripSource |= TRIP_source();
            state = ST_FAULT;
        }

        switch (state) {
        case ST_IDLE:                              // relay open, waiting for start
            GPIO_writePin(GPIO_RELAY, 0);
            if (start) { t0 = tick; state = ST_PRECHARGE; }
            break;

        case ST_PRECHARGE:                         // bus charges through the inrush resistor
            if (!start) state = ST_IDLE;
            // bus charged to (close to) the input peak? v_bus^2 > 0.8 V_rms^2 works for AC
            // (peak^2 = 2 V_rms^2) and DC (V_rms = V_dc); V_rms > 20 V = input connected.
            // Test mode without line voltage (testPolarity != 0) skips this check.
            else if (tick - t0 > MS(2000) &&
                     (ctrl.testPolarity != 0 ||
                      (ctrl.vrms2 > 400.0f && ctrl.vbus * ctrl.vbus > 0.8f * ctrl.vrms2))) {
                GPIO_writePin(GPIO_RELAY, 1);   // bypass the inrush resistor
                t0 = tick;
                state = ST_RELAY_ON;
            }
            break;

        case ST_RELAY_ON:                          // wait until the relay contacts have settled
            if (!start) state = ST_IDLE;
            else if (tick - t0 > MS(100)) {
                Ctrl_start(&ctrl);
                state = ST_RUN;
            }
            break;

        case ST_RUN:                               // control runs in adcIsr()
            if (!start) state = ST_IDLE;
            break;

        case ST_FAULT:                             // PWM off by hardware, wait for clearFault
            start = 0;
            if (clearFault) {
                clearFault = 0;
                resetDrivers();
                TRIP_clear();
                if (!TRIP_active()) { tripSource = 0; state = ST_IDLE; }
            }
            break;
        }

        // LED (low = on): blinks while switching, on in fault, off otherwise
        if (state == ST_FAULT)    GPIO_writePin(GPIO_LED, 0);
        else if (state == ST_RUN) GPIO_writePin(GPIO_LED, (tick >> 15) & 1);
        else                      GPIO_writePin(GPIO_LED, 1);
    }
}
