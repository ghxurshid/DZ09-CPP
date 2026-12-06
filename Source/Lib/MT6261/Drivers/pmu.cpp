/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2022 - 2019 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
/*---------------------------------------------------------------------------
 * PMU — Power Management Unit (battery / charger / PWRKEY / vibrator / ISINKs)
 *
 * Purpose:
 *   Single point of access for everything on the analog die:
 *     - Battery voltage / charge level measurement
 *     - Charger detect, charging current control, charger WDT
 *     - PWRKEY edge detection (short press) + long-press behaviour
 *       (hardware reboot / shutdown selector)
 *     - Vibrator motor enable + voltage
 *     - ISINKs (constant-current LED outputs — also drives the backlight
 *       on this PCB when BL is in BM_PWM mode)
 *     - VUSB / VMC regulators (USB OTG and SD card power rails)
 *
 * Public API (key subset):
 *   Initialize()                      bring ADIE up, attach internal ISR.
 *   IsPowerKeyPressed()               instantaneous key state.
 *   SetPWRKEYHandler(fn)              fn called from ISR on PWRKEY edge.
 *   SetPWRKEYLongPressFunction(LPF, en) hardware-level long-press: REBOOT
 *                                      or SHUTDOWN; no software involved.
 *   IsChargerConnected() / IsBatteryCharging()
 *   GetBatteryVoltageMV()             raw mV.
 *   GetBatteryChargeLevel()           0–100% (uses an internal filter
 *                                     averaging BATPARAMFILTERSIZE samples).
 *   SetISINK{Mode,Output,Parameters}  used by the backlight driver.
 *   SetVibrationOutput(enable)        toggles VIBR rail at VIBRVOLTAGE.
 *   TurnOnVUSB / TurnOnVMC / SetVoltageVMC
 *
 * Threats / hazards:
 *   - The PWRKEY handler runs in IRQ context. Heavy work (malloc, GUI)
 *     should be funnelled through Em.PostEvent — see [[pwrkey]].
 *   - LongPressFunction is irreversible from a user-perspective: enabling
 *     LPF_SHUTDOWN with a short hold will power the device off — there is
 *     no software prompt. Tune it deliberately.
 *   - GetBatteryVoltageMV requires AUXADC ready and the battery filter
 *     to have accumulated samples; first call after boot may read low.
 *   - Charger WDT (SetChargerWDTEnabled) must be kicked or the charger
 *     IC will fold back — call SetChargerWDTInterval before enabling.
 *   - ISINK channels share a regulator — over-driving (high I × many
 *     channels) browns out the analog die.
 *   - VBAT below ~3.1 V (BATLOVOLTAGE) is "shutdown imminent"; firmware
 *     should warn the user and save state.
 *
 * Design Patterns:
 *   Singleton — single analog die.
 *   Facade    — bundles charger / battery / key / ISINK behind one API.
 * SOLID:
 *   SRP — analog-die access only; high-level power policy is elsewhere.
 *---------------------------------------------------------------------------*/
#include "systemconfig.h"
#include "pmu.h"

#define BATPARAMFILTERSIZE          128
#define BATPARAMAVERAGESIZE         4
#define CHARGERONDEBOUNCE           (3 * 2)
#define BATHIVOLTAGE                4000
#define BATLOVOLTAGE                3100
#define RECHARGEVOLTAGE             3800
#define RECHARGETIMEOUT             (10 * 2)
#ifndef BATMAXCURRENT
#define BATMAXCURRENT               0
#endif
#ifndef BATMINCURRENT
#define BATMINCURRENT               0
#endif

#if (APPUSEBATTERY == 0) && (APPUSEPWKEY == 0)
#define PMUINITEMPTY
#endif

PMU& Pmu = PMU::GetInstance();

typedef struct
{
    uint16_t Limit;
    uint8_t  BitValue;
    uint8_t  USBDLMaxCurrent;
} TCURRLIMIT;

