// hw.c - peripheral setup of the F280049C for the totem-pole PFC
//
// ePWM1  slow leg (switched by software force, line frequency)
// ePWM2  fast leg A, 100 kHz, up-down count, triggers the ADC
// ePWM3/4 fast legs B/C (extension), 120 / 240 deg phase shift
// ADC    sampled at counter = 0 (middle of the PWM period) -> average current
// CMPSS1 inductor current > +I_TRIP or < -I_TRIP  -> trip all PWMs (hardware)
// CMPSS4 bus voltage > V_BUS_TRIP                -> trip all PWMs (hardware)

#include "driverlib.h"
#include "device.h"
#include "config.h"
#include "hw.h"

#define NUM_PWM 4
static const uint32_t pwmBase[NUM_PWM] = {EPWM1_BASE, EPWM2_BASE, EPWM3_BASE, EPWM4_BASE};

// Convert a voltage at the ADC pin into a 12-bit CMPSS DAC value
static uint16_t dacValue(float volts)
{
    return (uint16_t)(volts / ADC_VREF * ADC_COUNTS);
}

// ---------------------------------------------------------------------------
// ePWM
// Each switch has its own compare value so that the synchronous switch can be
// turned off on its own during soft start:
//   A (high side): high while counter < CMPA   (centred at counter = 0)
//   B (low side):  high while counter > CMPB   (centred at counter = period)
//   CMPB = CMPA + DEAD_TIME  ->  dead time at both edges
// ---------------------------------------------------------------------------
static void initPwm(void)
{
    SysCtl_disablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);  // stop all time bases

    for (int i = 0; i < NUM_PWM; i++) {
        uint32_t b = pwmBase[i];
        EPWM_setClockPrescaler(b, EPWM_CLOCK_DIVIDER_1, EPWM_HSCLOCK_DIVIDER_1);
        EPWM_setTimeBasePeriod(b, PWM_PERIOD);
        EPWM_setTimeBaseCounter(b, 0);
        EPWM_setTimeBaseCounterMode(b, EPWM_COUNTER_MODE_UP_DOWN);

        EPWM_setActionQualifierAction(b, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_LOW,  EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA);
        EPWM_setActionQualifierAction(b, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_HIGH, EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPA);
        EPWM_setActionQualifierAction(b, EPWM_AQ_OUTPUT_B, EPWM_AQ_OUTPUT_HIGH, EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPB);
        EPWM_setActionQualifierAction(b, EPWM_AQ_OUTPUT_B, EPWM_AQ_OUTPUT_LOW,  EPWM_AQ_OUTPUT_ON_TIMEBASE_DOWN_CMPB);

        // software force acts immediately; start with both outputs forced low
        EPWM_setActionQualifierContSWForceShadowMode(b, EPWM_AQ_SW_IMMEDIATE_LOAD);
        EPWM_setActionQualifierContSWForceAction(b, EPWM_AQ_OUTPUT_A, EPWM_AQ_SW_OUTPUT_LOW);
        EPWM_setActionQualifierContSWForceAction(b, EPWM_AQ_OUTPUT_B, EPWM_AQ_SW_OUTPUT_LOW);

        // trip: both outputs low, latched (one-shot) until TRIP_clear()
        EPWM_setTripZoneAction(b, EPWM_TZ_ACTION_EVENT_TZA, EPWM_TZ_ACTION_LOW);
        EPWM_setTripZoneAction(b, EPWM_TZ_ACTION_EVENT_TZB, EPWM_TZ_ACTION_LOW);
        EPWM_selectDigitalCompareTripInput(b, EPWM_DC_TRIP_TRIPIN4, EPWM_DC_TYPE_DCAH);
        EPWM_setTripZoneDigitalCompareEventCondition(b, EPWM_TZ_DC_OUTPUT_A1, EPWM_TZ_EVENT_DCXH_HIGH);
        EPWM_setDigitalCompareEventSource(b, EPWM_DC_MODULE_A, EPWM_DC_EVENT_1, EPWM_DC_EVENT_SOURCE_ORIG_SIGNAL);
        EPWM_setDigitalCompareEventSyncMode(b, EPWM_DC_MODULE_A, EPWM_DC_EVENT_1, EPWM_DC_EVENT_INPUT_NOT_SYNCED);
        EPWM_enableTripZoneSignals(b, EPWM_TZ_SIGNAL_DCAEVT1);
    }

    // Synchronisation: ePWM1 is the master (sync pulse at counter = 0).
    // ePWM2 = 0 deg, ePWM3 = 120 deg, ePWM4 = 240 deg. One period = 2 x PWM_PERIOD counts.
    EPWM_setSyncOutPulseMode(EPWM1_BASE, EPWM_SYNC_OUT_PULSE_ON_COUNTER_ZERO);

    EPWM_enablePhaseShiftLoad(EPWM2_BASE);
    EPWM_setPhaseShift(EPWM2_BASE, 0);
    EPWM_setCountModeAfterSync(EPWM2_BASE, EPWM_COUNT_MODE_UP_AFTER_SYNC);
    EPWM_setSyncOutPulseMode(EPWM2_BASE, EPWM_SYNC_OUT_PULSE_ON_EPWMxSYNCIN);  // pass on to ePWM3

    EPWM_enablePhaseShiftLoad(EPWM3_BASE);
    EPWM_setPhaseShift(EPWM3_BASE, 2 * PWM_PERIOD / 3);
    EPWM_setCountModeAfterSync(EPWM3_BASE, EPWM_COUNT_MODE_UP_AFTER_SYNC);

    SysCtl_setSyncInputConfig(SYSCTL_SYNC_IN_EPWM4, SYSCTL_SYNC_IN_SRC_EPWM1SYNCOUT); // reset value is "none"
    EPWM_enablePhaseShiftLoad(EPWM4_BASE);
    EPWM_setPhaseShift(EPWM4_BASE, 2 * PWM_PERIOD / 3);
    EPWM_setCountModeAfterSync(EPWM4_BASE, EPWM_COUNT_MODE_DOWN_AFTER_SYNC);

    // ePWM2 starts the ADC conversions at counter = 0
    EPWM_setADCTriggerSource(EPWM2_BASE, EPWM_SOC_A, EPWM_SOC_TBCTR_ZERO);
    EPWM_setADCTriggerEventPrescale(EPWM2_BASE, EPWM_SOC_A, 1);
    EPWM_enableADCTrigger(EPWM2_BASE, EPWM_SOC_A);

    SysCtl_enablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);   // start all time bases together
}

