/*
* This file is part of the DZ09 project.
*
* Copyright (C) 2022 - 2019 AJScorp
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; version 2 of the License.
*/
#ifndef _PCTL_H_
#define _PCTL_H_

#include "patterns.hpp"

// CON0
#define PD_LCD                      (0x00)                                                          // LCD controller
#define PD_RESIZER                  (0x01)
#define PD_ROTDMA                   (0x02)
#define PD_CAM_BCLK                 (0x03)
#define PD_PAD2CAM                  (0x04)
#define PD_G2D                      (0x05)
#define PD_MM_COLOR                 (0x06)
#define PD_SLCD                     (0x07)                                                          // Serial LCD interface
#define PD_MD2G_26M                 (0x08)
#define PD_BT_26M                   (0x09)
#define PD_CAM_48M                  (0x0A)
#define PD_DMA2SFC                  (0x0B)
#define PD_2GDMA2SFC                (0x0C)
#define PD_BT_BUS                   (0x0D)
#define PD_BT_ARM7                  (0x0F)
// CON1
#define PD_SEJ                      (0x10)
#define PD_DMA                      (0x11)
#define PD_USB                      (0x12)
#define PD_MSDC                     (0x13)
#define PD_SIM                      (0x14)
#define PD_SIM2                     (0x15)
#define PD_I2C                      (0x16)
#define PD_SPI                      (0x17)
#define PD_OSTIMER                  (0x18)
#define PD_SLCD_EMI_IDLE            (0x19)
#define PD_KPAD                     (0x1B)
#define PD_SPISLV                   (0x1C)
#define PD_UART1                    (0x1D)
#define PD_UART2                    (0x1E)
#define PD_UART3                    (0x1F)
// CON2
#define PD_PWM1                     (0x20)
#define PD_BTIF                     (0x21)
#define PD_GPT                      (0x22)
#define PD_I2C_18V                  (0x23)
#define PD_PWM4                     (0x24)
#define PD_ROM                      (0x25)
#define PD_EFUSE                    (0x26)
#define PD_SW_LPM                   (0x27)
#define PD_SFC_DCM_PROT1            (0x28)
#define PD_SFC_DCM_PROT0            (0x29)
#define PD_MSDC2                    (0x2A)
#define PD_SFC                      (0x2B)
//#define PD_SPI_NAND                 (0x2C)
#define PD_FM_F26M                  (0x2D)
#define PD_FM_BCLK                  (0x2E)
#define PD_CNFG_MAX                 (0x2E)

#define CNFG_PDN_CON(x)             (*(volatile uint16_t *)(CONFIG_BASE + 0x0300 + 0x04 * (x)))
#define CNFG_PDN_CON0               (*(volatile uint16_t *)(CONFIG_BASE + 0x0300))
#define CNFG_PDN_CON1               (*(volatile uint16_t *)(CONFIG_BASE + 0x0304))
#define CNFG_PDN_CON2               (*(volatile uint16_t *)(CONFIG_BASE + 0x0308))
#define CNFG_PDN0_MASK              0xFFFF
#define CNFG_PDN1_MASK              0xFFFF
#define CNFG_PDN2_MASK              0xF7FF                                                          // Disable all peripherals, except serial flash controller

#define CNFG_PDN_CON_SET(x)         (*(volatile uint16_t *)(CONFIG_BASE + 0x0310 + 0x04 * (x)))
#define CNFG_PDN_CON0_SET           (*(volatile uint16_t *)(CONFIG_BASE + 0x0310))
#define CNFG_PDN_CON1_SET           (*(volatile uint16_t *)(CONFIG_BASE + 0x0314))
#define CNFG_PDN_CON2_SET           (*(volatile uint16_t *)(CONFIG_BASE + 0x0318))

#define CNFG_PDN_CON_CLR(x)         (*(volatile uint16_t *)(CONFIG_BASE + 0x0320 + 0x04 * (x)))
#define CNFG_PDN_CON0_CLR           (*(volatile uint16_t *)(CONFIG_BASE + 0x0320))
#define CNFG_PDN_CON1_CLR           (*(volatile uint16_t *)(CONFIG_BASE + 0x0324))
#define CNFG_PDN_CON2_CLR           (*(volatile uint16_t *)(CONFIG_BASE + 0x0328))

// Analog power control
#define PD_PWM3                     (0x30)
#define PD_PWM2                     (0x31)
#define PD_AUXADC_BCLK              (0x32)
#define PD_TP_BCLK                  (0x33)
#define PD_PMU_F26M                 (0x34)
#define PD_ACFG_MAX                 (0x34)

