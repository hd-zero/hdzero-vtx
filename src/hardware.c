#include "hardware.h"
#include "camera.h"
#include "common.h"
#include "dm6300.h"
#include "global.h"
#include "i2c.h"
#include "i2c_device.h"
#include "isr.h"
#include "lifetime.h"
#include "monitor.h"
#include "msp_displayport.h"
#include "print.h"
#include "rf.h"
#include "sfr_ext.h"
#include "smartaudio_protocol.h"
#include "spi.h"
#include "tramp_protocol.h"
#include "uart.h"

uint8_t table_power[FREQ_NUM_EXTERNAL][4] = {
#if defined HDZERO_FREESTYLE_V1
    // race band
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x60, 0x60},
    {0x72, 0x6d, 0x60, 0x60},
    {0x74, 0x70, 0x62, 0x5c},
    {0x78, 0x74, 0x64, 0x5b},
    {0x7a, 0x77, 0x64, 0x5b},
    {0x7a, 0x77, 0x64, 0x5b},
    // e band
    {0x70, 0x68, 0x5c, 0x60}, // E1
    // fatshark band
    {0x70, 0x68, 0x60, 0x60}, // F1
    {0x72, 0x6d, 0x60, 0x60}, // F2
    {0x74, 0x70, 0x62, 0x5c}, // F4
    // low band
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
#elif defined HDZERO_FREESTYLE_V2
    // race band
    {0x30, 0x50, 0x50, 0x58},
    {0x30, 0x50, 0x50, 0x58},
    {0x30, 0x50, 0x50, 0x58},
    {0x30, 0x50, 0x50, 0x58},
    {0x30, 0x50, 0x50, 0x58},
    {0x30, 0x50, 0x50, 0x58},
    {0x30, 0x50, 0x50, 0x58},
    {0x30, 0x50, 0x50, 0x58},
    // e band
    {0x70, 0x68, 0x5c, 0x60}, // E1
    // fatshark band
    {0x70, 0x68, 0x60, 0x60}, // F1
    {0x72, 0x6d, 0x60, 0x60}, // F2
    {0x74, 0x70, 0x62, 0x5c}, // F4
    // low band
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
    {0x70, 0x68, 0x5c, 0x60},
#else
    // race band
    {0x50, 0x60, 0x5c, 0x60},
    {0x50, 0x60, 0x5c, 0x60},
    {0x50, 0x60, 0x5c, 0x60},
    {0x50, 0x60, 0x5c, 0x60},
    {0x50, 0x60, 0x5c, 0x60},
    {0x50, 0x60, 0x5c, 0x60},
    {0x50, 0x60, 0x5c, 0x60},
    {0x50, 0x60, 0x5c, 0x60},
    // e band
    {0x79, 0x83, 0x5c, 0x60}, // E1
    // fatshark band
    {0x75, 0x80, 0x5c, 0x60}, // F1
    {0x73, 0x7E, 0x5c, 0x60}, // F2
    {0x72, 0x7C, 0x5c, 0x60}, // F4
    // low band
    {0x79, 0x83, 0x5c, 0x60},
    {0x79, 0x83, 0x5c, 0x60},
    {0x79, 0x83, 0x5c, 0x60},
    {0x79, 0x83, 0x5c, 0x60},
    {0x79, 0x83, 0x5c, 0x60},
    {0x79, 0x83, 0x5c, 0x60},
    {0x79, 0x83, 0x5c, 0x60},
    {0x79, 0x83, 0x5c, 0x60},
#endif
};

uint8_t KEYBOARD_ON = 0; // avoid conflict between keyboard and cam_control
uint8_t EE_VALID = 0;
uint8_t lowband_lock = 1;

#if defined HDZERO_FREESTYLE_V1 || HDZERO_FREESTYLE_V2
uint8_t powerLock = 1;
#endif

/**********************************
//
//  POWER MODE
//
//    HDZERO_FREESTYLE_V1 || HDZERO_FREESTYLE_V2
//    0------------25mW   (14dBm)
//    1------------200mW  (23dBm)
//    2------------500mW  (27dBm)
//    3------------1000mW (30dBm)

//    HDZERO_RACE, HDZERO_WHOOP
//    0------------25mW (14dBm)
//    1------------200mW(23dBm)
**********************************/
uint8_t RF_POWER = 0;
uint8_t RF_FREQ = 0;
uint8_t LP_MODE = 0;
uint8_t PIT_MODE = 0;
uint8_t OFFSET_25MW = 0; // 0~10 -> 0~10    11~20 -> -1~-10
uint8_t TEAM_RACE = 0;
uint8_t BAUDRATE = 0;
uint8_t SHORTCUT = 0;

uint8_t RF_BW = BW_27M;
uint8_t RF_BW_last = BW_27M;

uint8_t cfg_step = 0; // 0:idle, 1:freq, 2:power, 3:LP_MODE

uint8_t cfg_to_cnt = 0;
uint8_t pwr_lmt_done = 0;
uint8_t pwr_lmt_sec = 0;
int16_t temperature = 0;
uint8_t pwr_offset = 0;
uint8_t heat_protect = 0;

uint8_t last_SA_lock = 0;
/*
cur_pwr:
    0: 25mW
    1:200mW
    .....
    POWER_MAX+1: 0.1mw
    POWER_MAX+2: 0mw
*/
uint8_t cur_pwr = 0;

uint8_t led_status = 0;

// Blue LED diagnostic encoding, in 1/16s blocks over 4s (64 flags)
// Short pulse 1/4s (4 flags)
// Long pulse  1s   (16 flags)
// OFF         3/8s (6 flags)

// Note that the OFF pulse is intentionally longer than the short ON pulse because
// the LED continues to glow for a short period when turned off.
// The longer off pulse makes it easier to visually separate the ON pulses.