// ---------------------------------------------------------------------------
// ADC: internal 3.3 V reference (controlCARD switch S8 to the left)
//   ADC-A: SOC0 = A2 inductor current, SOC1 = A3 neutral voltage
//   ADC-B: SOC0 = B3 line voltage,     SOC1 = B4 bus voltage
// ---------------------------------------------------------------------------
static void initAdc(void)
{
    // ADC-C is not used, but its reference pin is shared with ADC-B -> same setting
    ADC_setVREF(ADCC_BASE, ADC_REFERENCE_INTERNAL, ADC_REFERENCE_3_3V);
    const uint32_t adcs[2] = {ADCA_BASE, ADCB_BASE};
    for (int i = 0; i < 2; i++) {
        ADC_setVREF(adcs[i], ADC_REFERENCE_INTERNAL, ADC_REFERENCE_3_3V);
        ADC_setPrescaler(adcs[i], ADC_CLK_DIV_2_0);
        ADC_setInterruptPulseMode(adcs[i], ADC_PULSE_END_OF_CONV);
        ADC_enableConverter(adcs[i]);
    }
    DEVICE_DELAY_US(1000);   // ADC power-up

    // sample window 15 SYSCLK cycles = 150 ns
    ADC_setupSOC(ADCA_BASE, ADC_SOC_NUMBER0, ADC_TRIGGER_EPWM2_SOCA, ADC_CH_ADCIN2, 15);
    ADC_setupSOC(ADCA_BASE, ADC_SOC_NUMBER1, ADC_TRIGGER_EPWM2_SOCA, ADC_CH_ADCIN3, 15);
    ADC_setupSOC(ADCB_BASE, ADC_SOC_NUMBER0, ADC_TRIGGER_EPWM2_SOCA, ADC_CH_ADCIN3, 15);
    ADC_setupSOC(ADCB_BASE, ADC_SOC_NUMBER1, ADC_TRIGGER_EPWM2_SOCA, ADC_CH_ADCIN4, 15);

    // interrupt when ADC-B has finished its second conversion (both ADCs run in parallel)
    ADC_setInterruptSource(ADCB_BASE, ADC_INT_NUMBER1, ADC_SOC_NUMBER1);
    ADC_enableInterrupt(ADCB_BASE, ADC_INT_NUMBER1);
    ADC_clearInterruptStatus(ADCB_BASE, ADC_INT_NUMBER1);
}