const TCURRLIMIT BatCurrentLimits[] =
{
    {  70,   CS_VTH_70mA, 0x12},
    { 200,  CS_VTH_200mA, 0x18},
    { 300,  CS_VTH_300mA, 0x28},
    { 450,  CS_VTH_450mA, 0x59},
    { 550,  CS_VTH_550mA, 0x59},
    { 650,  CS_VTH_650mA, 0x59},
    { 700,  CS_VTH_700mA, 0x59},
    { 800,  CS_VTH_800mA, 0x59},
    { 900,  CS_VTH_900mA, 0x59},
    {1000, CS_VTH_1000mA, 0x59},
    {1100, CS_VTH_1100mA, 0x59},
    {1200, CS_VTH_1200mA, 0x59},
    {1300, CS_VTH_1300mA, 0x59},
    {1400, CS_VTH_1400mA, 0x59},
    {1500, CS_VTH_1500mA, 0x59},
    {1600, CS_VTH_1600mA, 0x59}
};

/* File-scope state — accessed by PMU class static methods and the
 * static callback handlers registered with NVIC / LRT. */
static boolean  PrevChargerState, BatteryCharging;
static pTIMER   ChargerTimer;
static uint16_t VBat, ISense;
static uint32_t ChargeOnDebounce;
static uint32_t RechargeTimeout;
static void (*PWRKEYAppHandler)(boolean Pressed);
static uint16_t ChargeLevel;
static boolean  FirstMeasurememnt;
static uint16_t MathVBatArray[BATPARAMFILTERSIZE];
static uint16_t MathISenseArray[BATPARAMFILTERSIZE];

int8_t PMU::GetChargingParams(uint16_t TestValue)
{
    int8_t i = sizeof(BatCurrentLimits) / sizeof(BatCurrentLimits[0]) - 1;

    for(; i >= 0; i--)
        if (TestValue >= BatCurrentLimits[i].Limit)
            return i;

    return -1;
}

boolean PMU::IsChargerEnabled()
{
    return !!(CHR_CON0 & CHR_EN);
}

void PMU::ChargerEnable(boolean Enable)
{
    int8_t ParamIndex = GetChargingParams(BATMAXCURRENT);

    CHR_CON15 = (ParamIndex != -1) ? BatCurrentLimits[ParamIndex].USBDLMaxCurrent : 0;
    CHR_CON0 = RG_VCDT_HV_VTH(HV_VTH_600V) | RG_VCDT_LV_VTH(LV_VTH_430V);
    CHR_CON1 = RG_VBAT_CV_VTH(CV_VTH_42000V) | RG_VBAT_CC_VTH(CC_VTH_3300V);
    CHR_CON5 = (CHR_CON5 & ~RG_VBAT_OV_VTH(-1)) | RG_VBAT_OV_VTH(OV_VTH_425V) | RG_VBAT_OV_DEG | RG_VBAT_OV_EN;
    CHR_CON10 = RG_ADCIN_VBAT_EN;
    CHR_CON12 = RG_LOW_ICH_DB(4) | RG_ULC_DET_EN | RG_HWCV_EN | RG_CSDAC_MODE;

    CHR_CON11 = RG_BC11_RST;

    Pmu.SetChargerWDTEnabled(false);

    if (Enable && (ParamIndex != -1) && Pmu.IsChargerConnected())
    {
        CHR_CON1 |= RG_VBAT_CC_EN | RG_VBAT_CV_EN;
        CHR_CON2 = RG_CS_EN | RG_CS_VTH(BatCurrentLimits[ParamIndex].BitValue);
        CHR_CON4 = RG_CSDAC_DLY(STP_DLY128us) | RG_CSDAC_STP(CSDAC_STP_1_0cpS) |
                   RG_CSDAC_STP_DEC(STP_DEC_1_0cpS) | RG_CSDAC_STP_INC(STP_INC_1_0cpS);
        CHR_CON10 |= RG_ADCIN_CHR_EN | RG_ADCIN_VSEN_EN;
        CHR_CON0 |= CHR_EN | RG_CSDAC_EN;
    }
    else
    {
        CHR_CON0 &= ~(RG_CSDAC_EN | CHR_EN);
        CHR_CON1 &= ~(RG_VBAT_CC_EN | RG_VBAT_CV_EN);
        CHR_CON2 &= RG_CS_EN;
        CHR_CON10 &= ~(RG_ADCIN_CHR_EN | RG_ADCIN_VSEN_EN);
    }
}