// Short     Short
// XXXX------XXXX---------------------------------------------------
const uint8_t diag_led_flags_cameralost[8] = {0x0F, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
// Short     Short     Short
// XXXX------XXXX------XXXX-----------------------------------------
const uint8_t diag_led_flags_heatprotect[8] = {0x0F, 0x3C, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00};
// Short     Short     Short     Short
// XXXX------XXXX------XXXX------XXXX-------------------------------
const uint8_t diag_led_flags_dm6300lost[8] = {0x0F, 0x3C, 0xF0, 0xC0, 0x03, 0x00, 0x00, 0x00};
// Long                  Short
// XXXXXXXXXXXXXXXX------XXXX-------------------------------------
const uint8_t diag_led_flags_0mW[8] = {0xFF, 0xFF, 0xC0, 0x03, 0x00, 0x00, 0x00, 0x00};
// Long                  Short     Short
// XXXXXXXXXXXXXXXX------XXXX------XXXX---------------------------
const uint8_t diag_led_flags_pit[8] = {0xFF, 0xFF, 0xC0, 0x03, 0x3C, 0x00, 0x00, 0x00};

const uint8_t diag_led_flags_normal[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

uint8_t temp_err = 0;
#ifdef USE_TEMPERATURE_SENSOR
uint8_t p;
#endif

uint8_t i = 0;

CODE_SEG const uint8_t BPLED[] = {
    0xC0, // 0
    0xF9, // 1
    0xA4, // 2
    0xB0, // 3
    0x99, // 4
    0x92, // 5
    0x82, // 6
    0xF8, // 7
    0x80, // 8
    0x90, // 9
    0x88, // A
    0x83, // b
    0xC6, // C
    0x8E, // F
    0x0E, // F.
    0x47, // L.
    0x06, // E.
};

uint8_t dispE_cnt = 0xff;
uint8_t dispF_cnt = 0xff;
uint8_t dispL_cnt = 0xff;

uint8_t cameraLost = 0;

uint8_t timer_cnt = 0;
uint8_t led_timer_cnt = 0;

#if (0)
uint8_t check_uart_loopback();
#endif
void reset_config();

typedef struct {
    uint8_t addr;
    uint8_t val;
} video_config_t;

static const video_config_t cfg_720p50[14] = {
    {0x21, 0x25},
    {0x40, 0x00},
    {0x41, 0x25},
    {0x42, 0xD0},
    {0x43, 0xBC},
    {0x44, 0x47},
    {0x45, 0xEE},
    {0x49, 0x04},
    {0x4c, 0x19},
    {0x4f, 0x00},
    {0x52, 0x04},
    {0x53, 0x00},
    {0x54, 0x3C},
    {0x06, 0x01},
};

static const video_config_t cfg_720p60[14] = {
    {0x21, 0x1F},
    {0x40, 0x00},
    {0x41, 0x25},
    {0x42, 0xD0},
    {0x43, 0x72},
    {0x44, 0x46},
    {0x45, 0xEE},
    {0x49, 0x04},
    {0x4c, 0x19},
    {0x4f, 0x00},
    {0x52, 0x04},
    {0x53, 0x00},
    {0x54, 0x3C},
    {0x06, 0x01},
};

static const video_config_t cfg_720p60_8bit[14] = {
    {0x21, 0x1F},
    {0x40, 0x00},
    {0x41, 0x2A},
    {0x42, 0xD0},
    {0x43, 0xE4},
    {0x44, 0x4C},
    {0x45, 0xEE},
    {0x49, 0x04},
    {0x4c, 0x19},
    {0x4f, 0x86},
    {0x52, 0x04},
    {0x53, 0x00},
    {0x54, 0x3C},
    {0x8e, 0x04},
};

static const video_config_t cfg_960x720p60[14] = {
    {0x21, 0x1C},
    {0x40, 0xC0},
    {0x41, 0x23},
    {0x42, 0xD0},
    {0x43, 0x49},
    {0x44, 0x45},
    {0x45, 0xE3},
    {0x49, 0x04},
    {0x4c, 0x08},
    {0x4f, 0x00},
    {0x52, 0x04},
    {0x53, 0x02},
    {0x54, 0x3C},
    {0x06, 0x01},
};

static const video_config_t cfg_540p90[14] = {
    {0x21, 0x21},
    {0x40, 0xD0},
    {0x41, 0x22},
    {0x42, 0x18},
    {0x43, 0x1F},
    {0x44, 0x44},
    {0x45, 0x29},
    {0x49, 0x04},
    {0x4c, 0x08},
    {0x4f, 0x00},
    {0x52, 0x04},
    {0x53, 0x02},
    {0x54, 0x3C},
    {0x06, 0x01},
};

static const video_config_t cfg_540p90_crop[14] = {
    {0x21, 0x1f},
    {0x40, 0xD0},
    {0x41, 0x22},
    {0x42, 0x18},
    {0x43, 0x1F},
    {0x44, 0x44},
    {0x45, 0x29},
    {0x49, 0x04},
    {0x4c, 0x08},
    {0x4f, 0x00},
    {0x52, 0x04},
    {0x53, 0x02},
    {0x54, 0x3C},
    {0x06, 0x01},
};
static const video_config_t cfg_540p60[14] = {
    {0x21, 0x1F},
    {0x40, 0xD0},
    {0x41, 0x22},
    {0x42, 0x18},
    {0x43, 0x50},
    {0x44, 0x46},
    {0x45, 0x6B},
    {0x49, 0x04},
    {0x4c, 0x08},
    {0x4f, 0x00},
    {0x52, 0x04},
    {0x53, 0x02},
    {0x54, 0x3C},
    {0x06, 0x01},
};
static const video_config_t cfg_1080p30[14] = {
    {0x21, 0x1B},
    {0x40, 0x80},
    {0x41, 0x47},
    {0x42, 0x38},
    {0x43, 0x98},
    {0x44, 0x88},
    {0x45, 0x65},
    {0x49, 0x04},
    {0x4c, 0x29},
    {0x4f, 0x00},
    {0x52, 0x04},
    {0x53, 0x00},
    {0x54, 0x5A},
    {0x06, 0x01},
};

static const video_config_t cfg_540p90_v3[14] = {
    {0x21, 0x22},
    {0x40, 0xD0},
    {0x41, 0x22},
    {0x42, 0x18},
    {0x43, 0x62},
    {0x44, 0x45},
    {0x45, 0x57},
    {0x49, 0x04},
    {0x4c, 0x08},
    {0x4f, 0x00},
    {0x52, 0x04},
    {0x53, 0x02},
    {0x54, 0x3C},
    {0x06, 0x01},

};
static const video_config_t cfg_540p60_v3[14] = {
    {0x21, 0x20},
    {0x40, 0xD0},
    {0x41, 0x22},
    {0x42, 0x00},
    {0x43, 0x20},
    {0x44, 0x48},
    {0x45, 0x53},
    {0x49, 0x04},
    {0x4c, 0x08},
    {0x4f, 0x00},
    {0x52, 0x04},
    {0x53, 0x02},
    {0x54, 0x3C},
    {0x06, 0x01},

};
static const video_config_t cfg_540p120_v3[14] = {
    {0x21, 0x21},
    {0x40, 0xD0},
    {0x41, 0x22},
    {0x42, 0x18},
    {0x43, 0x1F},
    {0x44, 0x44},
    {0x45, 0x29},
    {0x49, 0x04},
    {0x4c, 0x08},
    {0x4f, 0x00},
    {0x52, 0x04},
    {0x53, 0x02},
    {0x54, 0x3C},
    {0x06, 0x01},

};
static const video_config_t cfg_960x720p60_v3[14] = {
    {0x21, 0x1D},
    {0x40, 0xC0},
    {0x41, 0x23},
    {0x42, 0xD0},
    {0x43, 0x1A},
    {0x44, 0x66},
    {0x45, 0x19},
    {0x49, 0x04},
    {0x4c, 0x08},
    {0x4f, 0x00},
    {0x52, 0x04},
    {0x53, 0x02},
    {0x54, 0x3C},
    {0x06, 0x01},

};

void set_vin(video_format_e fmt) {
    uint8_t i;
    const video_config_t *cfg_ptr = cfg_720p50;
    switch (fmt) {
    case VDO_FMT_720P50:
        cfg_ptr = cfg_720p50;
        break;
    case VDO_FMT_720P60:
        cfg_ptr = cfg_720p60;
        break;
    case VDO_FMT_720P60_8bit:
        cfg_ptr = cfg_720p60_8bit;
    // case VDO_FMT_720P60_NEW:
    //    break;
    // case VDO_FMT_720P30:
    //    break;
    case VDO_FMT_540P90:
        cfg_ptr = cfg_540p90;
        break;
    case VDO_FMT_540P90_CROP:
        cfg_ptr = cfg_540p90_crop;
        break;
    case VDO_FMT_540P60:
        cfg_ptr = cfg_540p60;
        break;
    case VDO_FMT_960x720P60:
        cfg_ptr = cfg_960x720p60;
        break;
    case VDO_FMT_1080P30:
        cfg_ptr = cfg_1080p30;
        break;
    case VDO_FMT_540P90_V3:
        cfg_ptr = cfg_540p90_v3;
        break;
    case VDO_FMT_540P60_V3:
        cfg_ptr = cfg_540p60_v3;
        break;
    case VDO_FMT_540P120_V3:
        cfg_ptr = cfg_540p120_v3;
        break;
    case VDO_FMT_960X720P60_V3:
        cfg_ptr = cfg_960x720p60_v3;
        break;
    }

    for (i = 0; i < 14; i++) {
        WriteReg(cfg_ptr[i].addr, cfg_ptr[i].val);
    }
    WriteReg(0x06, 0x01);
}

void Setting_Save() {
    uint8_t err = 0;

    if (EE_VALID) {
        err |= eep_wr(EEP_ADDR_RF_FREQ, RF_FREQ);
        err |= eep_wr(EEP_ADDR_RF_POWER, RF_POWER);
        err |= eep_wr(EEP_ADDR_LPMODE, LP_MODE);
        err |= eep_wr(EEP_ADDR_PITMODE, PIT_MODE);
        err |= eep_wr(EEP_ADDR_25MW, OFFSET_25MW);
        err |= eep_wr(EEP_ADDR_TEAM_RACE, TEAM_RACE);
        err |= eep_wr(EEP_ADDR_SHORTCUT, SHORTCUT);
    }
}

void CFG_Back() {
    RF_FREQ = (RF_FREQ >= FREQ_NUM) ? 0 : RF_FREQ;
    RF_POWER = (RF_POWER > POWER_MAX) ? 0 : RF_POWER;
    LP_MODE = (LP_MODE > 2) ? 0 : LP_MODE;
    PIT_MODE = (PIT_MODE > PIT_0MW) ? PIT_OFF : PIT_MODE;
    OFFSET_25MW = (OFFSET_25MW > 20) ? 0 : OFFSET_25MW;
    TEAM_RACE = (TEAM_RACE > 2) ? 0 : TEAM_RACE;
    SHORTCUT = (SHORTCUT > 1) ? 0 : SHORTCUT;
}

void GetVtxParameter() {
    uint8_t i, j;
    XDATA_SEG uint8_t tab[FREQ_NUM_EXTERNAL][POWER_MAX + 1];
    uint8_t flash_vld = 1;
    uint8_t ee_vld = 1;
    uint8_t tab_min[4] = {255, 255, 255, 255};

    EE_VALID = !eep_wr(EEP_ADDR_EEP_VLD, 0xFF);

    if (EE_VALID) { // eeprom valid

#ifdef FIX_EEP
        for (i = 0; i < FREQ_NUM_INTERNAL; i++) {
            for (j = 0; j <= POWER_MAX; j++) {
                eep_wr(EEP_ADDR_TAB1 + i * (POWER_MAX + 1) + j, table_power[i][j]);
                eep_wr(EEP_ADDR_TAB2 + i * (POWER_MAX + 1) + j, table_power[i][j]);
                eep_wr(EEP_ADDR_TAB3 + i * (POWER_MAX + 1) + j, table_power[i][j]);
            }
        }
#endif
        // race band
        for (i = 0; i < FREQ_NUM_INTERNAL; i++) {
            for (j = 0; j <= POWER_MAX; j++) {
                tab[i][j] = eep_rd(i * (POWER_MAX + 1) + j);
                if (tab[i][j] < tab_min[j])
                    tab_min[j] = tab[i][j];
                if (tab[i][j] == 0xFF)
                    ee_vld = 0;
            }
        }

        // E/F band
        for (j = 0; j <= POWER_MAX; j++) {
            tab[8][j] = tab[0][j];  // E1 <- R1
            tab[9][j] = tab[2][j];  // F1 <- R3
            tab[10][j] = tab[3][j]; // F2 <- R4
            tab[11][j] = tab[4][j]; // F4 <- R5
        }

        // low band
        for (i = 10; i < FREQ_NUM_EXTERNAL; i++) {
            for (j = 0; j <= POWER_MAX; j++) {
                tab[i][j] = tab_min[j] - ((rf_chip == RF_CHIP_DM6300) ? 4 : 2);
            }
        }

        if (ee_vld) {
            for (i = 0; i < FREQ_NUM_EXTERNAL; i++) {
                for (j = 0; j <= POWER_MAX; j++) {
                    table_power[i][j] = tab[i][j];
#ifndef _RF_CALIB
#if defined HDZERO_FREESTYLE_V1 || HDZERO_FREESTYLE_V2
#else
                    if (j == 0) // 25mw +3dbm
                        table_power[i][j] += (rf_chip == RF_CHIP_DM6300) ? 0xC : 0x01;
#endif
#endif
                }
            }
        } else {

#ifdef _RF_CALIB
            for (i = 0; i < FREQ_NUM_INTERNAL; i++) {
                for (j = 0; j <= POWER_MAX; j++) {
                    eep_wr(i * (POWER_MAX + 1) + j, table_power[i][j]);
                }
            }
#endif
        }

        // VTX Setting
        lowband_lock = 0; // eep_rd(EEP_ADDR_LOWBAND_LOCK);
        RF_FREQ = eep_rd(EEP_ADDR_RF_FREQ);
        RF_POWER = eep_rd(EEP_ADDR_RF_POWER);
        LP_MODE = eep_rd(EEP_ADDR_LPMODE);
        PIT_MODE = eep_rd(EEP_ADDR_PITMODE);
        OFFSET_25MW = eep_rd(EEP_ADDR_25MW);
        TEAM_RACE = eep_rd(EEP_ADDR_TEAM_RACE);
        SHORTCUT = eep_rd(EEP_ADDR_SHORTCUT);
        CFG_Back();

// last_SA_lock
#if defined USE_SMARTAUDIO_SW || defined USE_SMARTAUDIO_HW
        last_SA_lock = eep_rd(EEP_ADDR_SA_LOCK);
        if (last_SA_lock == 0xff) {
            last_SA_lock = 0;
            eep_wr(EEP_ADDR_SA_LOCK, last_SA_lock);
        }
#endif

#if defined HDZERO_FREESTYLE_V1 || HDZERO_FREESTYLE_V2
        // powerLock
        powerLock = 0x01 & eep_rd(EEP_ADDR_POWER_LOCK);
#endif
    } else {
        CFG_Back();
    }
}

void Init_6300RF(uint8_t freq, uint8_t pwr) {
    WriteReg(0x8F, 0x00);
    WriteReg(0x8F, 0x01);
    rf_init(freq, RF_BW);
    rf_set_channel(freq);
#ifndef VIDEO_PAT
#if defined HDZERO_FREESTYLE_V1 || HDZERO_FREESTYLE_V2
    if ((pwr == 3) && (!g_IS_ARMED))
        pwr_lmt_done = 0;
    else
#endif
#endif
    {
        rf_set_power(pwr, pwr_offset);
        cur_pwr = pwr;
    }
    WriteReg(0x8F, 0x11);
    rf_delay_init_done = 1;
}

void Init_HW() {
    SPI_Init();
    LED_Init();
    rf_chip_check();
#ifdef VIDEO_PAT
#ifdef USE_TP9950
    video_format = VDO_FMT_720P60_8bit;
    set_vin();
#else
    video_format = VDO_FMT_720P60;
    set_vin(video_format);
#endif
    WriteReg(0x50, 0x01);
    RF_FREQ = 0;
    GetVtxParameter();
#ifdef _RF_CALIB
    RF_POWER = 0; // max power
    RF_FREQ = 0;  // ch1
#else
    RF_POWER = 0;
#endif
    Init_6300RF(RF_FREQ, RF_POWER);
    rf_auxadc_calib();
#else
#ifdef USE_TC3587_LED
    LED_TC3587_Init();
#endif

#ifdef RESET_CONFIG
    reset_config();
#endif

    GetVtxParameter();
    Get_EEP_LifeTime();

    camera_switch_init();
    camera_init();

#ifdef _RF_CALIB
    if (camera_type == CAMERA_TYPE_UNKNOWN) {
        video_format = VDO_FMT_720P60;
        set_vin(video_format);
        WriteReg(0x50, 0x01);
    }

    RF_POWER = 0; // max power
    RF_FREQ = 0;  // ch1
    Init_6300RF(RF_FREQ, RF_POWER);
    rf_auxadc_calib();
#endif
//--------- dm6300 --------------------
// move to RF_Delay_Init()
#endif

    //---------- DC IQ --------------------
    // WriteReg(0x25, 0xf6);
    // WriteReg(0x26, 0x00);
}
#ifdef USE_TEMPERATURE_SENSOR
void TempDetect() {
    static uint8_t init = 1;
    int16_t temp_new;

    if (timer_2hz) {
        if (init) {
            init = 0;
            temperature = I2C_Read8(ADDR_TEMPADC, 0); // NCT75 MSB 8bit
            // temperature >>= 5; //LM75AD

            if (temperature >= 0x7D) // MAX +125
                temperature = 0x7D;
            temperature <<= 2; // filter * 4
        } else {
            temp_new = I2C_Read8(ADDR_TEMPADC, 0);
            if (temp_new >= 0x7D) // MAX +125
                temp_new = 0x7D;
            // temp_new >>= 5; //LM75AD

#ifdef HDZERO_ECO
            if (temp_new > 10)
                temp_new -= 10;
#elif defined HDZERO_AIO5 || defined HDZERO_AIO15
            if (temp_new > 15)
                temp_new -= 15;
#endif
            temperature = temperature - (temperature >> 2) + temp_new;
        }
    }
}
#else
void TempDetect() {
    static uint8_t init = 1;
    int16_t temp_new;

    if (!rf_init_done)
        return;

    if (timer_2hz) {
        if (init) {
            init = 0;
            temperature = rf_get_temp();
            temperature <<= 2;
        } else {
            temp_new = rf_get_temp();
            temperature = temperature - (temperature >> 2) + temp_new;
        }
    }
}
#endif

#ifdef USE_TEMPERATURE_SENSOR
uint8_t temperature_level(void) {
    static const uint8_t ret_lut[81] = {
        // 0  - 24
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        // 25 - 29
        1, 1, 1, 1, 1,
        // 30 - 34
        2, 2, 2, 2, 2,
        // 35 - 37
        3, 3, 3,
        // 38 - 39
        4, 4,
        // 40 - 42
        5, 5, 5,
        // 43 - 44
        6, 6,
        // 45 - 47
        7, 7, 7,
        // 48 - 49
        8, 8,
        // 50 - 52
        9, 9, 9,
        // 53 - 54
        10, 10,
        // 55 - 57
        11, 11, 11,
        // 58 - 59
        12, 12,
        // 60 - 62
        13, 13, 13,
        // 63 - 64
        14, 14,
        // 65 - 67
        15, 15, 15,
        // 68 - 69
        16, 16,
        // 70 - 72
        17, 17, 17,
        // 73 - 74
        18, 18,
        // 75 - 77
        19, 19, 19,
        // 78 - 80
        20, 20, 20};

    int16_t ret;
    ret = temperature >> 2;

    ret = (ret > 80) ? 20 : ret_lut[ret];

    return (uint8_t)ret;
}
void PowerAutoSwitch() {
    static uint8_t last_ofs = 0;

    if (pwr_sflg)
        pwr_sflg = 0;
    else
        return;

    last_ofs = pwr_offset;
    pwr_offset = temperature_level();

    if (rf_chip == RF_CHIP_DM6300B) {
        pwr_offset >>= 2;
    }

#ifdef HDZERO_WHOOP_LITE
    pwr_offset >>= 1;
#elif defined HDZERO_FREESTYLE_V2
    if (pwr_offset > 16)
        pwr_offset = 16;
#endif

    if ((!g_IS_ARMED) || (last_ofs == pwr_offset))
        ;
    else {
        rf_set_power(RF_POWER, pwr_offset);
        cur_pwr = RF_POWER;
    }
}
#else
void PowerAutoSwitch() {
    int16_t temp;
    static uint8_t last_ofs = 0;

    if (pwr_sflg)
        pwr_sflg = 0;
    else
        return;

    temp = temperature >> 2;

    if (RF_POWER == 0) {
        if (temp < 0x479)
            pwr_offset = 0;
        else if (temp < 0x488)
            pwr_offset = 1;
        else if (temp < 0x4A2)
            pwr_offset = 2;
        else if (temp < 0x4B5)
            pwr_offset = 3;
        else if (temp < 0x4C7)
            pwr_offset = 4;
        else if (temp < 0x4DD)
            pwr_offset = 5;
        else if (temp < 0x4F0)
            pwr_offset = 6;
        else if (temp < 0x500)
            pwr_offset = 7;
        else if (temp < 0x512)
            pwr_offset = 8;
        else if (temp < 0x524)
            pwr_offset = 9;
        else if (temp < 0x534)
            pwr_offset = 10;
        else if (temp < 0x544)
            pwr_offset = 11;
        else if (temp < 0x554)
            pwr_offset = 12;
        else if (temp < 0x564)
            pwr_offset = 13;
        else if (temp < 0x574)
            pwr_offset = 14;
        else if (temp < 0x582)
            pwr_offset = 15;
        else if (temp < 0x592)
            pwr_offset = 16;
        else if (temp < 0x59D)
            pwr_offset = 17;
        else if (temp < 0x5AC)
            pwr_offset = 18;
        else
            pwr_offset = 19;
    } else {
        if (temp < 0x479)
            pwr_offset = 0;
        else if (temp < 0x488)
            pwr_offset = 1;
        else if (temp < 0x4A2)
            pwr_offset = 2;
        else if (temp < 0x4B5)
            pwr_offset = 3;
        else if (temp < 0x4C7)
            pwr_offset = 4;
        else if (temp < 0x4DD)
            pwr_offset = 5;
        else if (temp < 0x4F0)
            pwr_offset = 6;
        else if (temp < 0x500)
            pwr_offset = 7;
        else if (temp < 0x512)
            pwr_offset = 8;
        else if (temp < 0x523)
            pwr_offset = 9;
        else if (temp < 0x533)
            pwr_offset = 10;
        else if (temp < 0x543)
            pwr_offset = 11;
        else if (temp < 0x552)
            pwr_offset = 12;
        else if (temp < 0x562)
            pwr_offset = 13;
        else if (temp < 0x572)
            pwr_offset = 14;
        else if (temp < 0x580)
            pwr_offset = 15;
        else if (temp < 0x590)
            pwr_offset = 16;
        else if (temp < 0x59B)
            pwr_offset = 17;
        else if (temp < 0x5AA)
            pwr_offset = 18;
        else
            pwr_offset = 19;
    }

    if (temp_err)
        pwr_offset = 10;

    if (OFFSET_25MW <= 10) {
        if (temp_err)
            pwr_offset = 10 - OFFSET_25MW;
        else if (pwr_offset + OFFSET_25MW > 20)
            pwr_offset = 20 - OFFSET_25MW;
    }

    if (last_ofs != pwr_offset) {
        rf_set_power(RF_POWER, pwr_offset);
        cur_pwr = RF_POWER;
    } else {
    }

    last_ofs = pwr_offset;
}
#endif
void HeatProtect() {
    static uint16_t cur_sec = 0;
    static uint8_t sec = 0;
    static uint8_t cnt = 0;
    int16_t temp;

#ifdef USE_TEMPERATURE_SENSOR
#ifdef HDZERO_FREESTYLE_V2
    int16_t temp_max = 95;
#else
    int16_t temp_max = 90;
#endif
#else
    int16_t temp_max = 0x5C0;
    int16_t temp_err_data = 0x700;
#endif

    if (!g_IS_ARMED) {
        if (heat_protect == 0) {
            if (cur_sec != seconds) {
                cur_sec = seconds;
                sec++;
                if (sec >= 4) {
                    sec = 0;
                    temp = temperature >> 2;
// temp = temperature >> 5;  //LM75AD
#ifdef USE_TEMPERATURE_SENSOR
                    ;
#else
                    if (temp > temp_err_data) {
                        temp_err = 1;
                        return;
                    }
#endif

#ifdef USE_TEMPERATURE_SENSOR
                    if (temp >= temp_max)
#else
                    if ((temp_err == 0) && temp >= temp_max)
#endif
                    {
                        cnt++;
                        if (cnt == 3) {
                            heat_protect = 1;
#if defined HDZERO_FREESTYLE_V1 || HDZERO_FREESTYLE_V2
                            WriteReg(0x8F, 0x00);
                            msp_set_vtx_config(POWER_MAX + 1, 0);
#else
                            rf_set_power(0, 0);
                            msp_set_vtx_config(0, 0);
#endif
                            cur_pwr = 0;
                            pwr_offset = 0;
                            pwr_lmt_done = pwr_lmt_sec = 0;
                            cnt = 0;
                        }
                    } else
                        cnt = 0;
                }
            }
        }
    } else {
        heat_protect = cnt = cur_sec = sec = 0;
    }
}

void PwrLMT() {
    static uint8_t p_init = 1;

    if (cur_pwr > POWER_MAX)
        return;

#ifndef _RF_CALIB
    if (SA_lock) { // Smart Audio
        HeatProtect();
        if (!heat_protect) {
            if (pwr_lmt_done == 0) {
                if (pwr_tflg) {
                    pwr_tflg = 0;
                    pwr_lmt_sec++;

#if defined HDZERO_FREESTYLE_V1 || HDZERO_FREESTYLE_V2
                    // test: power plus every sec
                    if (pwr_lmt_sec >= 3) {
                        if (RF_POWER == 3) {
                            if (p_init) {
                                p = table_power[RF_FREQ][3] - 0x1C;
                                p_init = 0;
                            }

                            DM6300_Set_Page18();

                            if (p >= table_power[RF_FREQ][3]) {
                                p = table_power[RF_FREQ][3];
                            } else {
                                p += 0x4;
                            }

                            SPI_Write3(0xD1C, (uint32_t)p);
                            SPI_Write3(0x330, 0x31F); // 1W
                        }
                    }
#endif
                    if (pwr_lmt_sec >= PWR_LMT_SEC) {
                        rf_set_power(RF_POWER, pwr_offset);
                        cur_pwr = RF_POWER;
                        pwr_lmt_done = 1;
                        pwr_lmt_sec = 0;
                        // test: power init reset
                        p_init = 1;
                        Prompt();
                    }
                }
            } else {
                PowerAutoSwitch();
            }
        }
    }
    /*
    else if(!fc_lock){     //No FC connected
        HeatProtect();
        if(!heat_protect && seconds > 5)
            PowerAutoSwitch();
    }
    */
    else if (g_IS_ARMED) { // Armed
        PowerAutoSwitch();
        HeatProtect();
    } else { // Disarmed
        if (PIT_MODE) {
            /*if(cur_pwr == 0mW)
                set 0mW;
            else
                set 0.1mW;*/
        } else if (LP_MODE) {
            // rf_set_power(0, 0);
            // cur_pwr = 0;
        } else {
            HeatProtect();
            if (!heat_protect) {
                if (pwr_lmt_done == 0) {
                    if (pwr_tflg) {
                        pwr_tflg = 0;
                        pwr_lmt_sec++;

#if defined HDZERO_FREESTYLE_V1 || HDZERO_FREESTYLE_V2
                        // test: power plus every sec
                        if (pwr_lmt_sec >= 3) {
                            if (RF_POWER == 3) {
                                if (p_init) {
                                    p = table_power[RF_FREQ][3] - 0x1C;
                                    p_init = 0;
                                }
                                DM6300_Set_Page18(); // set page

                                if (p >= table_power[RF_FREQ][3])
                                    p = table_power[RF_FREQ][3];
                                else {
                                    p += 0x4;
                                }
                                SPI_Write3(0xD1C, (uint32_t)(p + pwr_offset)); // digital offset
                                SPI_Write3(0x330, 0x31F);                      // analog offset 1W
                            }
                        }
#endif // HDZERO_FREESTYLE_V1 || HDZERO_FREESTYLE_V2

                        if (pwr_lmt_sec >= PWR_LMT_SEC) {
                            rf_set_power(RF_POWER, pwr_offset);
                            cur_pwr = RF_POWER;
                            pwr_lmt_done = 1;
                            pwr_lmt_sec = 0;
                            // test: power init reset
                            p_init = 1;

                            Prompt();
                        }
                    }
                } else {
                    PowerAutoSwitch();
                }
            }
        }
    }
#else
    PowerAutoSwitch();
#endif
}

void Flicker_LED(uint8_t n) {
    uint8_t i;
    for (i = 0; i < n; i++) {
        LED_BLUE_OFF;
        WAIT(50);
        LED_BLUE_ON;
        WAIT(50);
    }
    led_status = ON;
}

void video_detect(void) {
    static uint16_t last_sec = 0;
    static uint8_t sec = 0;
    uint16_t video_type_id = 0;
    uint8_t i;

    if (last_sec != seconds) {
        last_sec = seconds;
        sec++;

        if (camera_type == CAMERA_TYPE_HDZERO_NANO_90_V3) {
            uint8_t resolution = Nano_90_V3_Read_Resolution();

            if ((resolution == 0x24 && video_format != VDO_FMT_540P90_V3) ||
                (resolution == 0x25 && video_format != VDO_FMT_540P60_V3) ||
                (resolution == 0x26 && video_format != VDO_FMT_960X720P60_V3)) {
                camera_mode_detect(1);
                if (PIT_MODE != PIT_OFF) {
                    Init_6300RF(RF_FREQ, POWER_MAX + 1);
                    vtx_pit = PIT_P1MW;
                } else {
                    WriteReg(0x8F, 0x00);
                    WriteReg(0x8F, 0x01);
                    rf_init(RF_FREQ, RF_BW);
                    rf_set_channel(RF_FREQ);
                    rf_set_power(RF_POWER, pwr_offset);
                    cur_pwr = RF_POWER;
                    WriteReg(0x8F, 0x11);
                }
                rf_auxadc_calib();
            }
        }

        if (heat_protect)
            return;
#if (0)
        if (camera_type == CAMERA_TYPE_RESERVED) {
            cameraLost = 1;
            return;
        }
#endif
        if (camera_type == CAMERA_TYPE_RUNCAM_MICRO_V1 ||
            camera_type == CAMERA_TYPE_RUNCAM_MICRO_V2 ||
            camera_type == CAMERA_TYPE_RUNCAM_NANO_90 ||
            camera_type == CAMERA_TYPE_HDZERO_NANO_90_V3 ||
            camera_type == CAMERA_TYPE_RUNCAM_MICRO_V3 ||
            camera_type == CAMERA_TYPE_RESERVED) {
            i = 0;
            video_type_id = 0;
            while (video_type_id == 0) {
                video_type_id = I2C_Read16(ADDR_TC3587, 0x006A);
                i++;
                if (i == 10)
                    break;
                WAIT(1);
            }
            cameraLost = (video_type_id != 0x1E); // YUV422
            return;
        }

        cameraLost = (ReadReg(0x02) >> 4) & 1;
#ifdef USE_TP9950
        if (camera_type == CAMERA_TYPE_OUTDATED) {
            cameraLost |= (I2C_Read8(ADDR_TP9950, 0x01) != 0x7E);
            return;
        }
#endif
        if (camera_type == CAMERA_TYPE_HDZCS_CVBS) {
            return;
        }

        if (cameraLost) {
            sec++;
            if (sec == 3) { // video loss
                sec = 0;
                if (video_format == VDO_FMT_720P50) {
                    video_format = VDO_FMT_720P60;
                } else if (video_format == VDO_FMT_720P60) {
                    video_format = VDO_FMT_720P50;
                }
                set_vin(video_format);
            }
        } else {
            sec = 0;
        }
    }
}

void Imp_RF_Param() {
    rf_set_channel(RF_FREQ);
    if (LP_MODE && !g_IS_ARMED)
        return;
#ifndef VIDEO_PAT
#if defined HDZERO_FREESTYLE_V1 || HDZERO_FREESTYLE_V2
    if (RF_POWER == 3 && !g_IS_ARMED)
        pwr_lmt_done = 0;
    else
#endif
#endif
        rf_set_power(RF_POWER, pwr_offset);
    cur_pwr = RF_POWER;
}

void Button1_SP() {

    cfg_to_cnt = 0;

    // exit 0mW
    if (vtx_pit_save == PIT_0MW) {
        Init_6300RF(RF_FREQ, RF_POWER);
        rf_auxadc_calib();
        cur_pwr = RF_POWER;
        // reset pitmode
        vtx_pit_save = PIT_OFF;
        PIT_MODE = PIT_OFF;
    }

    switch (cfg_step) {
    case 0:
        cfg_step = 1;
        if (RF_FREQ == 8)
            dispE_cnt = 0;
        else if ((RF_FREQ == 9) || (RF_FREQ == 10) || (RF_FREQ == 11))
            dispF_cnt = 0;
        else if (RF_FREQ > 11)
            dispL_cnt = 0;
        CFG_Back();

        break;
    case 1:
        RF_FREQ++;
        if (RF_FREQ == FREQ_NUM)
            RF_FREQ = 0;

        if (RF_FREQ == 8)
            dispE_cnt = 0;
        else if ((RF_FREQ == 9) || (RF_FREQ == 10) || (RF_FREQ == 11))
            dispF_cnt = 0;
        else if (RF_FREQ > 11)
            dispL_cnt = 0;
        Imp_RF_Param();
        Setting_Save();
        msp_set_vtx_config(RF_POWER, 1);

        rf_set_power(LP_MODE ? 0 : RF_POWER, LP_MODE ? 0 : pwr_offset);
        if (LP_MODE) {
            cur_pwr = 0;
        } else {
            cur_pwr = RF_POWER;
        }
        break;
    case 2:
        if (RF_POWER >= POWER_MAX)
            RF_POWER = 0;
        else
            RF_POWER++;
#if defined HDZERO_FREESTYLE_V1 || HDZERO_FREESTYLE_V2
        if (powerLock)
            RF_POWER &= 0x01;
#endif
        Imp_RF_Param();
        Setting_Save();

        msp_set_vtx_config(RF_POWER, 1);
        if (LP_MODE) { // limit power to 25mW
            rf_set_power(0, 0);
            cur_pwr = 0;
        } else {
#ifndef VIDEO_PAT
#if defined HDZERO_FREESTYLE_V1 || HDZERO_FREESTYLE_V2
            if (RF_POWER == 3 && !g_IS_ARMED)
                pwr_lmt_done = 0;
            else
#endif
#endif
            {
                rf_set_power(RF_POWER, pwr_offset);
                cur_pwr = RF_POWER;
            }
        }
        break;
    case 3:
        LP_MODE++;
        if (LP_MODE > 2)
            LP_MODE = 0;

        rf_set_power(LP_MODE ? 0 : RF_POWER, 0);
        if (LP_MODE) {
            cur_pwr = 0;
        }

        msp_set_vtx_config(RF_POWER, 1);

        Setting_Save();
        break;
    }
}

void Button1_LP() {
    cfg_to_cnt = 0;
    switch (cfg_step) {
    case 0:
        cfg_step = 2;
        CFG_Back();
        set_segment(0xFF);
        break;
    case 1:
        cfg_step = 2;
        set_segment(0xFF);
        break;
    case 2:
    case 3:
        cfg_step = 0;
        set_segment(0x00);
        WAIT(100);
        set_segment(0xFF);
        break;
    }
}

void Button1_LLP() {
    cfg_to_cnt = 0;
    if (cfg_step == 0) {
        cfg_step = 3;
        CFG_Back();
        set_segment(0xFF);
    }
}

void Flicker_MAX(uint8_t ch, uint8_t cnt) {
    uint8_t i;
    for (i = 0; i < cnt; i++) {
        set_segment(0xFF);
        WAIT(90);
        set_segment(ch);
        WAIT(120);
    }
    set_segment(0xFF);
}

void BlinkPhase() {
    uint8_t bp = 0;

    if (cfg_step == 1 && dispE_cnt < DISP_TIME) {
        // display 'E' band
        bp = BPLED[16];
        set_segment(bp);
    } else if (cfg_step == 1 && dispF_cnt < DISP_TIME) {
        // display 'F' band
        bp = BPLED[14];
        set_segment(bp);
    } else if (cfg_step == 1 && dispL_cnt < DISP_TIME) {
        // display 'L' band
        bp = BPLED[15];
        set_segment(bp);
    } else {
        switch (cfg_step) {
#if 0 // Clear the compiler warning
        case 0:
            // set_segment(0xFF);
            break;
#endif

        case 1:
            if (RF_FREQ < 8)
                bp = BPLED[RF_FREQ + 1];
            else if (RF_FREQ == 8) // E1
                bp = BPLED[1];
            else if (RF_FREQ == 9) // F1
                bp = BPLED[1];
            else if (RF_FREQ == 10) // F2
                bp = BPLED[2];
            else if (RF_FREQ == 11) // F4
                bp = BPLED[4];
            else
                bp = BPLED[RF_FREQ - 11];
            set_segment(bp);
            break;

        case 2:
            bp = BPLED[RF_POWER + 1] & 0x7F;
            set_segment(bp);
            break;

        case 3:
            bp = BPLED[LP_MODE + 1];
            set_segment(bp);
            break;
        }
    }
}

void CFGTimeout() {
    if (cfg_step != 0) { // timeout
        if (cfg_tflg) {
            cfg_tflg = 0;
            cfg_to_cnt++;
            if (cfg_to_cnt >= CFG_TO_SEC) {
                CFG_Back();
                cfg_step = 0;

                set_segment(0xFF);
                Prompt();
            }
        }
    }
}

void OnButton1() {
    static uint8_t btn_down = 0;
    static uint8_t sec = 0;
    static uint8_t leave_respond = 0;
    static uint16_t cur_sec = 0;
    static uint8_t last_keyon = 0;

    if (SA_lock)
        return;

    if (cur_sec != seconds) {
        cur_sec = seconds;

        USE_MAX7315 = !I2C_Write8(ADDR_MAX7315, 0x09, 0);
        USE_PCA9554 = !I2C_Write8(ADDR_PCA9554, 0x09, 0);

        KEYBOARD_ON = USE_MAX7315 | USE_PCA9554;
        if (KEYBOARD_ON && (last_keyon == 0))
            set_segment(0xFF);
        last_keyon = KEYBOARD_ON;
    }

    if (KEYBOARD_ON == 0) {
        WriteReg(0xB0, 0x3E);

        btn_down = sec = leave_respond = 0;
        cfg_step = 0;
        cfg_to_cnt = 0;
    } else {
        WriteReg(0xB0, 0x3F);

        if (btn_down == 0) {
            if (BTN_1 == 0) {
                WAIT(16);
                if (BTN_1 == 0) {
                    btn_down = 1;
                    sec = 0;
                }
            }
        } else {
            if (BTN_1) {
                if (leave_respond == 2) // long long press
                    Button1_LLP();
                else if (leave_respond == 1) // long press
                    Button1_LP();
                else if (leave_respond == 0) // short press
                    Button1_SP();

                leave_respond = 0;
                btn_down = 0;
                sec = 0;
            } else if (btn1_tflg) {
                btn1_tflg = 0;
                sec++;
                if (sec == PRESS_L) {
                    // enter long
                    if (cfg_step <= 1) {
                        Flicker_MAX(0x0C, 3);
                        leave_respond = 1;
                    } else {
                        Button1_LP();
                        leave_respond = 3;
                    }
                } else if (sec == PRESS_LL) {
                    // enter long long
                    if (cfg_step == 0 && leave_respond != 3) {
                        Flicker_MAX(0x47, 3);
                        leave_respond = 2;
                    }
                }
            }
        }
    }

    BlinkPhase();
    CFGTimeout();
}

void LED_Init() {
    LED_BLUE_ON;
    led_status = ON;
}
void LED_Flip() {
    if (led_status == ON) {
        LED_BLUE_OFF;
        led_status = OFF;
    } else {
        LED_BLUE_ON;
        led_status = ON;
    }
}
void LED_Task() {
    const uint8_t *led_ptr = NULL;

    if (rf_chip_lost) {
        led_ptr = diag_led_flags_dm6300lost;
    } else if (cameraLost) {
        led_ptr = diag_led_flags_cameralost;

    } else if (heat_protect) {
        led_ptr = diag_led_flags_heatprotect;
    } else if (cur_pwr == POWER_MAX + 2) {
        led_ptr = diag_led_flags_0mW;
    } else if (PIT_MODE != PIT_OFF) {
        led_ptr = diag_led_flags_pit;
    } else {
        led_ptr = diag_led_flags_normal;
    }

    Set_Blue_LED((led_ptr[led_timer_cnt >> 3] >> (led_timer_cnt & 7)) & 1);
}

void Set_Blue_LED(uint8_t flag) {
    if (flag) {
        if (led_status == OFF) {
            LED_BLUE_ON;
            led_status = ON;
        }
    } else {
        if (led_status == ON) {
            LED_BLUE_OFF;
            led_status = OFF;
        }
    }
}

uint8_t RF_BW_to_be_changed(void) {
    uint8_t ret = 0;
    if (camera_type == CAMERA_TYPE_RUNCAM_NANO_90 && camera_setting_reg_menu[11] == 2)
        RF_BW = BW_17M;
    else
        RF_BW = BW_27M;

    if (RF_BW != RF_BW_last) {
        RF_BW_last = RF_BW;
        ret = 1;
    }
    return ret;
}

void uart_baudrate_detect(void) {
#ifdef USE_115200
    // tramp protocol need 115200 bps.
    return;
#else

    if (!msp_tx_en) {
        if (seconds - msp_lst_rcv_sec > 2) {
            msp_lst_rcv_sec = seconds;

            BAUDRATE++;
            if (BAUDRATE > 1)
                BAUDRATE = 0;

            uart_set_baudrate(BAUDRATE);

            eep_wr(EEP_ADDR_BAUDRATE, BAUDRATE);
        }
    }
#endif
}

void vtx_paralized(void) {
    // Sleep until repower
    WriteReg(0x8F, 0x00);
    while (1) {
        LED_Flip();
        WAIT(50);
    }
}

void timer_task() {
    static uint16_t cur_ms10x_1sd16 = 0, last_ms10x_1sd16 = 0;
    cur_ms10x_1sd16 = timer_ms10x;

    if (((cur_ms10x_1sd16 - last_ms10x_1sd16) >= TIMER0_1SD16) || (cur_ms10x_1sd16 < last_ms10x_1sd16)) {
        last_ms10x_1sd16 = cur_ms10x_1sd16;
        timer_cnt++;
        timer_cnt &= 15;
        if (timer_cnt == 15) { // every second, 1Hz
            btn1_tflg = 1;
            pwr_tflg = 1;
            cfg_tflg = 1;
            seconds++;
            pwr_sflg = 1;
        }

        timer_2hz = ((timer_cnt & 7) == 7);
        timer_4hz = ((timer_cnt & 3) == 3);
        timer_8hz = ((timer_cnt & 1) == 1);
        timer_16hz = 1;

        // 4s timeframe for led diagnostic encoding
        led_timer_cnt++;
        led_timer_cnt &= 63;

    } else {
        timer_2hz = 0;
        timer_4hz = 0;
        timer_8hz = 0;
        timer_16hz = 0;
    }
}

void RF_Delay_Init() {
    static uint8_t SA_saved = 0;

#ifdef _RF_CALIB
    return;
#endif

    if (tramp_lock)
        return;

    if (SA_saved == 0) {
        if (seconds >= WAIT_SA_CONFIG) {
            eep_wr(EEP_ADDR_SA_LOCK, SA_lock);
            SA_saved = 1;
        }
    }

    // init_rf
    if (seconds < WAIT_SA_CONFIG) { // wait for SA config vtx
        if (seconds < WAIT_SA_LOCK)
            return;
        else if (SA_lock)
            return;
        else
            seconds = WAIT_SA_CONFIG;
    } else if (rf_delay_init_done)
        return;
    else if (rf_init_done)
        return;
    else
        rf_delay_init_done = 1;

    if (last_SA_lock) {
        pwr_lmt_sec = PWR_LMT_SEC;
        if (SA_lock) {
            if (pwr_init == POWER_MAX + 2) { // 0mW
                RF_POWER = POWER_MAX + 2;
                cur_pwr = POWER_MAX + 2;
            } else {
                Init_6300RF(ch_init, PIT_MODE ? (POWER_MAX + 1) : pwr_init);
            }
            rf_auxadc_calib();
        }
    } else if (!mspVtxLock) {
        if (TEAM_RACE == 0x01)
            vtx_paralized();
#if (0)
        if (PIT_MODE == PIT_0MW) {
            pwr_lmt_done = 1;
            RF_POWER = POWER_MAX + 2;
            cur_pwr = POWER_MAX + 2;
            vtx_pit = PIT_0MW;
        } else if (PIT_MODE == PIT_P1MW) {
#else
        if (PIT_MODE != PIT_OFF) {
#endif
            Init_6300RF(RF_FREQ, POWER_MAX + 1);
            vtx_pit = PIT_P1MW;
        } else {
            WriteReg(0x8F, 0x00);
            WriteReg(0x8F, 0x01);
            rf_init(RF_FREQ, RF_BW);
            rf_set_channel(RF_FREQ);
            rf_set_power(0, 0);
            cur_pwr = RF_POWER;
            WriteReg(0x8F, 0x11);
            rf_delay_init_done = 1;
        }
        rf_auxadc_calib();
    }
}

void reset_config() {
    RF_FREQ = 0;
    RF_POWER = 0;
    LP_MODE = 0;
    PIT_MODE = 0;
    OFFSET_25MW = 0;
    TEAM_RACE = 0;
    BAUDRATE = 0;
    SHORTCUT = 0;
    eep_wr(EEP_ADDR_RF_FREQ, RF_FREQ);
    eep_wr(EEP_ADDR_RF_POWER, RF_POWER);
    eep_wr(EEP_ADDR_LPMODE, LP_MODE);
    eep_wr(EEP_ADDR_PITMODE, PIT_MODE);
    eep_wr(EEP_ADDR_25MW, OFFSET_25MW);
    eep_wr(EEP_ADDR_TEAM_RACE, TEAM_RACE);
    eep_wr(EEP_ADDR_BAUDRATE, BAUDRATE);
    eep_wr(EEP_ADDR_SHORTCUT, SHORTCUT);

    eep_wr(EEP_ADDR_CAM_TYPE, 0);
}

#ifdef USE_USB_DET
typedef void (*reset_mcu_ptr)(void);
reset_mcu_ptr reset_mcu = (reset_mcu_ptr)0x0000;

void usb_det_task() {
    if (USB_DET == 1) {
        LED_BLUE_OFF;
        WriteReg(0x8F, 0x10); // reset RF_chip
        while (USB_DET == 1) {
            WAIT(1);
        }
        // reset 5680
        reset_mcu();
    }
}
#endif

void check_eeprom() {
    const uint8_t tab_base_address[3] = {
        EEP_ADDR_TAB1,
        EEP_ADDR_TAB2,
        EEP_ADDR_TAB3,
    };
    const uint8_t dcoc_base_address[3] = {
        EEP_ADDR_DCOC1,
        EEP_ADDR_DCOC2,
        EEP_ADDR_DCOC3,
    };
    const uint8_t tab_range[2] = {8, 160};
    const uint8_t dcoc_range[2] = {80, 180};

    uint8_t reg[3];
    uint8_t ff_cnt[3];
    uint8_t i, j, k;

#ifdef _RF_CALIB
    return;
#endif

    // read all 3 table_power partitions
    for (i = 0; i < 3; i++) {
        ff_cnt[i] = 0;
        for (j = 0; j < FREQ_NUM_INTERNAL; j++) {
            for (k = 0; k < POWER_MAX + 1; k++) {
                ff_cnt[i] += (eep_rd(tab_base_address[i] + j * (POWER_MAX + 1) + k) == 0xff);
            }
        }
    }

#if (0)
    // If eeprom is new, init partition 0 with default table_power
    if (ff_cnt[0] == (FREQ_NUM_INTERNAL * (POWER_MAX + 1))) {
        for (j = 0; j < FREQ_NUM_INTERNAL; j++) {
            for (k = 0; k < POWER_MAX + 1; k++) {
                eep_wr(tab_base_address[0] + j * (POWER_MAX + 1) + k, table_power[j][k]);
            }
        }
        _outstring("\r\nInit tab partition 0");
    }
#endif

    // Init partition 1/2 by copy paratition 0 if is needed (one time)
    if ((ff_cnt[1] + ff_cnt[2]) > (FREQ_NUM_INTERNAL * (POWER_MAX + 1))) {
        for (j = 0; j < FREQ_NUM_INTERNAL; j++) {
            for (k = 0; k < POWER_MAX + 1; k++) {
                reg[0] = eep_rd(tab_base_address[0] + j * (POWER_MAX + 1) + k);
                for (i = 1; i < 3; i++) {
                    eep_wr(tab_base_address[i] + j * (POWER_MAX + 1) + k, reg[0]);
                }
            }
        }
        //_outstring("\r\nInit tab partition 1, 2");
    }

    // Check the validity of each value
    for (i = 0; i < FREQ_NUM_INTERNAL; i++) {
        for (j = 0; j < POWER_MAX + 1; j++) {
            for (k = 0; k < 3; k++) {
                reg[k] = eep_rd(tab_base_address[k] + i * (POWER_MAX + 1) + j);
            }

            if (reg[0] == reg[1] && reg[1] == reg[2] && reg[0] > tab_range[0] && reg[0] < tab_range[1])
                // all partition are right
                ;
            else if (reg[0] == reg[1] && reg[1] != reg[2] && reg[0] > tab_range[0] && reg[0] < tab_range[1]) {
                // partition 2 value is error
                eep_wr(tab_base_address[2] + i * (POWER_MAX + 1) + j, reg[0]);
            } else if (reg[0] == reg[2] && reg[1] != reg[2] && reg[0] > tab_range[0] && reg[0] < tab_range[1]) {
                // partition 1 value is error
                eep_wr(tab_base_address[1] + i * (POWER_MAX + 1) + j, reg[0]);
            } else if (reg[0] != reg[2] && reg[1] == reg[2] && reg[1] > tab_range[0] && reg[1] < tab_range[1]) {
                // partition 0 value is error
                eep_wr(tab_base_address[0] + i * (POWER_MAX + 1) + j, reg[1]);
            } else {
                for (k = 0; k < 3; k++) {
                    eep_wr(tab_base_address[k] + i * (POWER_MAX + 1) + j, table_power[i][j]);
                }
            }
        }
    }

    // read all 3 dcoc partitions
    for (i = 0; i < 3; i++) {
        ff_cnt[i] = 0;
        for (j = 0; j < 5; j++) {
            ff_cnt[i] += (eep_rd(dcoc_base_address[i] + j) == 0xff);
        }
    }

    // Init partition 1/2 by copy paratition 0 if is needed (one time)
    if ((ff_cnt[1] + ff_cnt[2]) > 5) {
        for (j = 0; j < 5; j++) {
            reg[0] = eep_rd(dcoc_base_address[0] + j);
            for (i = 1; i < 3; i++) {
                eep_wr(dcoc_base_address[i] + j, reg[0]);
            }
        }
        //_outstring("\r\nInit dcoc partition 1, 2");
    }

    // Check the validity of each value
    for (i = 0; i < 3; i++) {
        reg[i] = eep_rd(dcoc_base_address[i] + 0);
    }
    if (reg[0] == reg[1] && reg[1] == reg[2] && reg[0] == 0x00) {
        ;
    } else {
        for (i = 0; i < 3; i++) {
            eep_wr(dcoc_base_address[i], 0);
        }
        //_outstring("\r\ndcoc en err");
    }

    for (i = 1; i < 5; i++) {
        for (j = 0; j < 3; j++) {
            reg[j] = eep_rd(dcoc_base_address[j] + i);
        }
        if (reg[0] == reg[1] && reg[1] == reg[2] && reg[0] > dcoc_range[0] && reg[0] < dcoc_range[1])
            // all partition are right
            ;
        else if (reg[0] == reg[1] && reg[1] != reg[2] && reg[0] > dcoc_range[0] && reg[0] < dcoc_range[1]) {
            // partition 2 value is error
            eep_wr(dcoc_base_address[2] + i, reg[0]);
            //_outstring("\r\ndcoc2:");
            //_outchar('0' + i);
        } else if (reg[0] != reg[1] && reg[1] == reg[2] && reg[1] > dcoc_range[0] && reg[1] < dcoc_range[1]) {
            // partition 0 value is error
            eep_wr(dcoc_base_address[0] + i, reg[1]);
            //_outstring("\r\ndcoc0:");
            //_outchar('0' + i);
        } else if (reg[0] != reg[1] && reg[0] == reg[2] && reg[0] > dcoc_range[0] && reg[0] < dcoc_range[1]) {
            // partition 1 value is error
            eep_wr(dcoc_base_address[1] + i, reg[0]);
            //_outstring("\r\ndcoc1:");
            //_outchar('0' + i);
        } else {
            for (j = 0; j < 3; j++) {
                eep_wr(dcoc_base_address[j] + i, 128);
            }
            //_outstring("\r\ndcoc all:");
            //_outchar('0' + i);
        }
    }
}