// ---------------------------------------------------------------------------
// CMPSS: analog comparators against an internal DAC, independent of the CPU.
// Output -> ePWM X-BAR TRIP4 -> trip zone of all ePWMs.
// ---------------------------------------------------------------------------
static void initTrips(void)
{
    // CMPSS1 on pin A2 (inductor current), CMPSS4 on pin B4 (bus voltage)
    ASysCtl_selectCMPHPMux(ASYSCTL_CMPHPMUX_SELECT_1, 0);
    ASysCtl_selectCMPLPMux(ASYSCTL_CMPLPMUX_SELECT_1, 0);
    ASysCtl_selectCMPHPMux(ASYSCTL_CMPHPMUX_SELECT_4, 0);

    // Over-current, both directions (the current is negative in the negative half wave)
    CMPSS_enableModule(CMPSS1_BASE);
    CMPSS_configDAC(CMPSS1_BASE, CMPSS_DACREF_VDDA | CMPSS_DACVAL_SYSCLK | CMPSS_DACSRC_SHDW);
    CMPSS_configHighComparator(CMPSS1_BASE, CMPSS_INSRC_DAC);                       // trips if I > +I_TRIP
    CMPSS_configLowComparator(CMPSS1_BASE, CMPSS_INSRC_DAC | CMPSS_INV_INVERTED);   // trips if I < -I_TRIP
    CMPSS_setDACValueHigh(CMPSS1_BASE, dacValue(I_SENS_ZERO + I_SENS_GAIN * I_TRIP));   // 2.97 V
    CMPSS_setDACValueLow(CMPSS1_BASE,  dacValue(I_SENS_ZERO - I_SENS_GAIN * I_TRIP));   // 0.33 V

    // Over-voltage of the bus
    CMPSS_enableModule(CMPSS4_BASE);
    CMPSS_configDAC(CMPSS4_BASE, CMPSS_DACREF_VDDA | CMPSS_DACVAL_SYSCLK | CMPSS_DACSRC_SHDW);
    CMPSS_configHighComparator(CMPSS4_BASE, CMPSS_INSRC_DAC);
    CMPSS_setDACValueHigh(CMPSS4_BASE, dacValue(V_BUS_TRIP / K_VBUS));                 // 2.27 V

    // Digital filter against switching noise: 7 of 10 samples at 100 MHz must agree (~100 ns)
    CMPSS_configFilterHigh(CMPSS1_BASE, 0, 10, 7);
    CMPSS_configFilterLow(CMPSS1_BASE, 0, 10, 7);
    CMPSS_configFilterHigh(CMPSS4_BASE, 0, 10, 7);
    CMPSS_initFilterHigh(CMPSS1_BASE);
    CMPSS_initFilterLow(CMPSS1_BASE);
    CMPSS_initFilterHigh(CMPSS4_BASE);
    CMPSS_configOutputsHigh(CMPSS1_BASE, CMPSS_TRIP_FILTER | CMPSS_TRIPOUT_FILTER);
    CMPSS_configOutputsLow(CMPSS1_BASE,  CMPSS_TRIP_FILTER | CMPSS_TRIPOUT_FILTER);
    CMPSS_configOutputsHigh(CMPSS4_BASE, CMPSS_TRIP_FILTER | CMPSS_TRIPOUT_FILTER);
    CMPSS_clearFilterLatchHigh(CMPSS1_BASE);
    CMPSS_clearFilterLatchLow(CMPSS1_BASE);
    CMPSS_clearFilterLatchHigh(CMPSS4_BASE);

    XBAR_setEPWMMuxConfig(XBAR_TRIP4, XBAR_EPWM_MUX00_CMPSS1_CTRIPH_OR_L);
    XBAR_setEPWMMuxConfig(XBAR_TRIP4, XBAR_EPWM_MUX06_CMPSS4_CTRIPH);
    XBAR_enableEPWMMux(XBAR_TRIP4, XBAR_MUX00 | XBAR_MUX06);
}