int16_t PMU::FilterADCMeasures(int16_t *Data, uint16_t Size, uint16_t AverageSize)
{
    int16_t  Delta = 1;
    uint16_t i, j = Size, Index = 0;
    int32_t  Sum;

    while(j > AverageSize)
    {
        i = --j;
        while(i--)
        {
            if (Data[Index] > Data[Index + 1])
            {
                int16_t tmpData = Data[Index];

                Data[Index] = Data[Index + 1];
                Data[Index + 1] = tmpData;
            }
            if (!i) Delta = -Delta;
            Index += Delta;
        }
    }

    Sum = 0;
    while(j--) Sum += Data[Index++];
    Sum = (Sum + AverageSize / 2) / AverageSize;

    return Sum;
}

void PMU::MeasureChargeParams()
{
    uint16_t tmpADCValues[2], i;
    int16_t  tmpValue;

    for(i = 0; i < BATPARAMFILTERSIZE; i++)
    {
        Auxadc.MeasureMultiple(tmpADCValues, ADC_ISENSE | ADC_VBAT);
        MathVBatArray[i] = tmpADCValues[0];
        MathISenseArray[i] = tmpADCValues[1];
    }

    tmpADCValues[0] = FilterADCMeasures(reinterpret_cast<int16_t *>(MathVBatArray), BATPARAMFILTERSIZE, BATPARAMAVERAGESIZE);
    tmpADCValues[1] = FilterADCMeasures(reinterpret_cast<int16_t *>(MathISenseArray), BATPARAMFILTERSIZE, BATPARAMAVERAGESIZE);

    VBat = (5600 * tmpADCValues[0]) / 0x03FF;
    tmpValue = (5600 * tmpADCValues[1]) / 0x03FF;
    ISense = (tmpValue >= VBat) ? 5 * (tmpValue - VBat) : 0;

    tmpValue = (VBat < BATLOVOLTAGE) ? 0 : VBat - BATLOVOLTAGE;
    tmpValue = min((1000 * tmpValue) / (BATHIVOLTAGE - BATLOVOLTAGE), 1000);

    if (tmpValue != ChargeLevel)
    {
        if (FirstMeasurememnt)
        {
            ChargeLevel = tmpValue;
            FirstMeasurememnt = false;
        }
        else
        {
            tmpValue -= ChargeLevel;
            ChargeLevel += ((tmpValue < 0) ? tmpValue - 7 : tmpValue + 7) / 8;
        }
    }
}

void PMU::ChargerTimerHandler(pTIMER Timer)
{
    (void)Timer;
    boolean ChargerState = Pmu.IsChargerConnected();

    if (PrevChargerState != ChargerState)
    {
        DebugPrint("PMU charger %s!\r\n", (ChargerState) ? "connected" : "disconnected");
        PrevChargerState = ChargerState;
        ChargerEnable(ChargerState);
    }
    MeasureChargeParams();

    if (ChargerState)
    {
        if (CHR_CON1 & RGS_VBAT_CV_DET)
        {
            if (CHR_CON1 & RG_VBAT_CC_EN)
                CHR_CON1 &= ~RG_VBAT_CC_EN;
        }
        if (ISense)
        {
            if (ISense <= BATMINCURRENT)
            {
                ChargeOnDebounce = 0;
                ChargerEnable(false);
                if (BatteryCharging)
                    DebugPrint("PMU charging complete!\r\n");
            }
            else if (ChargeOnDebounce < CHARGERONDEBOUNCE) ChargeOnDebounce++;
        }
        else
        {
            if (ChargeOnDebounce) ChargeOnDebounce--;
            if (VBat < RECHARGEVOLTAGE)
            {
                if (RechargeTimeout) RechargeTimeout--;
                else
                {
                    DebugPrint("PMU restart charging!\r\n");
                    if (IsChargerEnabled()) ChargerEnable(false);
                    ChargerEnable(true);
                    RechargeTimeout = RECHARGETIMEOUT;
                }
            }
            else RechargeTimeout = 0;
        }
    }
    else ChargeOnDebounce = RechargeTimeout = 0;

    if (BatteryCharging != (ChargeOnDebounce == CHARGERONDEBOUNCE))
    {
        if (!BatteryCharging && (ChargeOnDebounce == CHARGERONDEBOUNCE))
        {
            BatteryCharging = true;
            DebugPrint("PMU charging started!\r\n");
        }
        else if (ChargeOnDebounce == 0) BatteryCharging = false;
    }
}