#define ACFG_CLK_CON                (*(volatile uint16_t *)(ANA_CFGSYS_BASE + 0x0008))
#define ACFG_CLK_CON_SET            (*(volatile uint16_t *)(ANA_CFGSYS_BASE + 0x000C))
#define ACFG_CLK_CON_CLR            (*(volatile uint16_t *)(ANA_CFGSYS_BASE + 0x0010))
#define ACFG_CLK_MASK               0xFFFF

// Modem peripherals power control
#define MD2GSYS_CG_CON0             (*(volatile uint16_t *)(MD2GCONFG_BASE + 0x0000))
#define PDN_IRDMA                   (1 << 6)
#define PDN_RX_BUF                  (1 << 8)
#define PDN_TX_BUF                  (1 << 9)
#define MD2GSYS_CG_CON2             (*(volatile uint16_t *)(MD2GCONFG_BASE + 0x0008))
#define PDN_TDMA                    (1 << 0)
#define PDN_BSI                     (1 << 2)
#define PDN_BPI                     (1 << 3)
#define PDN_AFC                     (1 << 4)
#define PDN_VAFE                    (1 << 8)
#define PDN_DIVIDER                 (1 << 11)
#define PDN_FCS                     (1 << 12)
#define PDN_GCU                     (1 << 13)
#define PDN_AAFE                    PDN_VAFE
#define MD2GSYS_CG_CON4             (*(volatile uint16_t *)(MD2GCONFG_BASE + 0x0030))
#define MD2GSYS_CG_SET0             (*(volatile uint16_t *)(MD2GCONFG_BASE + 0x0010))
#define MD2GSYS_CG_SET2             (*(volatile uint16_t *)(MD2GCONFG_BASE + 0x0018))
#define MD2GSYS_CG_SET4             (*(volatile uint16_t *)(MD2GCONFG_BASE + 0x0034))
#define MD2GSYS_CG_CLR0             (*(volatile uint16_t *)(MD2GCONFG_BASE + 0x0020))
#define MD2GSYS_CG_CLR2             (*(volatile uint16_t *)(MD2GCONFG_BASE + 0x0028))
#define MD2GSYS_CG_CLR4             (*(volatile uint16_t *)(MD2GCONFG_BASE + 0x0038))

#define MODEMSYS_CG_CON2            (*(volatile uint32_t *)(MDCONFIG_BASE + 0x0008))
#define MODEMSYS_CG_CON4            (*(volatile uint32_t *)(MDCONFIG_BASE + 0x0088))
#define MODEMSYS_CG_SET2            (*(volatile uint32_t *)(MDCONFIG_BASE + 0x0028))
#define MODEMSYS_CG_SET4            (*(volatile uint32_t *)(MDCONFIG_BASE + 0x00A8))
#define MODEMSYS_CG_CLR2            (*(volatile uint32_t *)(MDCONFIG_BASE + 0x0018))
#define MODEMSYS_CG_CLR4            (*(volatile uint32_t *)(MDCONFIG_BASE + 0x0098))

// Other power control
#define DSPCLK_CON                  (*(volatile uint16_t *)(MD2GCONFG_BASE + 0x0040))
#define HWCG_BYPASS                 (*(volatile uint16_t *)(MD2GCONFG_BASE + 0x0058))
#define HWCG_BPBIT                  (1 << 5)
#define MD2GSYS_CG_CON              (*(volatile uint16_t *)(MD2GCONFG_BASE + 0x0214))
#define MPERI_PWR_AWARE             (*(volatile uint32_t *)(MDCONFIG_BASE + 0x0400))

class PCTL : public Singleton<PCTL>
{
    friend class Singleton<PCTL>;
public:
    void    Initialize();
    boolean GetPeripheralPowerStatus(uint32_t Periph);

    /* Inlined for the same code-gen as the original macros — these are
     * called on hot paths from many drivers. */
    void PowerDown(uint32_t Periph)
    {
        if      (Periph <= PD_CNFG_MAX) CNFG_PDN_CON_SET(Periph >> 4) = (1UL << (Periph & 0x0F));
        else if (Periph <= PD_ACFG_MAX) ACFG_CLK_CON_SET = (1UL << (Periph & 0x0F));
    }

    void PowerUp(uint32_t Periph)
    {
        if      (Periph <= PD_CNFG_MAX) CNFG_PDN_CON_CLR(Periph >> 4) = (1UL << (Periph & 0x0F));
        else if (Periph <= PD_ACFG_MAX) ACFG_CLK_CON_CLR = (1UL << (Periph & 0x0F));
    }

private:
    PCTL() = default;
};

extern PCTL& Pctl;

#endif /* _PCTL_H_ */