// ---------------------------------------------------------------------------
// GPIO
// ---------------------------------------------------------------------------
static void gpioOut(uint32_t pin, uint32_t config, uint32_t value)
{
    GPIO_writePin(pin, value);
    GPIO_setPinConfig(config);
    GPIO_setPadConfig(pin, GPIO_PIN_TYPE_STD);
    GPIO_setDirectionMode(pin, GPIO_DIR_MODE_OUT);
}

static void gpioIn(uint32_t pin, uint32_t config)
{
    GPIO_setPinConfig(config);
    GPIO_setPadConfig(pin, GPIO_PIN_TYPE_STD);
    GPIO_setDirectionMode(pin, GPIO_DIR_MODE_IN);
}

static void initGpio(void)
{
    // PWM pins: slow leg (ePWM1) and fast leg A (ePWM2)
    GPIO_setPinConfig(GPIO_0_EPWM1_A);
    GPIO_setPinConfig(GPIO_1_EPWM1_B);
    GPIO_setPinConfig(GPIO_2_EPWM2_A);
    GPIO_setPinConfig(GPIO_3_EPWM2_B);
#if NUM_PHASES == 3
    GPIO_setPinConfig(GPIO_4_EPWM3_A);
    GPIO_setPinConfig(GPIO_5_EPWM3_B);
    GPIO_setPinConfig(GPIO_6_EPWM4_A);
    GPIO_setPinConfig(GPIO_7_EPWM4_B);
#endif

    gpioOut(GPIO_RELAY,     GPIO_12_GPIO12, 0);   // inrush relay open
    gpioOut(GPIO_DRV_RST,   GPIO_17_GPIO17, 0);   // gate-driver reset inactive
    gpioOut(GPIO_ISR_TIME,  GPIO_15_GPIO15, 0);   // scope: ISR duration
    gpioOut(GPIO_LED,       GPIO_34_GPIO34, 1);   // LED off (low = on)
    gpioIn(GPIO_FLT_LEG_A,  GPIO_25_GPIO25);      // high = driver fault
    gpioIn(GPIO_FLT_SLOW,   GPIO_16_GPIO16);
}

// ---------------------------------------------------------------------------
void HW_init(void)
{
    initGpio();
    initPwm();
    initAdc();
    initTrips();
    TRIP_clear();
}

// ---------------------------------------------------------------------------
// PWM outputs
// ---------------------------------------------------------------------------
typedef EPWM_ActionQualifierSWOutput Force;   // DISABLED (normal PWM), OUTPUT_LOW, OUTPUT_HIGH

static void forceOutputs(uint32_t b, Force forceA, Force forceB)
{
    EPWM_setActionQualifierContSWForceAction(b, EPWM_AQ_OUTPUT_A, forceA);
    EPWM_setActionQualifierContSWForceAction(b, EPWM_AQ_OUTPUT_B, forceB);
}