void PMU::InterruptHandler()
{
    ChargeOnDebounce = 0;
    BatteryCharging = false;
    Usb.OnCableDisconnect();
}

void PMU::PWRKeyInterruptHandler()
{
#if (APPUSEPWKEY != 0)
    if (PWRKEYAppHandler != nullptr)
        PWRKEYAppHandler(Pmu.IsPowerKeyPressed());
#endif
}

boolean PMU::IsPowerKeyPressed()
{
    return (STRUP_CON0 & QI_PWRKEY_DEB) ? false : true;
}

void PMU::SetPWRKEYHandler(void (*Handler)(boolean Pressed))
{
#if (APPUSEPWKEY != 0)
    uint32_t intflags = __disable_interrupts();

    PWRKEYAppHandler = Handler;
    __restore_interrupts(intflags);
#endif
}

void PMU::SetPWRKEYLongPressFunction(TLPFUNC Function, boolean Enabled)
{
    uint32_t intflags = __disable_interrupts();

    DebugPrint("PWRKEY long press function set to ");

    if      (Function == LPF_REBOOT)   TEST_CON0 &= ~RG_LNGP_SHUTDOWN_SEL;
    else if (Function == LPF_SHUTDOWN) TEST_CON0 |= RG_LNGP_SHUTDOWN_SEL;
    else return;

    TEST_CON0 = (TEST_CON0 & ~RG_PWRKEY_RST_EN) | (Enabled) ? RG_PWRKEY_RST_EN : 0;

    TEST_CON0 &= ~RG_PWRKEY_RST_FUNC_SET;
    TEST_CON0 |= RG_PWRKEY_RST_FUNC_SET;
    TEST_CON0 &= ~RG_PWRKEY_RST_FUNC_SET;

    DebugPrint("%s\r\n", (Function == LPF_REBOOT) ? "LPF_REBOOT" : "LPF_SHUTDOWN");

    __restore_interrupts(intflags);
}

void PMU::SetChargerWDTEnabled(boolean Enabled)
{
    CHR_CON9 |= RG_CHRWDT_WR;
    if (Enabled) CHR_CON9 |= RG_CHRWDT_EN;
    else CHR_CON9 &= ~RG_CHRWDT_EN;

    while(CHR_CON9 & RGS_CHRWDT_OUT) {}

    CHR_CON9 |= CHRWDT_FLAG_WR;
}

void PMU::SetChargerWDTInterval(uint8_t Interval)
{
    CHR_CON9 = (CHR_CON9 & ~RG_CHRWDT_TD(-1)) | RG_CHRWDT_TD(Interval) | RG_CHRWDT_WR;

    while(CHR_CON9 & RGS_CHRWDT_OUT) {}

    CHR_CON9 |= CHRWDT_FLAG_WR;
}

boolean PMU::IsChargerConnected()
{
    return (CHR_CON0 & RGS_CHRDET) ? true : false;
}

boolean PMU::IsBatteryCharging()
{
#if (APPUSEBATTERY != 0)
    return BatteryCharging;
#else
    return false;
#endif
}

uint16_t PMU::GetBatteryVoltageMV()
{
#if (APPUSEBATTERY != 0)
    MeasureChargeParams();
    return VBat;
#else
    return 4200;
#endif
}