void PWM_fastLeg(float d, int16_t polarity, int16_t syncOn)
{
    if (polarity == 0) {
        for (int i = 1; i < NUM_PHASES + 1; i++) {
            forceOutputs(pwmBase[i], EPWM_AQ_SW_OUTPUT_LOW, EPWM_AQ_SW_OUTPUT_LOW);
            // load "off" compare values, so the first pulse after the zero crossing starts short
            EPWM_setCounterCompareValue(pwmBase[i], EPWM_COUNTER_COMPARE_A, 1);
            EPWM_setCounterCompareValue(pwmBase[i], EPWM_COUNTER_COMPARE_B, PWM_PERIOD - 1);
        }
        return;
    }

    // compare values: the active switch gets exactly duty d
    int16_t cmpA, cmpB;
    if (polarity > 0) {                         // active = low side (B)
        cmpB = (int16_t)(PWM_PERIOD * (1.0f - d));
        cmpA = cmpB - DEAD_TIME;
    } else {                                    // active = high side (A)
        cmpA = (int16_t)(PWM_PERIOD * d);
        cmpB = cmpA + DEAD_TIME;
    }
    if (cmpA < 1) cmpA = 1;                     // keep away from the turning points
    if (cmpB > PWM_PERIOD - 1) cmpB = PWM_PERIOD - 1;

    // the synchronous switch is the one that is not active
    Force fA = EPWM_AQ_SW_DISABLED, fB = EPWM_AQ_SW_DISABLED;
    if (!syncOn) {
        if (polarity > 0) fA = EPWM_AQ_SW_OUTPUT_LOW;
        else              fB = EPWM_AQ_SW_OUTPUT_LOW;
    }

    for (int i = 1; i < NUM_PHASES + 1; i++) {  // legs B/C get the same duty (extension, open loop)
        EPWM_setCounterCompareValue(pwmBase[i], EPWM_COUNTER_COMPARE_A, (uint16_t)cmpA);
        EPWM_setCounterCompareValue(pwmBase[i], EPWM_COUNTER_COMPARE_B, (uint16_t)cmpB);
        forceOutputs(pwmBase[i], fA, fB);
    }
}

void PWM_slowLeg(int16_t polarity)
{
    if (polarity > 0)      forceOutputs(EPWM1_BASE, EPWM_AQ_SW_OUTPUT_LOW,  EPWM_AQ_SW_OUTPUT_HIGH);
    else if (polarity < 0) forceOutputs(EPWM1_BASE, EPWM_AQ_SW_OUTPUT_HIGH, EPWM_AQ_SW_OUTPUT_LOW);
    else                   forceOutputs(EPWM1_BASE, EPWM_AQ_SW_OUTPUT_LOW,  EPWM_AQ_SW_OUTPUT_LOW);
}

void PWM_allOff(void)
{
    PWM_slowLeg(0);
    PWM_fastLeg(0.0f, 0, 0);
}

// ---------------------------------------------------------------------------
// Trips
// ---------------------------------------------------------------------------
int16_t TRIP_active(void)
{
    return (EPWM_getTripZoneFlagStatus(EPWM2_BASE) & EPWM_TZ_FLAG_OST) != 0;
}

uint16_t TRIP_source(void)
{
    uint16_t s = 0;
    if (CMPSS_getStatus(CMPSS1_BASE) & CMPSS_STS_HI_LATCHFILTOUT) s |= 1;
    if (CMPSS_getStatus(CMPSS1_BASE) & CMPSS_STS_LO_LATCHFILTOUT) s |= 2;
    if (CMPSS_getStatus(CMPSS4_BASE) & CMPSS_STS_HI_LATCHFILTOUT) s |= 4;
    return s;
}

void TRIP_force(void)
{
    for (int i = 0; i < NUM_PWM; i++)
        EPWM_forceTripZoneEvent(pwmBase[i], EPWM_TZ_FORCE_EVENT_OST);
}

void TRIP_clear(void)
{
    CMPSS_clearFilterLatchHigh(CMPSS1_BASE);
    CMPSS_clearFilterLatchLow(CMPSS1_BASE);
    CMPSS_clearFilterLatchHigh(CMPSS4_BASE);
    for (int i = 0; i < NUM_PWM; i++) {
        EPWM_clearTripZoneFlag(pwmBase[i], EPWM_TZ_INTERRUPT | EPWM_TZ_FLAG_OST | EPWM_TZ_FLAG_DCAEVT1);
        EPWM_clearOneShotTripZoneFlag(pwmBase[i], EPWM_TZ_OST_FLAG_DCAEVT1);
    }
}