uint16_t PMU::GetBatteryChargeLevel()
{
#if (APPUSEBATTERY != 0)
    return ChargeLevel;
#else
    return 1000;
#endif
}

void PMU::EnableUSBDLMode()
{
    CHR_CON10 &= ~(RG_USBDL_SET | RG_USBDL_RST);
    STRUP_CON0 |= RG_USBDL_EN;
}

void PMU::DisableUSBDLMode()
{
    STRUP_CON0 &= ~RG_USBDL_EN;
#if (APPUSEBATTERY != 0)
    CHR_CON10 = (CHR_CON10 & ~RG_USBDL_SET) | RG_USBDL_RST;
#else
    CHR_CON10 = (CHR_CON10 | RG_USBDL_SET) | RG_USBDL_RST;
#endif
}

void PMU::SetVibrationOutput(boolean Enable)
{
#ifdef VIBRVOLTAGE
    uint16_t En = (Enable) ? RG_VIBR_EN : 0;

#if VIBRVOLTAGE == VIBR_VO18V
    VIBR_CON0 = RG_VIBR_VOSEL(VIBR_VO18V) | VIBR_ON_SEL | En;
#elif VIBRVOLTAGE == VIBR_VO28V
    VIBR_CON0 = RG_VIBR_VOSEL(VIBR_VO28V) | VIBR_ON_SEL | En;
#elif VIBRVOLTAGE == VIBR_VO30V
    VIBR_CON0 = RG_VIBR_VOSEL(VIBR_VO30V) | VIBR_ON_SEL | En;
#endif
#endif
}

void PMU::DisableISINKs()
{
    SetISINKOutput(ISINK_CH0, false);
    SetISINKOutput(ISINK_CH1, false);
}

void PMU::SetISINKMode(boolean UsePWM)
{
    if (UsePWM) ISINKS_CON0 = ISINKS_MODE_PWM;
    else ISINKS_CON0 = ISINKS_MODE_SINK;
}

void PMU::SetISINKOutput(ISINKCHNL Channel, boolean Enable)
{
    volatile uint16_t *ISINK_CON;

    if      (Channel == ISINK_CH0) ISINK_CON = &ISINK0_CON0;
    else if (Channel == ISINK_CH1) ISINK_CON = &ISINK1_CON0;
    else return;

    if (Enable) *ISINK_CON |= NI_ISINKS_CH0_EN;
    else *ISINK_CON &= ~NI_ISINKS_CH0_EN;

    *ISINK_CON &= ~NI_ISINKS_CH0_EN;
}

void PMU::SetISINKParameters(ISINKCHNL Channel, ICVAL Value, boolean Enable)
{
    volatile uint16_t *ISINK_CON;
    uint16_t En;

    if      (Channel == ISINK_CH0) ISINK_CON = &ISINK0_CON0;
    else if (Channel == ISINK_CH1) ISINK_CON = &ISINK1_CON0;
    else return;

    En = (Enable) ? NI_ISINKS_CH0_EN : 0;

    switch (Value)
    {
    case IC_4mA:
        *ISINK_CON = RG_ISINKS_CH0(ISINKS_CH0_4mA)  | En;
        break;
    case IC_8mA:
        *ISINK_CON = RG_ISINKS_CH0(ISINKS_CH0_8mA)  | En;
        break;
    case IC_12mA:
        *ISINK_CON = RG_ISINKS_CH0(ISINKS_CH0_12mA) | En;
        break;
    case IC_16mA:
        *ISINK_CON = RG_ISINKS_CH0(ISINKS_CH0_16mA) | En;
        break;
    case IC_20mA:
        *ISINK_CON = RG_ISINKS_CH0(ISINKS_CH0_20mA) | En;
        break;
    case IC_24mA:
        *ISINK_CON = RG_ISINKS_CH0(ISINKS_CH0_24mA) | En;
        break;
    case IC_32mA:
        *ISINK_CON = RG_ISINKS_CH0(ISINKS_CH0_16mA) | RG_ISINK0_DOUBLE | En;
        break;
    case IC_40mA:
        *ISINK_CON = RG_ISINKS_CH0(ISINKS_CH0_20mA) | RG_ISINK0_DOUBLE | En;
        break;
    case IC_48mA:
        *ISINK_CON = RG_ISINKS_CH0(ISINKS_CH0_24mA) | RG_ISINK0_DOUBLE | En;
        break;
    }
}

void PMU::TurnOnVUSB(boolean Enable)
{
    if (Enable) VUSB_CON0 |= RG_VUSB_EN;
    else VUSB_CON0 &= ~RG_VUSB_EN;
}

void PMU::TurnOnVMC(boolean Enable)
{
    uint16_t En = (Enable) ? RG_VMC_EN : 0;

    VMC_CON0 = (VMC_CON0 & ~RG_VMC_EN) | VMC_ON_SEL | En;
    if (En)
    {
    }
}

boolean PMU::SetVoltageVMC(TVMC Voltage)
{
    switch (Voltage)
    {
    case VMC_VO18V:
    case VMC_VO28V:
    case VMC_VO30V:
    case VMC_VO33V:
        VMC_CON0 = (VMC_CON0 & ~RG_VMC_VOSEL(-1)) | RG_VMC_VOSEL(Voltage);
        return true;
    default:
        return false;
    }
}

TVMC PMU::GetSelectedVoltageVMC()
{
    TVMC VMC = static_cast<TVMC>((VMC_CON0 & RG_VMC_VOSEL(-1)) >> RG_VMC_VOSEL_MASK_OFFSET);

    return VMC;
}

boolean PMU::Initialize()
{
    boolean Result = true;

    DisableUSBDLMode();

#ifdef PMUINITEMPTY
    DebugPrint("...Complete.\r\n");
#else
    DebugPrint(":\r\n");
#endif

#if (APPUSEBATTERY != 0)
    ChargeLevel = 1000;
    FirstMeasurememnt = true;

    do
    {
        DebugPrint(" Battery charger...");

        if (!Auxadc.Enable())
        {
            DebugPrint("Failed! Can not enable AUXADC.\r\n");
            Result = false;
            break;
        }
        if (ChargerTimer == nullptr)
        {
            ChargerTimer = Lrt.Create(500, ChargerTimerHandler, static_cast<TMRFLAGS>(TF_AUTOREPEAT | TF_ENABLED));
            if (ChargerTimer == nullptr)
            {
                DebugPrint("Failed! Can not create timer.\r\n");
                Result = false;
                break;
            }
        }
        if (!Nvic.RegisterEINT(ADIE_EINT_CHRDET, InterruptHandler,
                               ADIE_EINT_SENS_EDGE, ADIE_EINT_POLHIGH, 0, false) ||
                !Nvic.EnableEINT(ADIE_EINT_CHRDET))
        {
            DebugPrint("Failed! Can not register interrupt.\r\n");
            Result = false;
            break;
        }
    }
    while(0);

    if (Result) DebugPrint("Complete.\r\n");
    else
    {
        Nvic.UnregisterEINT(ADIE_EINT_CHRDET);
        Auxadc.Disable();
        if (ChargerTimer != nullptr)
        {
            Lrt.Destroy(ChargerTimer);
            ChargerTimer = nullptr;
        }
    }
#else
    SetChargerWDTEnabled(false);
    CHR_CON11 = RG_BC11_RST;
#endif

#if (APPUSEPWKEY != 0)
    DebugPrint(" Registering powerkey handler...");
    if (Nvic.RegisterEINT(ADIE_EINT_PWRKEY, PWRKeyInterruptHandler,
                          EINT_SENS_EDGE, ADIE_EINT_POLLOW, 0, true))
        DebugPrint("Complete.\r\n");
    else
    {
        DebugPrint("Failed!\r\n");
        Result = false;
    }
#endif

    if (!Result) DebugPrint("PMU initialization Failed!\r\n");

    return Result;
}
