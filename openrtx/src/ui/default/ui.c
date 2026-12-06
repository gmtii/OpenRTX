/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/*
 * The graphical user interface (GUI) works by splitting the screen in
 * horizontal rows, with row height depending on vertical resolution.
 *
 * The general screen layout is composed by an upper status bar at the
 * top of the screen and a lower status bar at the bottom.
 * The central portion of the screen is filled by two big text/number rows
 * And a small row.
 *
 * Below is shown the row height for two common display densities.
 *
 *        160x128 display (MD380)            Recommended font size
 *      ┌─────────────────────────┐
 *      │  top_status_bar (16px)  │  8 pt (11 px) font with 2 px vertical padding
 *      │      top_pad (4px)      │  4 px padding
 *      │      Line 1 (20px)      │  8 pt (11 px) font with 4 px vertical padding
 *      │      Line 2 (20px)      │  8 pt (11 px) font with 4 px vertical padding
 *      │                         │
 *      │      Line 3 (40px)      │  16 pt (xx px) font with 6 px vertical padding
 *      │ RSSI+squelch bar (20px) │  20 px
 *      │      bottom_pad (4px)   │  4 px padding
 *      └─────────────────────────┘
 *
 *         128x64 display (GD-77)
 *      ┌─────────────────────────┐
 *      │  top_status_bar (11 px) │  6 pt (9 px) font with 1 px vertical padding
 *      │      top_pad (1px)      │  1 px padding
 *      │      Line 1 (10px)      │  6 pt (9 px) font without vertical padding
 *      │      Line 2 (10px)      │  6 pt (9 px) font with 2 px vertical padding
 *      │      Line 3 (18px)      │  12 pt (xx px) font with 0 px vertical padding
 *      │ RSSI+squelch bar (11px) │  11 px
 *      │      bottom_pad (1px)   │  1 px padding
 *      └─────────────────────────┘
 *
 *         128x48 display (RD-5R)
 *      ┌─────────────────────────┐
 *      │  top_status_bar (11 px) │  6 pt (9 px) font with 1 px vertical padding
 *      ├─────────────────────────┤  1 px line
 *      │      Line 2 (10px)      │  8 pt (11 px) font with 4 px vertical padding
 *      │      Line 3 (18px)      │  8 pt (11 px) font with 4 px vertical padding
 *      └─────────────────────────┘
 */

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include "ui/ui_default.h"
#include "rtx/rtx.h"
#include "interfaces/platform.h"
#include "interfaces/display.h"
#include "interfaces/cps_io.h"
#include "interfaces/nvmem.h"
#include "interfaces/delays.h"
#include <string.h>
#include "core/battery.h"
#include "core/input.h"
#include "core/utils.h"
#include "hwconfig.h"
#include "core/voicePromptUtils.h"
#include "core/beeps.h"
#ifdef CONFIG_ACARS
#include "protocols/ACARS/Acars.h"
#endif
#ifdef CONFIG_AIS
#include "protocols/AIS/Ais.h"
#endif
#ifdef CONFIG_TETRA
#include "protocols/TETRA/TetraCell.h"
#include "protocols/TETRA/TetraHeard.h"
#include "protocols/TETRA/TetraStatus.h"
#include "protocols/TETRA/TetraScan.h"
#include "protocols/TETRA/TetraRoam.h"
#include "protocols/TETRA/TetraSpeech.h"
#include "protocols/TETRA/TetraSds.h"
#endif
#ifdef CONFIG_DMR_RX
#include "protocols/DMR/dmr_track.h"
#endif
#include "core/messages.h"

/* UI main screen functions, their implementation is in "ui_main.c" */
extern void _ui_drawMainBackground();
extern void _ui_drawMainTop(ui_state_t* ui_state);
extern void _ui_drawVFOMiddle();
extern void _ui_drawMEMMiddle();
extern void _ui_drawVFOBottom();
extern void _ui_drawMEMBottom();
extern void _ui_drawMainVFO(ui_state_t* ui_state);
extern void _ui_drawMainVFOInput(ui_state_t* ui_state);
extern void _ui_drawMainMEM(ui_state_t* ui_state);
/* UI menu functions, their implementation is in "ui_menu.c" */
extern void _ui_drawMenuTop(ui_state_t* ui_state);
extern void _ui_drawMenuBank(ui_state_t* ui_state);
extern void _ui_drawMenuChannel(ui_state_t* ui_state);
extern void _ui_drawMenuContacts(ui_state_t* ui_state);
#ifdef CONFIG_GPS
extern void _ui_drawMenuGPS();
extern void _ui_drawSettingsGPS(ui_state_t* ui_state);
#endif
extern void _ui_drawSettingsAccessibility(ui_state_t* ui_state);
extern void _ui_drawMenuSettings(ui_state_t* ui_state);
extern void _ui_drawMenuBackupRestore(ui_state_t* ui_state);
extern void _ui_drawMenuBackup(ui_state_t* ui_state);
extern void _ui_drawMenuRestore(ui_state_t* ui_state);
extern void _ui_drawMenuInfo(ui_state_t* ui_state);
extern void _ui_drawMenuAbout(ui_state_t* ui_state);
#ifdef CONFIG_RTC
extern void _ui_drawSettingsTimeDate();
extern void _ui_drawSettingsTimeDateSet(ui_state_t* ui_state);
#endif
extern void _ui_drawSettingsDisplay(ui_state_t* ui_state);
extern void _ui_drawSettingsM17(ui_state_t* ui_state);
#ifdef CONFIG_DMR_TX
extern void _ui_drawSettingsDmr(ui_state_t* ui_state);
#endif
extern void _ui_drawSettingsFM(ui_state_t* ui_state);
extern void _ui_drawSettingsVoicePrompts(ui_state_t* ui_state);
extern void _ui_drawSettingsReset2Defaults(ui_state_t* ui_state);
extern void _ui_drawSettingsRadio(ui_state_t* ui_state);
#ifdef CONFIG_TETRA
extern void _ui_drawSettingsTetra(ui_state_t* ui_state);
#endif
#ifdef CONFIG_BOOT_PIN
extern void _ui_drawBootPin(void);
#endif
extern bool _ui_drawMacroMenu(ui_state_t* ui_state);
#ifdef CONFIG_UI_SAVE_CHANNEL
extern void _ui_drawChannelSave(ui_state_t* ui_state);
extern const char *_ui_modeLabel(uint8_t mode);
extern uint8_t _ui_menuRows(void);
#endif
#ifdef CONFIG_SPECTRUM
extern void _ui_drawSpectrum(ui_state_t* ui_state);
#ifdef CONFIG_FM_BROADCAST
extern void _ui_drawFmRadio(ui_state_t* ui_state);
#endif
extern bool _ui_spectrumUpdate(ui_state_t* ui_state);
extern uint8_t _ui_spectrumPeak(ui_state_t* ui_state);
extern uint8_t _ui_spectrumNextPeak(ui_state_t* ui_state, int dir);
extern uint8_t _ui_spectrumPeakNear(ui_state_t* ui_state, uint8_t radius);
#endif
extern void _ui_reset_menu_anouncement_tracking();
/* UI messages functions, their implementation is in "ui_messages.c" */
#ifdef CONFIG_MESSAGES
extern void _ui_drawMessagesList(ui_state_t *ui_state);
extern void _ui_drawMessagesDetail(ui_state_t *ui_state);
extern void _ui_drawMessagesCompose(ui_state_t *ui_state);
extern void _ui_fsmMessagesList(ui_state_t *ui_state, kbd_msg_t msg);
extern void _ui_fsmMessagesDetail(ui_state_t *ui_state, kbd_msg_t msg);
extern void _ui_fsmMessagesCompose(ui_state_t *ui_state, kbd_msg_t msg);
extern void _ui_endCompose(ui_state_t *ui_state);
#endif
// TODO: get these from ui strings / currentLanguage
const char *menu_items[] =
{
    "Banks",
    "Channels",
    "Contacts",
#ifdef CONFIG_GPS
    "GPS",
#endif
#ifdef CONFIG_MESSAGES
    "Messages",
#endif
    "Settings",
    "Info",
    "About"
};

const char *settings_items[] =
{
    "Display",
#ifdef CONFIG_RTC
    "Time & Date",
#endif
#ifdef CONFIG_GPS
    "GPS",
#endif
    "Radio",
#ifdef CONFIG_M17
    "M17",
#endif
#ifdef CONFIG_DMR_TX
    "DMR",
#endif
#ifdef CONFIG_TETRA
    "TETRA",
#endif
    "FM",
    "Accessibility",
    "Default Settings"
};

const char *display_items[] =
{
#ifdef CONFIG_SCREEN_BRIGHTNESS
    "Brightness",
#endif
#ifdef CONFIG_SCREEN_CONTRAST
    "Contrast",
#endif
    "Timer",
    "Battery Icon",
    "RX Wake",
#ifdef CONFIG_DISPLAY_THEME
    "Theme",
#endif
};

#ifdef CONFIG_DISPLAY_THEME
// Values of Settings > Display > Theme, enum gfxTheme
const char *display_theme_values[] =
{
    "Normal",
    "Night",
    "Sun",
    "Green",
    "Amber",
};

// Order in which the themes come, the single-colour ones together
static const uint8_t display_theme_order[] =
{
    GFX_THEME_NORMAL,
    GFX_THEME_NIGHT,
    GFX_THEME_GREEN,
    GFX_THEME_AMBER,
    GFX_THEME_SUN,
};
#endif

#ifdef CONFIG_GPS
const char *settings_gps_items[] =
{
    "GPS Enabled",
#ifdef CONFIG_RTC
    "GPS Set Time",
    "UTC Timezone"
#endif
};
#endif

const char *settings_radio_items[] =
{
    "Offset",
    "Direction",
    "Step",
#ifdef CONFIG_BOOT_PIN
    "Boot PIN",
#endif
    "TX inhibit",
#ifdef CONFIG_QTH_GRID
    "Locator",
#endif
};

#ifdef CONFIG_TETRA
const char *settings_tetra_items[] =
{
    "Roaming",
#ifdef CONFIG_TETRA_AFC
    "AFC",
#endif
    "Late calls",
    "Encrypted",
    "Tones",
    "LIP requests",
    "Group filter",
    "Group priority",
    "UL demod",
};
const uint8_t settings_tetra_num = sizeof(settings_tetra_items)
                                 / sizeof(settings_tetra_items[0]);
#endif

const char * settings_m17_items[] =
{
    "Callsign",
    "Meta Txt",
    "CAN",
    "CAN RX Check"
};

#ifdef CONFIG_DMR_TX
const char *settings_dmr_items[] =
{
    "DMR ID",
    "TG/ID",
    "Call",
    "CC",
    "Slot",
    "TX Polarity"
};
#endif

const char* settings_fm_items[] =
{
    "CTCSS Tone",
    "CTCSS En."
};

const char * settings_accessibility_items[] =
{
    "Macro Latch",
    "Voice",
    "Phonetic"
};

const char *backup_restore_items[] =
{
    "Backup",
    "Restore"
};

const char *info_items[] =
{
    "",
    "Bat. Voltage",
    "Bat. Charge",
    "RSSI",
    "Used heap",
    "Band",
    "VHF",
    "UHF",
    "Hw Version",
#ifdef PLATFORM_TTWRPLUS
    "Radio",
    "Radio FW",
#endif
};

const char *authors[] =
{
    "Niccolo' IU2KIN",
    "Silvano IU2KWO",
    "Federico IU2NUO",
    "Fred IU2NRO",
    "Joseph VK7JS",
    "Morgan ON4MOD",
    "Marco DM4RCO"
};

static const char *symbols_ITU_T_E161[] =
{
    " 0",
    ",.?1",
    "abc2ABC",
    "def3DEF",
    "ghi4GHI",
    "jkl5JKL",
    "mno6MNO",
    "pqrs7PQRS",
    "tuv8TUV",
    "wxyz9WXYZ",
    "-/*",
    "#"
};

static const char *symbols_ITU_T_E161_callsign[] =
{
    "0 ",
    "1",
    "ABC2",
    "DEF3",
    "GHI4",
    "JKL5",
    "MNO6",
    "PQRS7",
    "TUV8",
    "WXYZ9",
    "-/",
    ""
};

// Calculate number of menu entries
const uint8_t menu_num = sizeof(menu_items)/sizeof(menu_items[0]);
const uint8_t settings_num = sizeof(settings_items)/sizeof(settings_items[0]);
const uint8_t display_num = sizeof(display_items)/sizeof(display_items[0]);
#ifdef CONFIG_GPS
const uint8_t settings_gps_num = sizeof(settings_gps_items)/sizeof(settings_gps_items[0]);
#endif
const uint8_t settings_radio_num = sizeof(settings_radio_items)/sizeof(settings_radio_items[0]);
#ifdef CONFIG_M17
const uint8_t settings_m17_num = sizeof(settings_m17_items)/sizeof(settings_m17_items[0]);
#endif
#ifdef CONFIG_DMR_TX
const uint8_t settings_dmr_num = sizeof(settings_dmr_items)/sizeof(settings_dmr_items[0]);
#endif
const uint8_t settings_fm_num = sizeof(settings_fm_items) / sizeof(settings_fm_items[0]);
const uint8_t settings_accessibility_num = sizeof(settings_accessibility_items)/sizeof(settings_accessibility_items[0]);
const uint8_t backup_restore_num = sizeof(backup_restore_items)/sizeof(backup_restore_items[0]);
const uint8_t info_num = sizeof(info_items)/sizeof(info_items[0]);
const uint8_t author_num = sizeof(authors)/sizeof(authors[0]);

const color_t color_black = {0, 0, 0, 255};
const color_t color_grey = {60, 60, 60, 255};
const color_t color_white = {255, 255, 255, 255};
const color_t yellow_fab413 = {250, 180, 19, 255};

layout_t layout;
state_t last_state;
bool macro_latched;
static ui_state_t ui_state;
static bool macro_menu = false;
static bool layout_ready = false;
static bool redraw_needed = true;

static bool standby = false;
static long long last_event_tick = 0;

// UI event queue
static uint8_t evQueue_rdPos;
static uint8_t evQueue_wrPos;
static event_t evQueue[MAX_NUM_EVENTS];


static void _ui_calculateLayout(layout_t *layout)
{
    // Horizontal line height
    static const uint16_t hline_h = 1;
    // Compensate for fonts printing below the start position
    static const uint16_t text_v_offset = 1;

    // Calculate UI layout depending on vertical resolution
    // Tytera MD380, MD-UV380
    #if CONFIG_SCREEN_HEIGHT > 127

    // Height and padding shown in diagram at beginning of file
    static const uint16_t top_h = 16;
    static const uint16_t top_pad = 4;
    static const uint16_t line1_h = 20;
    static const uint16_t line2_h = 20;
    static const uint16_t line3_h = 20;
    static const uint16_t line3_large_h = 40;
    static const uint16_t line4_h = 20;
    static const uint16_t menu_h = 16;
    static const uint16_t bottom_h = 23;
    static const uint16_t bottom_pad = top_pad;
    static const uint16_t status_v_pad = 2;
    static const uint16_t small_line_v_pad = 2;
    static const uint16_t big_line_v_pad = 6;
    static const uint16_t horizontal_pad = 4;

    // Top bar font: 8 pt
    static const fontSize_t   top_font = FONT_SIZE_8PT;
    static const symbolSize_t top_symbol_size = SYMBOLS_SIZE_8PT;
    // Text line font: 8 pt
    static const fontSize_t line1_font = FONT_SIZE_8PT;
    static const symbolSize_t line1_symbol_size = SYMBOLS_SIZE_8PT;
    static const fontSize_t line2_font = FONT_SIZE_8PT;
    static const symbolSize_t line2_symbol_size = SYMBOLS_SIZE_8PT;
    static const fontSize_t line3_font = FONT_SIZE_8PT;
    static const symbolSize_t line3_symbol_size = SYMBOLS_SIZE_8PT;
    static const fontSize_t line4_font = FONT_SIZE_8PT;
    static const symbolSize_t line4_symbol_size = SYMBOLS_SIZE_8PT;
    // Message font
    const fontSize_t message_font = FONT_SIZE_6PT;
    // Frequency line font: 16 pt
    static const fontSize_t line3_large_font = FONT_SIZE_16PT;
    // Bottom bar font: 8 pt
    static const fontSize_t bottom_font = FONT_SIZE_8PT;
    // TimeDate/Frequency input font
    static const fontSize_t input_font = FONT_SIZE_12PT;
    // Menu font
    static const fontSize_t menu_font = FONT_SIZE_8PT;

    // Radioddity GD-77
    #elif CONFIG_SCREEN_HEIGHT > 63

    // Height and padding shown in diagram at beginning of file
    static const uint16_t top_h = 11;
    static const uint16_t top_pad = 1;
    static const uint16_t line1_h = 10;
    static const uint16_t line2_h = 10;
    static const uint16_t line3_h = 10;
    static const uint16_t line3_large_h = 16;
    static const uint16_t line4_h = 10;
    static const uint16_t menu_h = 10;
    static const uint16_t bottom_h = 15;
    static const uint16_t bottom_pad = 0;
    static const uint16_t status_v_pad = 1;
    static const uint16_t small_line_v_pad = 1;
    static const uint16_t big_line_v_pad = 0;
    static const uint16_t horizontal_pad = 4;

    // Top bar font: 6 pt
    static const fontSize_t   top_font = FONT_SIZE_6PT;
    static const symbolSize_t top_symbol_size = SYMBOLS_SIZE_6PT;
    // Middle line fonts: 5, 8, 8 pt
    static const fontSize_t line1_font = FONT_SIZE_6PT;
    static const symbolSize_t line1_symbol_size = SYMBOLS_SIZE_6PT;
    static const fontSize_t line2_font = FONT_SIZE_6PT;
    static const symbolSize_t line2_symbol_size = SYMBOLS_SIZE_6PT;
    static const fontSize_t line3_font = FONT_SIZE_6PT;
    static const symbolSize_t line3_symbol_size = SYMBOLS_SIZE_6PT;
    static const fontSize_t line3_large_font = FONT_SIZE_10PT;
    static const fontSize_t line4_font = FONT_SIZE_6PT;
    static const symbolSize_t line4_symbol_size = SYMBOLS_SIZE_6PT;
    // Message font
    const fontSize_t message_font = FONT_SIZE_6PT;
    // Bottom bar font: 6 pt
    static const fontSize_t bottom_font = FONT_SIZE_6PT;
    // TimeDate/Frequency input font
    static const fontSize_t input_font = FONT_SIZE_8PT;
    // Menu font
    static const fontSize_t menu_font = FONT_SIZE_6PT;

    // Radioddity RD-5R
    #elif CONFIG_SCREEN_HEIGHT > 47

    // Height and padding shown in diagram at beginning of file
    static const uint16_t top_h = 11;
    static const uint16_t top_pad = 1;
    static const uint16_t line1_h = 0;
    static const uint16_t line2_h = 10;
    static const uint16_t line3_h = 10;
    static const uint16_t line3_large_h = 18;
    static const uint16_t line4_h = 10;
    static const uint16_t menu_h = 10;
    static const uint16_t bottom_h = 0;
    static const uint16_t bottom_pad = 0;
    static const uint16_t status_v_pad = 1;
    static const uint16_t small_line_v_pad = 1;
    static const uint16_t big_line_v_pad = 0;
    static const uint16_t horizontal_pad = 4;

    // Top bar font: 6 pt
    static const fontSize_t   top_font = FONT_SIZE_6PT;
    static const symbolSize_t top_symbol_size = SYMBOLS_SIZE_6PT;
    // Middle line fonts: 16, 16
    static const fontSize_t line2_font = FONT_SIZE_6PT;
    static const fontSize_t line3_font = FONT_SIZE_6PT;
    static const fontSize_t line4_font = FONT_SIZE_6PT;
    static const fontSize_t line3_large_font = FONT_SIZE_12PT;
    // TimeDate/Frequency input font
    static const fontSize_t input_font = FONT_SIZE_8PT;
    // Menu font
    static const fontSize_t menu_font = FONT_SIZE_6PT;
    // Message font
    const fontSize_t message_font = FONT_SIZE_6PT;
    // Not present on this resolution
    static const fontSize_t line1_font = 0;
    static const fontSize_t bottom_font = 0;

    #else
    #error Unsupported vertical resolution!
    #endif

    // Calculate printing positions
    static const uint16_t top_pos   = top_h - status_v_pad - text_v_offset;
    static const uint16_t line1_pos = top_h + top_pad + line1_h - small_line_v_pad - text_v_offset;
    static const uint16_t line2_pos = top_h + top_pad + line1_h + line2_h - small_line_v_pad - text_v_offset;
    static const uint16_t line3_pos = top_h + top_pad + line1_h + line2_h + line3_h - small_line_v_pad - text_v_offset;
    static const uint16_t line4_pos = top_h + top_pad + line1_h + line2_h + line3_h + line4_h - small_line_v_pad - text_v_offset;
    static const uint16_t line3_large_pos = top_h + top_pad + line1_h + line2_h + line3_large_h - big_line_v_pad - text_v_offset;
    static const uint16_t bottom_pos = CONFIG_SCREEN_HEIGHT - bottom_pad - status_v_pad - text_v_offset;

    layout_t new_layout =
    {
        hline_h,
        top_h,
        line1_h,
        line2_h,
        line3_h,
        line3_large_h,
        line4_h,
        menu_h,
        bottom_h,
        bottom_pad,
        status_v_pad,
        horizontal_pad,
        text_v_offset,
        {horizontal_pad, top_pos},
        {horizontal_pad, line1_pos},
        {horizontal_pad, line2_pos},
        {horizontal_pad, line3_pos},
        {horizontal_pad, line3_large_pos},
        {horizontal_pad, line4_pos},
        {horizontal_pad, bottom_pos},
        top_font,
        top_symbol_size,
        line1_font,
        line1_symbol_size,
        line2_font,
        line2_symbol_size,
        line3_font,
        line3_symbol_size,
        line3_large_font,
        line4_font,
        line4_symbol_size,
        bottom_font,
        input_font,
        menu_font,
        message_font
    };

    memcpy(layout, &new_layout, sizeof(layout_t));
}

static void _ui_drawLowBatteryScreen()
{
    gfx_clearScreen();
    uint16_t bat_width = CONFIG_SCREEN_WIDTH / 2;
    uint16_t bat_height = CONFIG_SCREEN_HEIGHT / 3;
    point_t bat_pos = {CONFIG_SCREEN_WIDTH / 4, CONFIG_SCREEN_HEIGHT / 8};
    gfx_drawBattery(bat_pos, bat_width, bat_height, 10);
    point_t text_pos_1 = {0, CONFIG_SCREEN_HEIGHT * 2 / 3};
    point_t text_pos_2 = {0, CONFIG_SCREEN_HEIGHT * 2 / 3 + 16};

    gfx_print(text_pos_1,
              FONT_SIZE_6PT,
              TEXT_ALIGN_CENTER,
              color_white,
              currentLanguage->forEmergencyUse);
    gfx_print(text_pos_2,
              FONT_SIZE_6PT,
              TEXT_ALIGN_CENTER,
              color_white,
              currentLanguage->pressAnyButton);
}

static freq_t _ui_freq_add_digit(freq_t freq, uint8_t pos, uint8_t number)
{
    freq_t coefficient = 100;
    for(uint8_t i=0; i < FREQ_DIGITS - pos; i++)
    {
        coefficient *= 10;
    }
    return freq += number * coefficient;
}

#ifdef CONFIG_RTC
static void _ui_timedate_add_digit(datetime_t *timedate, uint8_t pos,
                                   uint8_t number)
{
    vp_flush();
    vp_queueInteger(number);
    if (pos == 2 || pos == 4)
        vp_queuePrompt(PROMPT_SLASH);
    // just indicates separation of date and time.
    if (pos==6) // start of time.
        vp_queueString("hh:mm", vpAnnounceCommonSymbols|vpAnnounceLessCommonSymbols);
    if (pos == 8)
        vp_queuePrompt(PROMPT_COLON);
    vp_play();

    switch(pos)
    {
        // Set date
        case 1:
            timedate->date += number * 10;
            break;
        case 2:
            timedate->date += number;
            break;
        // Set month
        case 3:
            timedate->month += number * 10;
            break;
        case 4:
            timedate->month += number;
            break;
        // Set year
        case 5:
            timedate->year += number * 10;
            break;
        case 6:
            timedate->year += number;
            break;
        // Set hour
        case 7:
            timedate->hour += number * 10;
            break;
        case 8:
            timedate->hour += number;
            break;
        // Set minute
        case 9:
            timedate->minute += number * 10;
            break;
        case 10:
            timedate->minute += number;
            break;
    }
}
#endif

static bool _ui_freq_check_limits(freq_t freq)
{
    bool valid = false;
    const hwInfo_t* hwinfo = platform_getHwInfo();
    if(hwinfo->vhf_band)
    {
        // hwInfo_t frequencies are in MHz
        if(freq >= (hwinfo->vhf_minFreq * 1000000) &&
           freq <= (hwinfo->vhf_maxFreq * 1000000))
        valid = true;
    }
    if(hwinfo->uhf_band)
    {
        // hwInfo_t frequencies are in MHz
        if(freq >= (hwinfo->uhf_minFreq * 1000000) &&
           freq <= (hwinfo->uhf_maxFreq * 1000000))
        valid = true;
    }
    return valid;
}

static bool _ui_channel_valid(channel_t* channel)
{
return _ui_freq_check_limits(channel->rx_frequency) &&
       _ui_freq_check_limits(channel->tx_frequency);
}

static bool _ui_drawDarkOverlay()
{
    color_t alpha_grey = {0, 0, 0, 255};
    point_t origin = {0, 0};
    gfx_drawRect(origin, CONFIG_SCREEN_WIDTH, CONFIG_SCREEN_HEIGHT, alpha_grey, true);
    return true;
}

static int _ui_fsm_loadChannel(int16_t channel_index, bool *sync_rtx)
{
    channel_t channel;
    int32_t selected_channel = channel_index;
#ifdef CONFIG_UI_SAVE_CHANNEL
    // The banks are pages of memory slots: the index is a slot all the
    // same, and a memory outside the bank's page leaves the bank
    if(state.bank_enabled)
    {
        uint8_t rows = _ui_menuRows();
        if((channel_index / rows) != state.bank)
            state.bank_enabled = false;
    }
#else
    // If a bank is active, get index from current bank
    if(state.bank_enabled)
    {
        bankHdr_t bank = { 0 };
        cps_readBankHeader(&bank, state.bank);
        if((channel_index < 0) || (channel_index >= bank.ch_count))
            return -1;
        channel_index = cps_readBankData(state.bank, channel_index);
    }
#endif

    int result = cps_readChannel(&channel, channel_index);
    // Read successful and channel is valid
    if((result != -1) && _ui_channel_valid(&channel))
    {
        // Set new channel index
        state.channel_index = selected_channel;
        // Copy channel read to state
        state.channel = channel;
        *sync_rtx = true;
    }

    return result;
}

static void _ui_fsm_confirmVFOInput(bool *sync_rtx)
{
    vp_flush();
    // Switch to TX input
    if(ui_state.input_set == SET_RX)
    {
        ui_state.input_set = SET_TX;
        // Reset input position
        ui_state.input_position = 0;
        // announce the rx frequency just confirmed with Enter.
        vp_queueFrequency(ui_state.new_rx_frequency);
        // defer playing till the end.
        // indicate that the user has moved to the tx freq field.
        vp_announceInputReceiveOrTransmit(true, vpqDefault);
    }
    else if(ui_state.input_set == SET_TX)
    {
        // Save new frequency setting
        // If TX frequency was not set, TX = RX
        if(ui_state.new_tx_frequency == 0)
        {
            ui_state.new_tx_frequency = ui_state.new_rx_frequency;
        }
        // Apply new frequencies if they are valid
        if(_ui_freq_check_limits(ui_state.new_rx_frequency) &&
           _ui_freq_check_limits(ui_state.new_tx_frequency))
        {
            state.channel.rx_frequency = ui_state.new_rx_frequency;
            state.channel.tx_frequency = ui_state.new_tx_frequency;
            *sync_rtx = true;
            // force init to clear any prompts in progress.
            // defer play because play is called at the end of the function
            //due to above freq queuing.
            vp_announceFrequencies(state.channel.rx_frequency,
                                   state.channel.tx_frequency, vpqInit);
        }
        else
        {
            vp_announceError(vpqInit);
        }

        state.ui_screen = MAIN_VFO;
    }

    vp_play();
}

static void _ui_fsm_insertVFONumber(kbd_msg_t msg, bool *sync_rtx)
{
    // Advance input position
    ui_state.input_position += 1;
    // clear any prompts in progress.
    vp_flush();
    // Save pressed number to calculate frequency and show in GUI
    ui_state.input_number = input_getPressedNumber(msg);
    // queue the digit just pressed.
    vp_queueInteger(ui_state.input_number);
    // queue  point if user has entered three digits.
    if (ui_state.input_position == 3)
        vp_queuePrompt(PROMPT_POINT);

    if(ui_state.input_set == SET_RX)
    {
        if(ui_state.input_position == 1)
            ui_state.new_rx_frequency = 0;
        // Calculate portion of the new RX frequency
        ui_state.new_rx_frequency = _ui_freq_add_digit(ui_state.new_rx_frequency,
                                                       ui_state.input_position,
                                                       ui_state.input_number);
        if(ui_state.input_position >= FREQ_DIGITS)
        {// queue the rx freq just completed.
            vp_queueFrequency(ui_state.new_rx_frequency);
            /// now queue tx as user has changed fields.
            vp_queuePrompt(PROMPT_TRANSMIT);
            // Switch to TX input
            ui_state.input_set = SET_TX;
            // Reset input position
            ui_state.input_position = 0;
            // Reset TX frequency
            ui_state.new_tx_frequency = 0;
        }
    }
    else if(ui_state.input_set == SET_TX)
    {
        if(ui_state.input_position == 1)
            ui_state.new_tx_frequency = 0;
        // Calculate portion of the new TX frequency
        ui_state.new_tx_frequency = _ui_freq_add_digit(ui_state.new_tx_frequency,
                                                       ui_state.input_position,
                                                       ui_state.input_number);
        if(ui_state.input_position >= FREQ_DIGITS)
        {
            // Save both inserted frequencies
            if(_ui_freq_check_limits(ui_state.new_rx_frequency) &&
               _ui_freq_check_limits(ui_state.new_tx_frequency))
            {
                state.channel.rx_frequency = ui_state.new_rx_frequency;
                state.channel.tx_frequency = ui_state.new_tx_frequency;
                *sync_rtx = true;
                // play is called at end.
                vp_announceFrequencies(state.channel.rx_frequency,
                                       state.channel.tx_frequency, vpqInit);
            }

            state.ui_screen = MAIN_VFO;
        }
    }

    vp_play();
}

#ifdef CONFIG_SCREEN_BRIGHTNESS
static void _ui_changeBrightness(int variation)
{
    // The brightness of the screen theme in use
    uint8_t *brightness = state_brightness();
    *brightness += variation;

    // Max value for brightness is 100, min value is set to 5 to avoid complete
    //  display shutdown.
    if(*brightness > 100) *brightness = 100;
    if(*brightness < 5)   *brightness = 5;

    display_setBacklightLevel(*brightness);
}
#endif

#ifdef CONFIG_DISPLAY_THEME
/**
 * Switch the screen theme: its colours and its backlight level, the night
 * one as last set, the sun one at 100.
 */
static void _ui_setTheme(uint8_t theme)
{
    state.settings.displayTheme = theme;
    if(theme == GFX_THEME_SUN)
        state.sun_brightness = 100;
    gfx_setTheme(theme);
    display_setBacklightLevel(*state_brightness());
    redraw_needed = true;
}

/**
 * Next screen theme, or the previous one (dir < 0): normal, night, green,
 * amber, sun.
 */
static void _ui_nextTheme(int dir)
{
    const size_t n = ARRAY_SIZE(display_theme_order);
    size_t pos = 0;
    while((pos < n - 1)
          && (display_theme_order[pos] != state.settings.displayTheme))
        pos++;

    pos = (dir < 0) ? (pos + n - 1) % n : (pos + 1) % n;
    _ui_setTheme(display_theme_order[pos]);
}
#endif

#ifdef CONFIG_SCREEN_CONTRAST
static void _ui_changeContrast(int variation)
{
    if(variation >= 0)
        state.settings.contrast =
        (255 - state.settings.contrast < variation) ? 255 : state.settings.contrast + variation;
    else
        state.settings.contrast =
        (state.settings.contrast < -variation) ? 0 : state.settings.contrast + variation;

    display_setContrast(state.settings.contrast);
}
#endif

static void _ui_changeTimer(int variation)
{
    if ((state.settings.display_timer == TIMER_OFF && variation < 0) ||
        (state.settings.display_timer == TIMER_1H && variation > 0))
    {
        return;
    }

    state.settings.display_timer += variation;
}

static void _ui_changeMacroLatch(bool newVal)
{
    state.settings.macroMenuLatch = newVal ? 1 : 0;
    vp_announceSettingsOnOffToggle(&currentLanguage->macroLatching,
                                   vp_getVoiceLevelQueueFlags(),
                                   state.settings.macroMenuLatch);
}

#ifdef CONFIG_M17
static inline void _ui_changeM17Can(int variation)
{
    uint8_t can = state.settings.m17_can;
    state.settings.m17_can = (can + variation) % 16;
}
#endif

static void _ui_changeVoiceLevel(int variation)
{
    if ((state.settings.vpLevel == vpNone && variation < 0) ||
        (state.settings.vpLevel == vpHigh && variation > 0))
        {
            return;
        }

    state.settings.vpLevel += variation;

    // Force these flags to ensure the changes are spoken for levels 1 through 3.
    enum vpQueueFlags flags = vpqInit
                         | vpqAddSeparatingSilence
                         | vpqPlayImmediately;

    if (!vp_isPlaying())
    {
        flags |= vpqIncludeDescriptions;
    }

    vp_announceSettingsVoiceLevel(flags);
}

static void _ui_changePhoneticSpell(bool newVal)
{
    state.settings.vpPhoneticSpell = newVal ? 1 : 0;

    vp_announceSettingsOnOffToggle(&currentLanguage->phonetic,
                                   vp_getVoiceLevelQueueFlags(),
                                   state.settings.vpPhoneticSpell);
}

bool _ui_checkStandby(long long time_since_last_event)
{
    if (standby)
    {
        return false;
    }

    switch (state.settings.display_timer)
    {
        case TIMER_OFF:
            return false;
        case TIMER_5S:
        case TIMER_10S:
        case TIMER_15S:
        case TIMER_20S:
        case TIMER_25S:
        case TIMER_30S:
            return time_since_last_event >= (5000 * state.settings.display_timer);
        case TIMER_1M:
        case TIMER_2M:
        case TIMER_3M:
        case TIMER_4M:
        case TIMER_5M:
            return time_since_last_event >=
                (60000 * (state.settings.display_timer - (TIMER_1M - 1)));
        case TIMER_15M:
        case TIMER_30M:
        case TIMER_45M:
            return time_since_last_event >=
                (60000 * 15 * (state.settings.display_timer - (TIMER_15M - 1)));
        case TIMER_1H:
            return time_since_last_event >= 60 * 60 * 1000;
    }

    // unreachable code
    return false;
}

static void _ui_enterStandby()
{
    if(standby)
        return;

    standby = true;
    redraw_needed = false;
    display_setBacklightLevel(0);
}

static bool _ui_exitStandby(long long now)
{
    last_event_tick = now;

    if(!standby)
        return false;

    standby = false;
    redraw_needed = true;
    display_setBacklightLevel(*state_brightness());

    return true;
}

// TODO: find a better home for this function
int _ui_handleToneSelectScroll(bool direction_up)
{
    bool tone_tx_enable = state.channel.fm.txToneEn;
    bool tone_rx_enable = state.channel.fm.rxToneEn;
    uint8_t tone_flags = tone_tx_enable << 1 | tone_rx_enable;

    if(direction_up)
        tone_flags++;
    else
        tone_flags--;

    tone_flags %= 4;
    tone_tx_enable = tone_flags >> 1;
    tone_rx_enable = tone_flags & 1;
    state.channel.fm.txToneEn = tone_tx_enable;
    state.channel.fm.rxToneEn = tone_rx_enable;

    return 1;
}

#ifdef CONFIG_SPECTRUM
/* Spectrum spans, in Hz: SPECTRUM_POINTS points each */
static const freq_t spectrum_spans[] =
{
    100000, 200000, 500000, 1000000, 2000000, 5000000, 10000000, 20000000
};
#define SPECTRUM_DEFAULT_SPAN 3 // 1 MHz, 12.5 kHz steps

/**
 * Sweep the current span around a frequency, kept within the radio's limits.
 */
static void _ui_spectrumSweep(freq_t center)
{
    const hwInfo_t* hwinfo = platform_getHwInfo();
    freq_t lo = (hwinfo->vhf_band ? hwinfo->vhf_minFreq
                                  : hwinfo->uhf_minFreq) * 1000000;
    freq_t hi = (hwinfo->uhf_band ? hwinfo->uhf_maxFreq
                                  : hwinfo->vhf_maxFreq) * 1000000;
    freq_t span = spectrum_spans[ui_state.spec_span];
    freq_t step = span / SPECTRUM_POINTS;

    // Points on multiples of the step
    freq_t start = (center > lo + span / 2) ? center - span / 2 : lo;
    start -= start % step;
    if(start < lo)
        start = lo;
    if(start + span > hi)
        start = hi - span;

    ui_state.spec_start   = start;
    ui_state.spec_step    = step;
    ui_state.spec_sweeps  = 0;
    ui_state.spec_marker  = (center - start) / step;
    if(ui_state.spec_marker >= SPECTRUM_POINTS)
        ui_state.spec_marker = SPECTRUM_POINTS / 2;
    rtx_spectrumStart(start, step, SPECTRUM_POINTS);
}

static freq_t _ui_spectrumMarker()
{
    return ui_state.spec_start + ui_state.spec_step * ui_state.spec_marker;
}

/* Span listened to with 2: 100 kHz, 1.25 kHz steps */
#define SPECTRUM_LISTEN_SPAN 0
/* Listening: level change redrawn, and the shortest time between redraws */
#define SPECTRUM_LISTEN_RSSI_DB 3
#define SPECTRUM_LISTEN_DRAW_MS 1000

/**
 * Listen to the marker (2): first a 100 kHz sweep around it, then, once it
 * is complete, see _ui_spectrumListenOpen().
 */
static void _ui_spectrumListenStart()
{
    freq_t span = spectrum_spans[ui_state.spec_span];

    ui_state.spec_prev_span   = ui_state.spec_span;
    ui_state.spec_prev_centre = ui_state.spec_start + span / 2;
    ui_state.spec_span        = SPECTRUM_LISTEN_SPAN;
    ui_state.spec_listen      = true;
    ui_state.spec_listen_wait = true;
    _ui_spectrumSweep(_ui_spectrumMarker());
}

/**
 * The 100 kHz sweep is complete: the marker goes to the carrier, the
 * strongest point within half a step of the span it came from, and the
 * radio leaves the sweep to receive it in NFM with the squelch open. The
 * spectrum stays as swept, there is one receiver.
 */
static void _ui_spectrumListenOpen(bool *sync_rtx)
{
    freq_t prevStep = spectrum_spans[ui_state.spec_prev_span]
                    / SPECTRUM_POINTS;
    freq_t radius   = prevStep / 2 / ui_state.spec_step;
    if(radius > SPECTRUM_POINTS / 2)
        radius = SPECTRUM_POINTS / 2;
    ui_state.spec_marker = _ui_spectrumPeakNear(&ui_state, radius);

    rtx_spectrumStop();
    ui_state.spec_prev_rx   = state.channel.rx_frequency;
    ui_state.spec_prev_mode = state.channel.mode;
    ui_state.spec_prev_bw   = state.channel.bandwidth;
    ui_state.spec_prev_tone = state.channel.fm.rxToneEn;
    ui_state.spec_prev_sql  = state.settings.sqlLevel;

    state.channel.rx_frequency = _ui_spectrumMarker();
    state.channel.mode         = OPMODE_FM;
    state.channel.bandwidth    = BW_12_5;
    state.channel.fm.rxToneEn  = 0;
    state.settings.sqlLevel    = 0;

    ui_state.spec_listen_wait = false;
    ui_state.spec_listen_rssi = rtx_getRssi();
    *sync_rtx = true;
}

/**
 * Stop listening, putting the VFO settings back. The sweep is not resumed.
 */
static void _ui_spectrumListenStop(bool *sync_rtx)
{
    if(ui_state.spec_listen && !ui_state.spec_listen_wait)
    {
        state.channel.rx_frequency = ui_state.spec_prev_rx;
        state.channel.mode         = ui_state.spec_prev_mode;
        state.channel.bandwidth    = ui_state.spec_prev_bw;
        state.channel.fm.rxToneEn  = ui_state.spec_prev_tone;
        state.settings.sqlLevel    = ui_state.spec_prev_sql;
        *sync_rtx = true;
    }

    ui_state.spec_listen      = false;
    ui_state.spec_listen_wait = false;
}

/**
 * Back from listening (2 again): the span and range from before, with the
 * marker on the frequency listened to.
 */
static void _ui_spectrumListenBack(bool *sync_rtx)
{
    freq_t marker = _ui_spectrumMarker();

    _ui_spectrumListenStop(sync_rtx);
    ui_state.spec_span = ui_state.spec_prev_span;
    _ui_spectrumSweep(ui_state.spec_prev_centre);

    freq_t point = (marker - ui_state.spec_start + ui_state.spec_step / 2)
                 / ui_state.spec_step;
    if((marker >= ui_state.spec_start) && (point < SPECTRUM_POINTS))
        ui_state.spec_marker = point;
}

/**
 * Open the spectrum screen around the VFO frequency. TX is disabled, so
 * that the PTT selecting the marker does not transmit when the radio resumes.
 */
static void _ui_spectrumEnter(bool *sync_rtx)
{
    state.pttDisable = true;
    *sync_rtx = true;
    ui_state.spec_span = SPECTRUM_DEFAULT_SPAN;
    ui_state.spec_input = false;
    _ui_spectrumSweep(state.channel.rx_frequency);
    state.ui_screen = SPECTRUM;
}

/**
 * Leave the spectrum screen, to the VFO.
 *
 * @param tune: true to tune the VFO to the marker, keeping the TX offset.
 */
static void _ui_spectrumExit(bool tune, bool *sync_rtx)
{
    _ui_spectrumListenStop(sync_rtx);
    rtx_spectrumStop();
    if(tune)
    {
        freq_t freq   = _ui_spectrumMarker();
        int32_t shift = (int32_t)(state.channel.tx_frequency
                                - state.channel.rx_frequency);
        state.channel.rx_frequency = freq;
        state.channel.tx_frequency = freq + shift;
        *sync_rtx = true;
    }
    state.ui_screen = MAIN_VFO;
}

/**
 * Typing a centre frequency: MHz and four decimals, "___.____".
 */
static void _ui_fsm_spectrumInput(kbd_msg_t msg)
{
    if(msg.keys & KEY_ESC)
    {
        ui_state.spec_input = false;
    }
    else if(msg.keys & KEY_ENTER)
    {
        // Missing digits are zeros
        freq_t mhz = 0, frac = 0;
        for(int i = 0; i < 7; i++)
        {
            int d = (i < ui_state.spec_digits)
                  ? ui_state.spec_input_buf[i] - '0' : 0;
            if(i < 3)
                mhz = mhz * 10 + d;
            else
                frac = frac * 10 + d;
        }
        freq_t freq = mhz * 1000000 + frac * 100;
        if(_ui_freq_check_limits(freq))
            _ui_spectrumSweep(freq);
        ui_state.spec_input = false;
    }
    else if(input_isNumberPressed(msg) && ui_state.spec_digits < 7)
    {
        ui_state.spec_input_buf[ui_state.spec_digits++] =
            '0' + input_getPressedNumber(msg);
        ui_state.spec_input_buf[ui_state.spec_digits] = '\0';
        if(ui_state.spec_digits == 7)
            _ui_fsm_spectrumInput((kbd_msg_t){ .keys = KEY_ENTER });
    }
}

/**
 * Listening to the marker: the marker keys retune, 2 goes back to the sweep.
 */
static void _ui_fsm_spectrumListen(kbd_msg_t msg, bool *sync_rtx)
{
    uint8_t marker = ui_state.spec_marker;

    if(msg.keys & KEY_ESC)
    {
        _ui_spectrumExit(false, sync_rtx);
        return;
    }

    if(msg.keys & KEY_2)
    {
        _ui_spectrumListenBack(sync_rtx);
        return;
    }

    if(msg.keys & (KEY_UP | KNOB_RIGHT))
    {
        if(marker < SPECTRUM_POINTS - 1)
            marker++;
    }
    else if(msg.keys & (KEY_DOWN | KNOB_LEFT))
    {
        if(marker > 0)
            marker--;
    }
    else if(msg.keys & KEY_0)
    {
        marker = _ui_spectrumPeak(&ui_state);
    }
    else if(msg.keys & (KEY_1 | KEY_3))
    {
        marker = _ui_spectrumNextPeak(&ui_state, (msg.keys & KEY_3) ? 1 : -1);
    }

    if(marker == ui_state.spec_marker)
        return;

    ui_state.spec_marker = marker;
    if(!ui_state.spec_listen_wait)
    {
        state.channel.rx_frequency = _ui_spectrumMarker();
        *sync_rtx = true;
    }
}

static void _ui_fsm_spectrum(kbd_msg_t msg, bool *sync_rtx)
{
    if(ui_state.spec_input)
    {
        _ui_fsm_spectrumInput(msg);
        return;
    }

    if(ui_state.spec_listen)
    {
        _ui_fsm_spectrumListen(msg, sync_rtx);
        return;
    }

    if(msg.keys & KEY_ESC)
    {
        _ui_spectrumExit(false, sync_rtx);
    }
    else if(msg.keys & (KEY_UP | KNOB_RIGHT))
    {
        if(ui_state.spec_marker < SPECTRUM_POINTS - 1)
            ui_state.spec_marker++;
    }
    else if(msg.keys & (KEY_DOWN | KNOB_LEFT))
    {
        if(ui_state.spec_marker > 0)
            ui_state.spec_marker--;
    }
    else if(msg.keys & KEY_0)
    {
        ui_state.spec_marker = _ui_spectrumPeak(&ui_state);
    }
    else if(msg.keys & KEY_1)
    {
        // The next signal peak to the left
        ui_state.spec_marker = _ui_spectrumNextPeak(&ui_state, -1);
    }
    else if(msg.keys & KEY_3)
    {
        // The next signal peak to the right
        ui_state.spec_marker = _ui_spectrumNextPeak(&ui_state, +1);
    }
    else if(msg.keys & KEY_ENTER)
    {
        _ui_spectrumSweep(_ui_spectrumMarker());
    }
    else if(msg.keys & KEY_STAR)
    {
        // Zoom in around the marker
        if(ui_state.spec_span > 0)
            ui_state.spec_span--;
        _ui_spectrumSweep(_ui_spectrumMarker());
    }
    else if(msg.keys & KEY_HASH)
    {
        // Zoom out
        if(ui_state.spec_span < ARRAY_SIZE(spectrum_spans) - 1)
            ui_state.spec_span++;
        _ui_spectrumSweep(_ui_spectrumMarker());
    }
    else if(msg.keys & (KEY_F1 | KEY_F2))
    {
        // P1 / P2: the next span down or up, side by side with this one
        freq_t span = spectrum_spans[ui_state.spec_span];
        freq_t center = ui_state.spec_start + span / 2;
        if(msg.keys & KEY_F2)
            center += span;
        else if(center > span)
            center -= span;
        _ui_spectrumSweep(center);
    }
    else if(msg.keys & KEY_2)
    {
        // Zoom to 100 kHz around the marker and listen to it
        _ui_spectrumListenStart();
    }
    else if(msg.keys & KEY_5)
    {
        // Type a new centre frequency
        ui_state.spec_input = true;
        ui_state.spec_digits = 0;
        ui_state.spec_input_buf[0] = '\0';
    }
}
#endif

#ifdef CONFIG_FM_BROADCAST
/* Broadcast band and step, in Hz */
#define FMBC_LOW  87500000
#define FMBC_HIGH 108000000
#define FMBC_STEP 100000

static uint8_t fm_returnScreen; // VFO or memory screen to go back to

/**
 * Open the broadcast FM screen: the operating mode is suspended, the last
 * station plays.
 */
static void _ui_fmRadioEnter()
{
    if(ui_state.fm_freq < FMBC_LOW || ui_state.fm_freq > FMBC_HIGH)
    {
        ui_state.fm_freq = 100100000;
        ui_state.fm_volume = 10;
    }
    ui_state.fm_input = false;
    memset(&ui_state.fm_shown, 0, sizeof(ui_state.fm_shown));
    fm_returnScreen = state.ui_screen;
    rtx_broadcastStart(ui_state.fm_freq, ui_state.fm_volume);
    state.ui_screen = FM_RADIO;
}

static void _ui_fmRadioTune(freq_t freq)
{
    if(freq < FMBC_LOW)
        freq = FMBC_HIGH;
    if(freq > FMBC_HIGH)
        freq = FMBC_LOW;
    ui_state.fm_freq = freq;
    rtx_broadcastStart(freq, ui_state.fm_volume);
}

static void _ui_fsm_fmRadio(kbd_msg_t msg)
{
    // The frequency a seek arrived at
    struct rtxBroadcast bc;
    rtx_broadcastRead(&bc);
    if(bc.freq != 0)
        ui_state.fm_freq = bc.freq;

    if(ui_state.fm_input)
    {
        // Digits in tenths of MHz: 1001 is 100.1, 875 is 87.5
        int digit = (msg.keys & KBD_NUM_MASK) ? input_getPressedNumber(msg)
                                              : -1;
        if(msg.keys & KEY_ESC)
        {
            ui_state.fm_input = false;
        }
        else if(msg.keys & KEY_ENTER)
        {
            ui_state.fm_input = false;
            freq_t f = (freq_t)atoi(ui_state.fm_input_buf) * 100000;
            if(f >= FMBC_LOW && f <= FMBC_HIGH)
                _ui_fmRadioTune(f);
        }
        else if((digit >= 0) && (ui_state.fm_digits < 4))
        {
            ui_state.fm_input_buf[ui_state.fm_digits++] = '0' + digit;
            ui_state.fm_input_buf[ui_state.fm_digits] = '\0';
        }
        return;
    }

    if(msg.keys & KEY_ESC)
    {
        rtx_broadcastStop();
        state.ui_screen = fm_returnScreen;
    }
    else if(msg.keys & (KEY_UP | KNOB_RIGHT))
    {
        _ui_fmRadioTune(ui_state.fm_freq + FMBC_STEP);
    }
    else if(msg.keys & (KEY_DOWN | KNOB_LEFT))
    {
        _ui_fmRadioTune(ui_state.fm_freq - FMBC_STEP);
    }
    else if(msg.keys & KEY_F2)
    {
        rtx_broadcastSeek(1);
    }
    else if(msg.keys & KEY_F1)
    {
        rtx_broadcastSeek(-1);
    }
    else if(msg.keys & KEY_HASH)
    {
        if(ui_state.fm_volume < 15)
            ui_state.fm_volume++;
        rtx_broadcastStart(ui_state.fm_freq, ui_state.fm_volume);
    }
    else if(msg.keys & KEY_STAR)
    {
        if(ui_state.fm_volume > 0)
            ui_state.fm_volume--;
        rtx_broadcastStart(ui_state.fm_freq, ui_state.fm_volume);
    }
    else if(msg.keys & KBD_NUM_MASK)
    {
        int digit = input_getPressedNumber(msg);
        {
            ui_state.fm_input = true;
            ui_state.fm_digits = 1;
            ui_state.fm_input_buf[0] = '0' + digit;
            ui_state.fm_input_buf[1] = '\0';
        }
    }
}
#endif

#ifdef CONFIG_UI_SAVE_CHANNEL
/**
 * Whether a memory slot holds a memory: they keep their slot, so there can
 * be empty ones between them.
 */
static bool _ui_memoryUsed(int16_t index)
{
    channel_t channel;
    return (index >= 0) && (index < SAVE_MAX_CHANNELS)
           && (cps_readChannel(&channel, index) != -1);
}

/**
 * The memory next to a slot, going up (dir 1) or down (-1), past the
 * empty ones.
 *
 * @return its slot, -1 if there is none that way.
 */
static int16_t _ui_nextMemory(int16_t from, int8_t dir)
{
    for(int16_t i = from + dir; (i >= 0) && (i < SAVE_MAX_CHANNELS);
        i += dir)
    {
        if(_ui_memoryUsed(i))
            return i;
    }
    return -1;
}

/**
 * The memory at a slot or, if it is empty, the nearest one after it, else
 * before it.
 *
 * @return its slot, -1 if there are no memories.
 */
static int16_t _ui_nearestMemory(int16_t index)
{
    if(_ui_memoryUsed(index))
        return index;
    int16_t next = _ui_nextMemory(index, 1);
    return (next >= 0) ? next : _ui_nextMemory(index, -1);
}

/**
 * The memory after or before one on the memory screen: in a bank, the
 * next one of its page, round it; else the next one of all.
 *
 * @return its slot, -1 if there is none.
 */
static int16_t _ui_stepMemory(int16_t from, int8_t dir)
{
    if(!state.bank_enabled)
        return _ui_nextMemory(from, dir);

    int16_t rows = _ui_menuRows();
    int16_t first = state.bank * rows;
    int16_t pos = from - first;
    for(int16_t k = 1; k <= rows; k++)
    {
        int16_t i = first + (((pos + dir * k) % rows) + rows) % rows;
        if(_ui_memoryUsed(i))
            return i;
    }
    return -1;
}

/**
 * Memories in a bank, a page of memory slots: -1 if there is no such page.
 */
int _ui_bankMemories(uint16_t bank)
{
    uint8_t rows = _ui_menuRows();
    if(bank >= SAVE_BANKS)
        return -1;
    int count = 0;
    for(uint8_t i = 0; i < rows; i++)
        count += _ui_memoryUsed(bank * rows + i);
    return count;
}

/**
 * The first empty memory slot, the last one if all are taken.
 */
static uint16_t _ui_firstFreeMemory(void)
{
    for(uint16_t i = 0; i < SAVE_MAX_CHANNELS; i++)
    {
        if(!_ui_memoryUsed(i))
            return i;
    }
    return SAVE_MAX_CHANNELS - 1;
}

/**
 * P1 on the VFO or memory screen: the memory list, the memory in use
 * picked. ENTER loads one, ESC goes back to the screen it came from.
 */
static void _ui_openMemories(void)
{
    int16_t sel = -1;
    if(state.ui_screen == MAIN_MEM)
        sel = _ui_nearestMemory(state.channel_index);
    if(sel < 0)
        sel = _ui_nearestMemory(0);
    if(sel < 0)
        sel = 0;
    ui_state.last_main_state = state.ui_screen;
    ui_state.menu_selected = sel;
    ui_state.memories_quick = true;
    state.ui_screen = MENU_CHANNEL;
}

/**
 * Save VFO screen: UP/DOWN pick a slot, empty or not, 0-9 go to that page,
 * ENTER saves the VFO there, # twice deletes the memory, ESC or P2 go back.
 */
static void _ui_fsm_channelSave(kbd_msg_t msg)
{
    bool arm = false;

    if((msg.keys & KEY_ESC) || (msg.keys & KEY_F2))
    {
        state.ui_screen = MAIN_VFO;
    }
    else if(input_isNumberPressed(msg))
    {
        // The page's first empty slot, else its first one
        uint16_t first = input_getPressedNumber(msg) * _ui_menuRows();
        if(first < SAVE_MAX_CHANNELS)
        {
            uint16_t last = first + _ui_menuRows();
            if(last > SAVE_MAX_CHANNELS)
                last = SAVE_MAX_CHANNELS;
            ui_state.menu_selected = first;
            for(uint16_t i = first; i < last; i++)
            {
                if(!_ui_memoryUsed(i))
                {
                    ui_state.menu_selected = i;
                    break;
                }
            }
        }
    }
    else if(msg.keys & (KEY_UP | KNOB_LEFT))
    {
        if(ui_state.menu_selected > 0)
            ui_state.menu_selected--;
    }
    else if(msg.keys & (KEY_DOWN | KNOB_RIGHT))
    {
        if(ui_state.menu_selected + 1 < SAVE_MAX_CHANNELS)
            ui_state.menu_selected++;
    }
    else if(msg.keys & KEY_ENTER)
    {
        channel_t channel = state.channel;
        const char *label = _ui_modeLabel(channel.mode);
        memset(channel.name, 0, sizeof(channel.name));
        memset(channel.descr, 0, sizeof(channel.descr));
        sniprintf(channel.name, sizeof(channel.name), "%s %lu.%04lu", label,
                  (unsigned long)(channel.rx_frequency / 1000000),
                  (unsigned long)((channel.rx_frequency % 1000000) / 100));

        if(cps_writeChannel(channel, ui_state.menu_selected) == 0)
        {
            vp_beep(BEEP_FUNCTION_LATCH_ON, LONG_BEEP);
            state.ui_screen = MAIN_VFO;
        }
    }
    else if(msg.keys & KEY_HASH)
    {
        if(_ui_memoryUsed(ui_state.menu_selected))
        {
            if(ui_state.save_delete_armed)
            {
                channel_t channel;
                cps_readChannel(&channel, ui_state.menu_selected);
                cps_deleteChannel(channel, ui_state.menu_selected);
                vp_beep(BEEP_FUNCTION_LATCH_OFF, LONG_BEEP);
            }
            else
            {
                arm = true;
            }
        }
    }
    ui_state.save_delete_armed = arm;
}
#endif

#ifdef CONFIG_ACARS
/**
 * ACARS message page of the VFO and memory screens: * opens and closes it,
 * UP/DOWN go through the messages, ESC leaves it.
 *
 * @return true if the key was taken.
 */
static bool _ui_fsm_acarsPage(kbd_msg_t msg)
{
    if(state.channel.mode != OPMODE_ACARS)
        return false;

    // On a memory, 1 opens the page and 0 leaves it
    if((state.ui_screen == MAIN_MEM) && input_isNumberPressed(msg))
    {
        uint8_t page = input_getPressedNumber(msg);
        if(page <= 1)
        {
            ui_state.acars_page = (page == 1);
            ui_state.acars_sel = 0;
        }
        return true;
    }

    if(msg.keys & KEY_STAR)
    {
        ui_state.acars_page = !ui_state.acars_page;
        ui_state.acars_sel = 0;
        return true;
    }
    if(!ui_state.acars_page)
        return false;

    if(msg.keys & (KEY_UP | KNOB_RIGHT))
    {
        if(ui_state.acars_sel > 0)
            ui_state.acars_sel--;
        return true;
    }
    if(msg.keys & (KEY_DOWN | KNOB_LEFT))
    {
        if(ui_state.acars_sel + 1 < ACARS_MAX_MSGS)
            ui_state.acars_sel++;
        return true;
    }
    if(msg.keys & KEY_ESC)
    {
        ui_state.acars_page = false;
        return true;
    }
    return false;
}
#endif

#if defined(CONFIG_AIS) || defined(CONFIG_DMR_RX)
/**
 * A number on a memory with a station page: 1 the stations, 2 their radar,
 * 0 the main screen; the others do nothing.
 */
static void _ui_memStationPage(uint8_t key, bool *page, uint8_t *sel)
{
#ifdef CONFIG_QTH_GRID
    if(key > 2)
        return;
    ui_state.radar = (key == 2);
#else
    if(key > 1)
        return;
#endif
    *page = (key != 0);
    *sel = 0;
}
#endif

#ifdef CONFIG_AIS
/**
 * AIS station page of the VFO and memory screens: * opens and closes it,
 * UP/DOWN go through the stations, ENTER shows them on a radar, ESC leaves
 * it.
 *
 * @return true if the key was taken.
 */
static bool _ui_fsm_aisPage(kbd_msg_t msg)
{
    if(state.channel.mode != OPMODE_AIS)
        return false;

    // On a memory, 1 opens the station page, 2 the radar, 0 leaves them
    if((state.ui_screen == MAIN_MEM) && input_isNumberPressed(msg))
    {
        _ui_memStationPage(input_getPressedNumber(msg),
                           &ui_state.ais_page, &ui_state.ais_sel);
        return true;
    }

    if(msg.keys & KEY_STAR)
    {
        ui_state.ais_page = !ui_state.ais_page;
        ui_state.ais_sel = 0;
#ifdef CONFIG_QTH_GRID
        ui_state.radar = false;
#endif
        return true;
    }
    if(!ui_state.ais_page)
        return false;

#ifdef CONFIG_QTH_GRID
    // ENTER: radar or station; # on the radar: next range, after the
    // automatic one
    if(msg.keys & KEY_ENTER)
    {
        ui_state.radar = !ui_state.radar;
        return true;
    }
    if(ui_state.radar && (msg.keys & KEY_HASH))
    {
        ui_state.radar_range = (ui_state.radar_range + 1)
                             % (UI_RADAR_RANGES + 1);
        return true;
    }
#endif

    if(msg.keys & (KEY_UP | KNOB_RIGHT))
    {
        if(ui_state.ais_sel > 0)
            ui_state.ais_sel--;
        return true;
    }
    if(msg.keys & (KEY_DOWN | KNOB_LEFT))
    {
        if(ui_state.ais_sel + 1 < AIS_MAX_SHIPS)
            ui_state.ais_sel++;
        return true;
    }
    if(msg.keys & KEY_ESC)
    {
        ui_state.ais_page = false;
        return true;
    }
    return false;
}
#endif

#ifdef CONFIG_DMR_RX
/**
 * DMR pages of the VFO and memory screens: * goes to the next one (main,
 * reception, site, stations); on the stations page UP/DOWN go through the
 * stations heard with a position and ENTER shows them on a radar; ESC
 * leaves them.
 *
 * @return true if the key was taken.
 */
static bool _ui_fsm_dmrPage(kbd_msg_t msg)
{
    if(state.channel.mode != OPMODE_DMR)
        return false;

    // On a memory, 1 opens the reception page, 2 the site, 3 the
    // stations, 4 their radar, 0 leaves them
    if((state.ui_screen == MAIN_MEM) && input_isNumberPressed(msg))
    {
        const uint8_t key = input_getPressedNumber(msg);
#ifdef CONFIG_QTH_GRID
        const uint8_t last = DMR_PAGE_NUM; // The radar
#else
        const uint8_t last = DMR_PAGE_NUM - 1;
#endif
        if(key <= last)
        {
            ui_state.dmr_page = (key < DMR_PAGE_NUM) ? key
                                                    : DMR_PAGE_STATIONS;
#ifdef CONFIG_QTH_GRID
            ui_state.radar = (key == DMR_PAGE_NUM);
#endif
            ui_state.dmr_sel = 0;
        }
        return true;
    }

    if(msg.keys & KEY_STAR)
    {
        ui_state.dmr_page = (ui_state.dmr_page + 1) % DMR_PAGE_NUM;
        ui_state.dmr_sel = 0;
#ifdef CONFIG_QTH_GRID
        ui_state.radar = false;
#endif
        return true;
    }
    if(ui_state.dmr_page == DMR_PAGE_MAIN)
        return false;

    if((ui_state.dmr_page == DMR_PAGE_INFO)
       || (ui_state.dmr_page == DMR_PAGE_SITE))
    {
        if(msg.keys & KEY_ESC)
        {
            ui_state.dmr_page = DMR_PAGE_MAIN;
            return true;
        }
        return false;
    }

#ifdef CONFIG_QTH_GRID
    // ENTER: radar or station; # on the radar: next range, after the
    // automatic one
    if(msg.keys & KEY_ENTER)
    {
        ui_state.radar = !ui_state.radar;
        return true;
    }
    if(ui_state.radar && (msg.keys & KEY_HASH))
    {
        ui_state.radar_range = (ui_state.radar_range + 1)
                             % (UI_RADAR_RANGES + 1);
        return true;
    }
#endif

    if(msg.keys & (KEY_UP | KNOB_RIGHT))
    {
        if(ui_state.dmr_sel > 0)
            ui_state.dmr_sel--;
        return true;
    }
    if(msg.keys & (KEY_DOWN | KNOB_LEFT))
    {
        if(ui_state.dmr_sel + 1 < dmr_track_count())
            ui_state.dmr_sel++;
        return true;
    }
    if(msg.keys & KEY_ESC)
    {
        ui_state.dmr_page = DMR_PAGE_MAIN;
        return true;
    }
    return false;
}
#endif

#ifdef CONFIG_TETRA
extern uint32_t _ui_tetraGroupAt(int i);

/**
 * TETRA pages of the VFO and memory screens: * cycles them, UP/DOWN browse
 * the SDS page and ESC leaves it.
 *
 * @return true if the key was taken.
 */
/**
 * Tune the VFO to the cell picked in the site scan results, keeping the TX
 * offset. From a memory, the VFO takes that memory's channel (its mode,
 * power, bandwidth) with the new frequency.
 */
static void _ui_tetraTuneScanned(uint8_t sel, bool *sync_rtx)
{
    static struct tetraScanResult sr[TETRA_SCAN_MAX];
    int n = tetraScan_results(sr, NULL);
    if(sel >= n)
        return;

    freq_t freq = sr[sel].dlHz;
    if(!_ui_freq_check_limits(freq))
        return;

    tetraScan_cancel();
    int32_t shift = (int32_t)(state.channel.tx_frequency
                            - state.channel.rx_frequency);
    state.channel.rx_frequency = freq;
    state.channel.tx_frequency = freq + shift;
    state.vfo_channel = state.channel;
    state.ui_screen = MAIN_VFO;
    ui_state.tetra_page = TETRA_PAGE_MAIN;
    ui_state.tetra_sds_sel = 0;
    *sync_rtx = true;
    vp_announceFrequencies(state.channel.rx_frequency,
                           state.channel.tx_frequency,
                           vp_getVoiceLevelQueueFlags());
}

/**
 * Roaming on or off, kept in the settings: on, it starts from the cell
 * received, or as soon as one is (see _ui_tetraAutoRoam()).
 */
static void _ui_setTetraRoam(bool on)
{
    state.settings.tetraRoam = on ? 1 : 0;
    if(!on)
        tetraRoam_stop();
    else if(state.channel.mode == OPMODE_TETRA)
        tetraRoam_start(state.channel.rx_frequency);
    vp_beep(on ? BEEP_FUNCTION_LATCH_ON : BEEP_FUNCTION_LATCH_OFF, LONG_BEEP);
}

#ifdef CONFIG_TETRA_AFC
static void _ui_setTetraAfc(bool on)
{
    state.settings.tetraAfcOff = on ? 0 : 1;
    vp_beep(on ? BEEP_FUNCTION_LATCH_ON : BEEP_FUNCTION_LATCH_OFF, LONG_BEEP);
}
#endif

/* The call tones: kept in the settings, so on again after a power cycle */
static void _ui_setTetraTones(bool on)
{
    state.settings.tetraTonesOff = on ? 0 : 1;
    tetraSpeech_setTones(on);
    vp_beep(on ? BEEP_FUNCTION_LATCH_ON : BEEP_FUNCTION_LATCH_OFF, LONG_BEEP);
}

/**
 * The group filter being typed in Settings > TETRA, for the value column:
 * NULL when it is not being edited.
 */
const char *_ui_tetraFilterEdit(void)
{
    if((state.ui_screen != SETTINGS_TETRA) || !ui_state.edit_mode
       || ((ui_state.menu_selected != T_GROUP_FILTER)
           && (ui_state.menu_selected != T_GROUP_PRIO)))
        return NULL;
    return ui_state.tetra_filter_buf;
}

/* Uplink demodulator, burst or tracking: used from the next uplink on */
static void _ui_setTetraUlTrack(bool track)
{
    state.settings.tetraUlTrack = track ? 1 : 0;
    vp_beep(track ? BEEP_FUNCTION_LATCH_ON : BEEP_FUNCTION_LATCH_OFF,
            LONG_BEEP);
}

/* LIP messages without a position dropped: kept in the settings */
static void _ui_setTetraLipHide(bool hide)
{
    state.settings.tetraLipHide = hide ? 1 : 0;
    tetraSds_setHideLipOther(hide);
    vp_beep(hide ? BEEP_FUNCTION_LATCH_ON : BEEP_FUNCTION_LATCH_OFF,
            LONG_BEEP);
}

static void _ui_setTetraLateCalls(bool on)
{
    tetraStatus_setLateCalls(on);
    vp_beep(on ? BEEP_FUNCTION_LATCH_ON : BEEP_FUNCTION_LATCH_OFF, LONG_BEEP);
}

static void _ui_setTetraEncrypted(bool on)
{
    tetraStatus_setPlayEncrypted(on);
    vp_beep(on ? BEEP_FUNCTION_LATCH_ON : BEEP_FUNCTION_LATCH_OFF, LONG_BEEP);
}

/**
 * Roaming on in the settings: start it on the first cell received, and
 * again on a cell of another network tuned by hand. The TETRA mode stops
 * it when left.
 */
static void _ui_tetraAutoRoam(void)
{
    if(!state.settings.tetraRoam)
        return;
    struct tetraCellInfo c;
    tetraCell_get(&c);
    if(!c.valid)
        return;
    static struct tetraRoamInfo r;
    tetraRoam_get(&r);
    if((r.state == TETRA_ROAM_OFF) || (r.mcc != c.mcc) || (r.mnc != c.mnc))
        tetraRoam_start(state.channel.rx_frequency);
}

/**
 * The roaming tuned another cell: the VFO takes its frequency, keeping the
 * TX offset, from a memory too.
 */
static void _ui_tetraFollowRoaming(bool *sync_rtx)
{
    uint32_t hz;
    uint32_t moves = tetraRoam_moves(&hz);
    if(moves == ui_state.tetra_roam_seen)
        return;
    ui_state.tetra_roam_seen = moves;
    if((hz == 0) || (hz == state.channel.rx_frequency)
       || !_ui_freq_check_limits(hz))
        return;

    int32_t shift = (int32_t)(state.channel.tx_frequency
                            - state.channel.rx_frequency);
    state.channel.rx_frequency = hz;
    state.channel.tx_frequency = hz + shift;
    state.vfo_channel = state.channel;
    if(state.ui_screen == MAIN_MEM)
        state.ui_screen = MAIN_VFO;
    if(ui_state.last_main_state == MAIN_MEM)
        ui_state.last_main_state = MAIN_VFO;
    *sync_rtx = true;
    redraw_needed = true;
    vp_announceFrequencies(state.channel.rx_frequency,
                           state.channel.tx_frequency,
                           vp_getVoiceLevelQueueFlags());
}

static bool _ui_fsm_tetraPages(kbd_msg_t msg, bool *sync_rtx)
{
    if(state.channel.mode != OPMODE_TETRA)
        return false;

    if(msg.keys & KEY_STAR)
    {
        // Next TETRA page: main, cell, SDS, groups, radios, calls,
        // diagnostics, neighbours, symbols, map
        ui_state.tetra_page = (ui_state.tetra_page + 1) % TETRA_PAGE_NUM;
        ui_state.tetra_sds_sel = 0;
        return true;
    }

    // On a page, or anywhere on a memory, a number goes straight to that
    // page, 0 the main one; on the main page of the VFO numbers still type
    // a frequency
    if(((ui_state.tetra_page != TETRA_PAGE_MAIN)
        || (state.ui_screen == MAIN_MEM)) && input_isNumberPressed(msg))
    {
        uint8_t page = input_getPressedNumber(msg);
        if(page < TETRA_PAGE_NUM)
        {
            ui_state.tetra_page = page;
            ui_state.tetra_sds_sel = 0;
        }
        return true;
    }

    // Groups page: ENTER selects the group picked, or takes it back (only
    // the groups selected are played); # excludes it, or takes it back
    if((ui_state.tetra_page == TETRA_PAGE_GROUPS) && (msg.keys & KEY_ENTER))
    {
        uint32_t gssi = _ui_tetraGroupAt(ui_state.tetra_sds_sel);
        if(gssi != 0)
            vp_beep(tetraStatus_toggleSelected(gssi) ? BEEP_FUNCTION_LATCH_ON
                                                     : BEEP_FUNCTION_LATCH_OFF,
                    LONG_BEEP);
        return true;
    }
    if((ui_state.tetra_page == TETRA_PAGE_GROUPS) && (msg.keys & KEY_HASH))
    {
        uint32_t gssi = _ui_tetraGroupAt(ui_state.tetra_sds_sel);
        if(gssi != 0)
            vp_beep(tetraStatus_toggleExcluded(gssi) ? BEEP_FUNCTION_LATCH_ON
                                                     : BEEP_FUNCTION_LATCH_OFF,
                    LONG_BEEP);
        return true;
    }

    // Calls page: # plays the calls whose set-up was not heard, or no
    // longer (off by default: end-to-end encrypted ones would play as noise)
    if((ui_state.tetra_page == TETRA_PAGE_CALLS) && (msg.keys & KEY_HASH))
    {
        const bool on = !tetraStatus_lateCalls();
        tetraStatus_setLateCalls(on);
        vp_beep(on ? BEEP_FUNCTION_LATCH_ON : BEEP_FUNCTION_LATCH_OFF,
                LONG_BEEP);
        return true;
    }

    // Cell page: ENTER listens to the cell's uplink, or the downlink again
    if((ui_state.tetra_page == TETRA_PAGE_CELL) && (msg.keys & KEY_ENTER))
    {
        tetraStatus_setUplink(!tetraStatus_uplinkWanted());
        return true;
    }

    // Neighbours page: # scans the serving cell and the neighbours, on its
    // release; held, it starts or stops the roaming. ESC stops the scan,
    // then goes back to the cells announced
    if(ui_state.tetra_page == TETRA_PAGE_NEIGHBOURS)
    {
        if((msg.keys & KEY_HASH) && msg.long_press)
        {
            // The setting too: kept across modes and power cycles
            ui_state.tetra_hash_held = false;
            _ui_setTetraRoam(!state.settings.tetraRoam);
            return true;
        }
        if(msg.keys & KEY_HASH)
        {
            ui_state.tetra_hash_held = true;
            return true;
        }
        if((msg.keys == 0) && ui_state.tetra_hash_held)
        {
            ui_state.tetra_hash_held = false;
            tetraScan_start();
            return true;
        }
        if((msg.keys & KEY_ESC) && tetraScan_running())
        {
            tetraScan_cancel();
            return true;
        }
        if((msg.keys & KEY_ESC) && tetraScan_count() > 0)
        {
            tetraScan_reset();
            return true;
        }
        if(tetraScan_count() > 0)
        {
            int n = tetraScan_count();
            if(msg.keys & (KEY_UP | KNOB_RIGHT))
            {
                if(ui_state.tetra_sds_sel > 0)
                    ui_state.tetra_sds_sel--;
                return true;
            }
            if(msg.keys & (KEY_DOWN | KNOB_LEFT))
            {
                if(ui_state.tetra_sds_sel + 1 < n)
                    ui_state.tetra_sds_sel++;
                return true;
            }
            if(msg.keys & KEY_ENTER)
            {
                _ui_tetraTuneScanned(ui_state.tetra_sds_sel, sync_rtx);
                return true;
            }
        }
    }

#ifdef CONFIG_QTH_GRID
    // Map page: # steps the radar's range, the automatic one first
    if((ui_state.tetra_page == TETRA_PAGE_MAP) && (msg.keys & KEY_HASH))
    {
        ui_state.radar_range = (ui_state.radar_range + 1)
                             % (UI_RADAR_RANGES + 1);
        return true;
    }
#endif

    // List pages: SDS, groups, radios, calls, and the map's radios
    uint8_t entries;
    switch(ui_state.tetra_page)
    {
        case TETRA_PAGE_SDS:
            entries = TETRA_SDS_MAX;
            break;
        case TETRA_PAGE_GROUPS:
            entries = TETRA_HEARD_GROUPS;
            break;
        case TETRA_PAGE_RADIOS:
            entries = TETRA_HEARD_RADIOS;
            break;
        case TETRA_PAGE_CALLS:
            entries = TETRA_HEARD_CALLS;
            break;
        case TETRA_PAGE_MAP:
            entries = TETRA_HEARD_RADIOS;
            break;
        default:
            return false;
    }

    // The pages bring the picked entry back within the list
    if(msg.keys & (KEY_UP | KNOB_RIGHT))
    {
        if(ui_state.tetra_sds_sel > 0)
            ui_state.tetra_sds_sel--;
        return true;
    }
    if(msg.keys & (KEY_DOWN | KNOB_LEFT))
    {
        if(ui_state.tetra_sds_sel + 1 < entries)
            ui_state.tetra_sds_sel++;
        return true;
    }
    if(msg.keys & KEY_ESC)
    {
        ui_state.tetra_page = TETRA_PAGE_MAIN;
        return true;
    }
    return false;
}
#endif

static void _ui_fsm_menuMacro(kbd_msg_t msg, bool *sync_rtx)
{
    // If there is no keyboard left and right select the menu entry to edit
#if defined(CONFIG_UI_NO_KEYBOARD)
    if (msg.keys & KNOB_LEFT)
    {
        ui_state.macro_menu_selected--;
        ui_state.macro_menu_selected += 9;
        ui_state.macro_menu_selected %= 9;
    }
    if (msg.keys & KNOB_RIGHT)
    {
        ui_state.macro_menu_selected++;
        ui_state.macro_menu_selected %= 9;
    }
    if ((msg.keys & KEY_ENTER) && !msg.long_press)
        ui_state.input_number = ui_state.macro_menu_selected + 1;
    else
        ui_state.input_number = 0;
#else // CONFIG_UI_NO_KEYBOARD
    ui_state.input_number = input_getPressedNumber(msg);
#endif // CONFIG_UI_NO_KEYBOARD
    // CTCSS Encode/Decode Selection
    enum vpQueueFlags queueFlags = vp_getVoiceLevelQueueFlags();

#ifdef CONFIG_TETRA
    // TETRA: 1 to 4 turn the options of Settings > TETRA on or off
    if(state.channel.mode == OPMODE_TETRA)
    {
        switch(ui_state.input_number)
        {
            case 1:
                _ui_setTetraRoam(!state.settings.tetraRoam);
                break;
            case 2:
                _ui_setTetraTones(!tetraSpeech_tones());
                break;
            case 3:
                _ui_setTetraLateCalls(!tetraStatus_lateCalls());
                break;
            case 4:
                _ui_setTetraEncrypted(!tetraStatus_playEncrypted());
                break;
            default:
                break;
        }
    }
#endif

    switch(ui_state.input_number)
    {
        case 1:
            if(state.channel.mode == OPMODE_FM)
            {
                _ui_handleToneSelectScroll(true);
                *sync_rtx                 = true;
                vp_announceCTCSS(
                    state.channel.fm.rxToneEn, state.channel.fm.rxTone,
                    state.channel.fm.txToneEn, state.channel.fm.txTone,
                    queueFlags | vpqIncludeDescriptions);
            }
            break;
        case 2:
            if (state.channel.mode == OPMODE_FM)
            {
                if (state.channel.fm.txTone == 0)
                {
                    state.channel.fm.txTone = CTCSS_FREQ_NUM-1;
                }
                else
                {
                    state.channel.fm.txTone--;
                }

                state.channel.fm.txTone %= CTCSS_FREQ_NUM;
                state.channel.fm.rxTone = state.channel.fm.txTone;
                *sync_rtx = true;
                vp_announceCTCSS(state.channel.fm.rxToneEn,
                                 state.channel.fm.rxTone,
                                 state.channel.fm.txToneEn,
                                 state.channel.fm.txTone,
                                 queueFlags);
            }
            break;

        case 3:
            if(state.channel.mode == OPMODE_FM)
            {
                state.channel.fm.txTone++;
                state.channel.fm.txTone %= CTCSS_FREQ_NUM;
                state.channel.fm.rxTone = state.channel.fm.txTone;
                *sync_rtx = true;
                vp_announceCTCSS(state.channel.fm.rxToneEn,
                                 state.channel.fm.rxTone,
                                 state.channel.fm.txToneEn,
                                 state.channel.fm.txTone,
                                 queueFlags |vpqIncludeDescriptions);
            }
            break;
        case 4:
            if(state.channel.mode == OPMODE_FM)
            {
                state.channel.bandwidth++;
                state.channel.bandwidth %= 2;
                *sync_rtx = true;
                vp_announceBandwidth(state.channel.bandwidth, queueFlags);
            }
            break;
        case 5:
            // Cycle through radio modes: FM, M17, TETRA, DMR, NXDN, AM,
            // ACARS, AIS, each one only if built in
            {
                static const uint8_t modes[] = {
                    OPMODE_FM,
                    #ifdef CONFIG_M17
                    OPMODE_M17,
                    #endif
                    #ifdef CONFIG_TETRA
                    OPMODE_TETRA,
                    #endif
                    #ifdef CONFIG_DMR_RX
                    OPMODE_DMR,
                    #endif
                    #ifdef CONFIG_NXDN
                    OPMODE_NXDN,
                    #endif
                    #ifdef CONFIG_AM
                    OPMODE_AM,
                    #endif
                    #ifdef CONFIG_ACARS
                    OPMODE_ACARS,
                    #endif
                    #ifdef CONFIG_AIS
                    OPMODE_AIS,
                    #endif
                };
                size_t next = 0; // Invalid states go back to FM
                for(size_t i = 0; i < sizeof(modes); i++)
                {
                    if(modes[i] == state.channel.mode)
                        next = (i + 1) % sizeof(modes);
                }
                state.channel.mode = modes[next];
            }
            *sync_rtx = true;
            vp_announceRadioMode(state.channel.mode, queueFlags);
            break;
        case 6:

            switch(state.channel.power)
            {
                case 1000:
                    state.channel.power = 2500;
                    break;

                case 2500:
                    state.channel.power = 5000;
                    break;

                default:
                    state.channel.power = 1000;
            }

            *sync_rtx = true;
            vp_announcePower(state.channel.power, queueFlags);
            break;
#if defined(CONFIG_UI_MACRO_STEP)
        case 7:
            // Previous frequency step
            state.step_index += n_freq_steps - 1;
            state.step_index %= n_freq_steps;
            break;
        case 8:
            // Next frequency step
            state.step_index++;
            state.step_index %= n_freq_steps;
            break;
#elif defined(CONFIG_SCREEN_BRIGHTNESS)
        case 7:
            _ui_changeBrightness(-5);
            vp_announceSettingsInt(&currentLanguage->brightness, queueFlags,
                                   *state_brightness());
            break;
        case 8:
            _ui_changeBrightness(+5);
            vp_announceSettingsInt(&currentLanguage->brightness, queueFlags,
                                   *state_brightness());
            break;
#endif
        case 9:
            if (!ui_state.input_locked)
                ui_state.input_locked = true;
            else
                ui_state.input_locked = false;
            break;
    }

#ifdef CONFIG_SPECTRUM
    // Spectrum around the VFO frequency
    if((msg.keys & KEY_0) && (state.ui_screen == MAIN_VFO))
        _ui_spectrumEnter(sync_rtx);
#endif

#ifdef CONFIG_FM_BROADCAST
    // Broadcast FM radio
    if((msg.keys & KEY_HASH) && (state.ui_screen == MAIN_VFO
                                 || state.ui_screen == MAIN_MEM))
        _ui_fmRadioEnter();
#endif

#if defined(CONFIG_DISPLAY_THEME) && !defined(CONFIG_UI_NO_KEYBOARD)
    // Screen theme: normal, night, green, amber, sun
    if((msg.keys & KEY_ENTER) && !msg.long_press)
        _ui_nextTheme(+1);
#endif

#ifdef CONFIG_UI_FLASHLIGHT
    // Flashlight on and off
    if(msg.keys & KEY_STAR)
    {
        static bool light;
        light = !light;
        if(light)
            platform_ledOn(WHITE);
        else
            platform_ledOff(WHITE);
    }
#endif

#if defined(PLATFORM_TTWRPLUS)
    if(msg.keys & KEY_VOLDOWN)
#else
    if(msg.keys & KEY_LEFT || msg.keys & KEY_DOWN || msg.keys & KNOB_LEFT)
#endif // PLATFORM_TTWRPLUS
    {
#ifdef CONFIG_KNOB_ABSOLUTE // If the radio has an absolute position knob
        state.settings.sqlLevel = platform_getChSelector() - 1;
        if(state.settings.sqlLevel > SLEVEL_MAX)
            state.settings.sqlLevel = SLEVEL_MAX;
#endif // CONFIG_KNOB_ABSOLUTE
        if(state.settings.sqlLevel > 0)
        {
            state.settings.sqlLevel -= 1;
            *sync_rtx = true;
            vp_announceSquelch(state.settings.sqlLevel, queueFlags);
        }
    }

#if defined(PLATFORM_TTWRPLUS)
    else if(msg.keys & KEY_VOLUP)
#else
    else if(msg.keys & KEY_RIGHT || msg.keys & KEY_UP || msg.keys & KNOB_RIGHT)
#endif // PLATFORM_TTWRPLUS
    {
#ifdef CONFIG_KNOB_ABSOLUTE
        state.settings.sqlLevel = platform_getChSelector() - 1;
        if(state.settings.sqlLevel > SLEVEL_MAX)
            state.settings.sqlLevel = SLEVEL_MAX;
#endif
        // Levels saved by older versions went up to 15
        if(state.settings.sqlLevel > SLEVEL_MAX)
            state.settings.sqlLevel = SLEVEL_MAX;

        if(state.settings.sqlLevel < SLEVEL_MAX)
        {
            state.settings.sqlLevel += 1;
            *sync_rtx = true;
            vp_announceSquelch(state.settings.sqlLevel, queueFlags);
        }
    }
}

static void _ui_menuUp(uint8_t menu_entries)
{
    if(ui_state.menu_selected > 0)
        ui_state.menu_selected -= 1;
    else
        ui_state.menu_selected = menu_entries - 1;
    vp_playMenuBeepIfNeeded(ui_state.menu_selected==0);
}

static void _ui_menuDown(uint8_t menu_entries)
{
    if(ui_state.menu_selected < menu_entries - 1)
        ui_state.menu_selected += 1;
    else
        ui_state.menu_selected = 0;
    vp_playMenuBeepIfNeeded(ui_state.menu_selected==0);
}

static void _ui_menuBack(uint8_t prev_state)
{
    if(ui_state.edit_mode)
    {
        ui_state.edit_mode = false;
    }
    else
    {
        // Return to previous menu
        state.ui_screen = prev_state;
        // Reset menu selection
        ui_state.menu_selected = 0;
        vp_playMenuBeepIfNeeded(true);
    }
}

void _ui_textInputReset(char *buf, size_t bufSize)
{
    ui_state.input_number = 0;
    ui_state.input_position = 0;
    ui_state.input_set = 0;
    ui_state.last_keypress = 0;
    memset(buf, 0, bufSize);
    buf[0] = '_';
}

void _ui_textInputKeypad(char *buf, uint16_t max_len, kbd_msg_t msg,
                         bool callsign)
{
    long long now = getTick();
    // Get currently pressed number key
    uint8_t num_key = input_getPressedChar(msg);

    bool key_timeout = ((now - ui_state.last_keypress) >= input_longPressTimeout);
    bool same_key = ui_state.input_number == num_key;
    // Get number of symbols related to currently pressed key
    uint8_t num_symbols = 0;
    if(callsign)
    {
        num_symbols = strlen(symbols_ITU_T_E161_callsign[num_key]);
        if(num_symbols == 0)
            return;
    }
    else
        num_symbols = strlen(symbols_ITU_T_E161[num_key]);

    // Return if max length is reached or finished editing last character
    if((ui_state.input_position >= max_len) || ((ui_state.input_position == (max_len-1)) && (key_timeout || !same_key)))
        return;

    // Skip keypad logic for first keypress
    if(ui_state.last_keypress != 0)
    {
        // Same key pressed and timeout not expired: cycle over chars of current key
        if(same_key && !key_timeout)
        {
            ui_state.input_set = (ui_state.input_set + 1) % num_symbols;
        }
        // Different key pressed: save current char and change key
        else
        {
            ui_state.input_position += 1;
            ui_state.input_set = 0;
        }
    }
    // Show current character on buffer
    if(callsign)
        buf[ui_state.input_position] = symbols_ITU_T_E161_callsign[num_key][ui_state.input_set];
    else
    {
        buf[ui_state.input_position] = symbols_ITU_T_E161[num_key][ui_state.input_set];
    }
    // Announce the character
    vp_announceInputChar(buf[ui_state.input_position]);
    // Update reference values
    ui_state.input_number = num_key;
    ui_state.last_keypress = now;
}

void _ui_textInputConfirm(char *buf)
{
    buf[ui_state.input_position + 1] = '\0';
}

void _ui_textInputDel(char *buf)
{
    // announce the char about to be backspaced.
    // Note this assumes editing callsign.
    // If we edit a different buffer which allows the underline char, we may
    // not want to exclude it, but when editing callsign, we do not want to say
    // underline since it means the field is empty.
    if(buf[ui_state.input_position]
    && buf[ui_state.input_position]!='_')
        vp_announceInputChar(buf[ui_state.input_position]);

    buf[ui_state.input_position] = '\0';
    // Move back input cursor
    if(ui_state.input_position > 0)
    {
        ui_state.input_position--;
    // If we deleted the initial character, reset starting condition
    }
    else
        ui_state.last_keypress = 0;
    ui_state.input_set = 0;
}

static void _ui_numberInputKeypad(uint32_t *num, kbd_msg_t msg)
{
    long long now = getTick();

#ifdef CONFIG_UI_NO_KEYBOARD
    // If knob is turned, increment or Decrement
    if (msg.keys & KNOB_LEFT)
    {
        *num = *num + 1;
        if (*num % 10 == 0)
            *num = *num - 10;
    }

    if (msg.keys & KNOB_RIGHT)
    {
        if (*num == 0)
            *num = 9;
        else
        {
            *num = *num - 1;
            if (*num % 10 == 9)
                *num = *num + 10;
        }
    }

    // If enter is pressed, advance to the next digit
    if (msg.keys & KEY_ENTER)
    {
        uint32_t tmp = 0;
        if (!__builtin_mul_overflow(*num, 10, &tmp))
            *num = tmp;
    }

    // Announce the character
    vp_announceInputChar('0' + *num % 10);

    // Update reference values
    ui_state.input_number = *num % 10;
#else
    // Get currently pressed number key
    uint8_t num_key = input_getPressedNumber(msg);

    uint32_t tmp = 0;

    // Add a another digit onto the offset only if
    // it won't cause an overflow
    if (__builtin_mul_overflow(*num, 10, &tmp) ||
        __builtin_add_overflow(tmp, num_key, &tmp))
        return;

    *num = tmp;

    // Announce the character
    vp_announceInputChar('0' + num_key);

    // Update reference values
    ui_state.input_number = num_key;
#endif

    ui_state.last_keypress = now;
}

static void _ui_numberInputDel(uint32_t *num)
{
    // announce the digit about to be backspaced.
    vp_announceInputChar('0' + *num % 10);

    // Move back input cursor
    if(ui_state.input_position > 0)
        ui_state.input_position--;
    else
        ui_state.last_keypress = 0;

    ui_state.input_set = 0;
}

#ifdef CONFIG_DMR_TX
/**
 * DMR settings screen. ENTER edits the entry picked: the DMR ID and the
 * talkgroup are typed with the digits, UP deletes the last one, ENTER
 * applies a number that is not 0; the others change with UP/DOWN and
 * ENTER keeps them. ESC leaves an entry, then the screen.
 */
static void _ui_fsm_dmrSettings(kbd_msg_t msg)
{
    dmrSettings_t *dmr = &state.dmr_settings;
    bool numeric = (ui_state.menu_selected == DMR_S_ID)
                   || (ui_state.menu_selected == DMR_S_DST);

    if(!ui_state.edit_mode)
    {
        if(msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
            _ui_menuUp(settings_dmr_num);
        else if(msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
            _ui_menuDown(settings_dmr_num);
        else if(msg.keys & KEY_ENTER)
        {
            ui_state.edit_mode = true;
            ui_state.new_dmr_number = 0;
        }
        else if(msg.keys & KEY_ESC)
            _ui_menuBack(MENU_SETTINGS);
        return;
    }

    if(msg.keys & KEY_ESC)
    {
        ui_state.edit_mode = false;
        return;
    }

    if(numeric)
    {
        if(input_isNumberPressed(msg))
        {
            uint32_t n = ui_state.new_dmr_number * 10
                       + input_getPressedNumber(msg);
            if(n <= DMR_ID_MAX)
                ui_state.new_dmr_number = n;
        }
        else if(msg.keys & (KEY_UP | KEY_LEFT | KNOB_LEFT))
            ui_state.new_dmr_number /= 10;
        else if((msg.keys & KEY_ENTER) && (ui_state.new_dmr_number > 0))
        {
            if(ui_state.menu_selected == DMR_S_ID)
                dmr->id = ui_state.new_dmr_number;
            else
                dmr->tg = ui_state.new_dmr_number;
            ui_state.edit_mode = false;
        }
        return;
    }

    bool up = msg.keys & (KEY_UP | KEY_RIGHT | KNOB_RIGHT);
    bool down = msg.keys & (KEY_DOWN | KEY_LEFT | KNOB_LEFT);
    if(msg.keys & KEY_ENTER)
    {
        ui_state.edit_mode = false;
    }
    else if(up || down)
    {
        switch(ui_state.menu_selected)
        {
            case DMR_S_CALL:
                dmr->private_call = !dmr->private_call;
                break;
            case DMR_S_CC:
                dmr->cc = (dmr->cc + (up ? 1 : 15)) % 16;
                break;
            case DMR_S_SLOT:
                dmr->slot = (dmr->slot == 1) ? 2 : 1;
                break;
            case DMR_S_POLARITY:
                dmr->tx_invert = !dmr->tx_invert;
                break;
            default:
                break;
        }
    }
}
#endif

void ui_init()
{
    last_event_tick = getTick();
    redraw_needed = true;
    _ui_calculateLayout(&layout);
    layout_ready = true;
    // Initialize struct ui_state to all zeroes
    // This syntax is called compound literal
    // https://stackoverflow.com/questions/6891720/initialize-reset-struct-to-zero-null
    ui_state = (const struct ui_state_t){ 0 };
#ifdef CONFIG_TETRA
    tetraSpeech_setTones(!state.settings.tetraTonesOff);
    tetraSds_setHideLipOther(state.settings.tetraLipHide);
    tetraStatus_setGroupFilter(state.tetra_filter);
    tetraStatus_setGroupPriority(state.tetra_prio);
#endif
#ifdef CONFIG_BOOT_PIN
    // A power-on code set: it is asked before anything else
    if(state.boot_locked)
        state.ui_screen = BOOT_PIN;
#endif
}

void ui_drawSplashScreen()
{
    gfx_clearScreen();

    #if CONFIG_SCREEN_HEIGHT > 64
    static const point_t    logo_orig = {0, (CONFIG_SCREEN_HEIGHT / 2) - 6};
    static const point_t    call_orig = {0, CONFIG_SCREEN_HEIGHT - 8};
    static const fontSize_t logo_font = FONT_SIZE_12PT;
    static const fontSize_t call_font = FONT_SIZE_8PT;
    #else
    static const point_t    logo_orig = {0, 19};
    static const point_t    call_orig = {0, CONFIG_SCREEN_HEIGHT - 8};
    static const fontSize_t logo_font = FONT_SIZE_8PT;
    static const fontSize_t call_font = FONT_SIZE_6PT;
    #endif

    gfx_print(logo_orig, logo_font, TEXT_ALIGN_CENTER, yellow_fab413, "O P N\nR T X");
    gfx_print(call_orig, call_font, TEXT_ALIGN_CENTER, color_white, state.settings.callsign);

    vp_announceSplashScreen();
}

void ui_saveState()
{
    last_state = state;
}

#ifdef CONFIG_GPS
static uint16_t priorGPSSpeed = 0;
static int16_t  priorGPSAltitude = 0;
static int16_t  priorGPSDirection = 500; // impossible value init.
static uint8_t  priorGPSFixQuality= 0;
static uint8_t  priorGPSFixType = 0;
static uint8_t  priorSatellitesInView = 0;
static uint32_t vpGPSLastUpdate = 0;

static enum vpGPSInfoFlags GetGPSDirectionOrSpeedChanged()
{
    if (!state.settings.gps_enabled)
        return vpGPSNone;

    uint32_t now = getTick();
    if (now - vpGPSLastUpdate < 8000)
        return vpGPSNone;

    enum vpGPSInfoFlags whatChanged = vpGPSNone;

    if (state.gps_data.fix_quality != priorGPSFixQuality)
    {
        whatChanged |= vpGPSFixQuality;
        priorGPSFixQuality= state.gps_data.fix_quality;
    }

    if (state.gps_data.fix_type != priorGPSFixType)
    {
        whatChanged |= vpGPSFixType;
        priorGPSFixType = state.gps_data.fix_type;
    }

    if (state.gps_data.speed != priorGPSSpeed)
    {
        whatChanged |= vpGPSSpeed;
        priorGPSSpeed = state.gps_data.speed;
    }

    if (state.gps_data.altitude != priorGPSAltitude)
    {
        whatChanged |= vpGPSAltitude;
        priorGPSAltitude = state.gps_data.altitude;
    }

    if (state.gps_data.tmg_true != priorGPSDirection)
    {
        whatChanged |= vpGPSDirection;
        priorGPSDirection = state.gps_data.tmg_true;
    }

    if (state.gps_data.satellites_in_view != priorSatellitesInView)
    {
        whatChanged |= vpGPSSatCount;
        priorSatellitesInView = state.gps_data.satellites_in_view;
    }

    if (whatChanged)
        vpGPSLastUpdate=now;

    return whatChanged;
}
#endif // CONFIG_GPS

#ifdef CONFIG_BOOT_PIN
/* Wrong codes in a row before a wait, and the wait */
#define PIN_TRIES 3
#define PIN_WAIT_MS 30000

static uint16_t _ui_pinValue(void)
{
    return (uint16_t)atoi(ui_state.pin_buf);
}

static void _ui_pinClear(void)
{
    memset(ui_state.pin_buf, 0, sizeof(ui_state.pin_buf));
    ui_state.pin_len = 0;
}

/**
 * The digits of a code being typed: a number adds one, up to 4, UP or DOWN
 * deletes the last one.
 *
 * @return true if the key was one of those.
 */
static bool _ui_pinType(kbd_msg_t msg)
{
    if(input_isNumberPressed(msg) && !msg.long_press)
    {
        if(ui_state.pin_len < 4)
        {
            ui_state.pin_buf[ui_state.pin_len++] =
                (char)('0' + input_getPressedNumber(msg));
            ui_state.pin_buf[ui_state.pin_len] = '\0';
        }
        return true;
    }
    if(msg.keys & (KEY_UP | KEY_DOWN))
    {
        if(ui_state.pin_len > 0)
            ui_state.pin_buf[--ui_state.pin_len] = '\0';
        return true;
    }
    return false;
}

/**
 * Power-on code screen: the 4 digits, checked on the last one. The right
 * code lets the radio start; after three wrong ones the keys wait 30 s.
 * The wipe code, BOOT_PIN_WIPE, erases everything stored and restarts.
 */
static void _ui_fsm_bootPin(kbd_msg_t msg, bool *sync_rtx)
{
    if(msg.keys == 0 || getTick() < ui_state.pin_wait_until)
        return;

    if(msg.keys & KEY_ESC)
    {
        _ui_pinClear();
        ui_state.pin_wrong = false;
        return;
    }
    if(!_ui_pinType(msg))
        return;
    // A new code being typed: the wrong one is forgotten
    if(ui_state.pin_len > 0)
        ui_state.pin_wrong = false;
    if(ui_state.pin_len < 4)
        return;

    if(_ui_pinValue() == state.boot_pin)
    {
        _ui_pinClear();
        ui_state.pin_fails = 0;
        ui_state.pin_wrong = false;
        state.boot_locked = false;
        state.ui_screen = MAIN_VFO;
        *sync_rtx = true;
        vp_beep(BEEP_FUNCTION_LATCH_ON, LONG_BEEP);
        return;
    }

    // The wipe code: everything stored erased, then a fresh start
    if(_ui_pinValue() == BOOT_PIN_WIPE)
    {
        _ui_pinClear();
        nvm_eraseStorage();
        platform_terminate();
    }

    _ui_pinClear();
    ui_state.pin_wrong = true;
    vp_beep(BEEP_FUNCTION_LATCH_OFF, LONG_BEEP);
    if(++ui_state.pin_fails >= PIN_TRIES)
    {
        ui_state.pin_fails = 0;
        ui_state.pin_wait_until = getTick() + PIN_WAIT_MS;
    }
}

/**
 * The code being typed in Settings > Radio > Boot PIN, for the value
 * column: NULL when it is not being edited.
 */
const char *_ui_bootPinEdit(void)
{
    if((state.ui_screen != SETTINGS_RADIO) || !ui_state.edit_mode
       || (ui_state.menu_selected != R_BOOT_PIN))
        return NULL;
    return ui_state.pin_buf;
}

/**
 * The power-on code screen, for the drawing: digits typed, whether the
 * last code was wrong, seconds left of the wait.
 */
void _ui_bootPinState(uint8_t *len, bool *wrong, int *waitS)
{
    long long left = ui_state.pin_wait_until - getTick();
    *len = ui_state.pin_len;
    *wrong = ui_state.pin_wrong;
    *waitS = (left > 0) ? (int)((left + 999) / 1000) : 0;
}
#endif

#ifdef CONFIG_QTH_GRID
/**
 * A Maidenhead locator typed: 4 or 6 characters, field letters A-R, square
 * digits, subsquare letters A-X, written as "IL18ul". Empty is none.
 *
 * @return true if it is one, put in that form in grid.
 */
static bool _ui_locatorCheck(char *grid)
{
    size_t len = strlen(grid);
    if(len == 0)
        return true;
    if(len != 4 && len != 6)
        return false;
    for(size_t i = 0; i < len; i++)
    {
        char c = grid[i];
        if(i == 2 || i == 3)
        {
            if(c < '0' || c > '9')
                return false;
            continue;
        }
        c |= 0x20;
        if(c < 'a' || c > ((i < 2) ? 'r' : 'x'))
            return false;
        grid[i] = (i < 2) ? (char)(c - 0x20) : c;
    }
    return true;
}
#endif

void ui_updateFSM(bool *sync_rtx)
{
#ifdef CONFIG_SPECTRUM
    // PTT on the spectrum screen tunes the VFO to the marker. TX stays
    // disabled until the next key on the VFO screen.
    if((state.ui_screen == SPECTRUM) && platform_getPttStatus())
    {
        _ui_spectrumExit(true, sync_rtx);
        redraw_needed = true;
        return;
    }

    // The 100 kHz sweep asked by 2 is complete: listen to the marker
    if((state.ui_screen == SPECTRUM) && ui_state.spec_listen_wait
       && (ui_state.spec_sweeps > 0))
    {
        _ui_spectrumListenOpen(sync_rtx);
        redraw_needed = true;
    }
#endif

    // Check for events
    if(evQueue_wrPos == evQueue_rdPos) return;

    // Pop an event from the queue
    uint8_t newTail = (evQueue_rdPos + 1) % MAX_NUM_EVENTS;
    event_t event   = evQueue[evQueue_rdPos];
    evQueue_rdPos   = newTail;

    // There is some event to process, we need an UI redraw.
    // UI redraw request is cancelled if we're in standby mode.
    redraw_needed = true;
    if(standby) redraw_needed = false;

#ifdef CONFIG_BOOT_PIN
    // The power-on code first: no macro menu, no low battery screen, no
    // other screen until it is given
    if(state.ui_screen == BOOT_PIN)
    {
        if(event.type == EVENT_KBD)
        {
            kbd_msg_t msg;
            msg.value = event.payload;
            _ui_fsm_bootPin(msg, sync_rtx);
        }
        return;
    }
#endif

    // Check if battery has enough charge to operate.
    // Check is skipped if there is an ongoing transmission, since the voltage
    // drop caused by the RF PA power absorption causes spurious triggers of
    // the low battery alert.
    bool txOngoing = platform_getPttStatus();
#if !defined(PLATFORM_TTWRPLUS)
    if ((!state.emergency) && (!txOngoing) && (state.charge <= 0))
    {
#ifdef CONFIG_MESSAGES
        /* Leaving compose for the low-battery screen must release the compose
         * draft, keeping it allocated only while ui_screen == MESSAGES_COMPOSE. */
        if (state.ui_screen == MESSAGES_COMPOSE)
            _ui_endCompose(&ui_state);
#endif
        state.ui_screen = LOW_BAT;
        if(event.type == EVENT_KBD && event.payload)
        {
            state.ui_screen = MAIN_VFO;
            state.emergency = true;
        }
        return;
    }
#endif // PLATFORM_TTWRPLUS

    // Unlatch and exit from macro menu on PTT press
    if(macro_latched && txOngoing)
    {
        macro_latched = false;
        macro_menu = false;
    }

    long long now = getTick();
    // Process pressed keys
    if(event.type == EVENT_KBD)
    {
        kbd_msg_t msg;
        msg.value = event.payload;
        bool f1Handled = false;
        enum vpQueueFlags queueFlags = vp_getVoiceLevelQueueFlags();
        // If we get out of standby, we ignore the kdb event
        // unless is the MONI key for the MACRO functions
        if (_ui_exitStandby(now) && !(msg.keys & KEY_MONI))
            return;
        // If MONI is pressed, activate MACRO functions
        bool moniPressed = msg.keys & KEY_MONI;
        if(moniPressed || macro_latched)
        {
            macro_menu = true;

            if(state.settings.macroMenuLatch == 1)
            {
                // long press moni on its own latches function.
                if (moniPressed && msg.long_press && !macro_latched)
                {
                    macro_latched = true;
                    vp_beep(BEEP_FUNCTION_LATCH_ON, LONG_BEEP);
                }
                else if (moniPressed && macro_latched)
                {
                    macro_latched = false;
                    vp_beep(BEEP_FUNCTION_LATCH_OFF, LONG_BEEP);
                }
            }

            _ui_fsm_menuMacro(msg, sync_rtx);
            return;
        }
        else
        {
            macro_menu = false;
        }
#if defined(PLATFORM_TTWRPLUS)
        // T-TWR Plus has no KEY_MONI, using KEY_VOLDOWN long press instead
        if ((msg.keys & KEY_VOLDOWN) && msg.long_press)
        {
            macro_menu = true;
            macro_latched = true;
        }
#endif // PLA%FORM_TTWRPLUS

        if(state.tone_enabled && !(msg.keys & KEY_HASH))
        {
            state.tone_enabled = false;
            *sync_rtx = true;
        }

        int priorUIScreen = state.ui_screen;
        switch(state.ui_screen)
        {
            // VFO screen
            case MAIN_VFO:
            {
                // Enable Tx in MAIN_VFO mode
                if (state.pttDisable)
                {
                    state.pttDisable = false;
                    *sync_rtx = true;
                }

                // Break out of the FSM if the keypad is locked but allow the
                // use of the hash key in FM mode for the 1750Hz tone.
                bool skipLock =  (state.channel.mode == OPMODE_FM)
                              && (msg.keys == KEY_HASH);

                if ((ui_state.input_locked == true) && (skipLock == false))
                    break;

                if(ui_state.edit_mode)
                {
                    #ifdef CONFIG_M17
                    if(state.channel.mode == OPMODE_M17)
                    {
                        if(msg.keys & KEY_ENTER)
                        {
                            _ui_textInputConfirm(ui_state.new_callsign);
                            // Save selected dst ID and disable input mode
                            strncpy(state.settings.m17_dest, ui_state.new_callsign, 10);
                            ui_state.edit_mode = false;
                            *sync_rtx = true;
                            vp_announceM17Info(NULL,  ui_state.edit_mode,
                                               queueFlags);
                        }
                        else if(msg.keys & KEY_HASH)
                        {
                            // Save selected dst ID and disable input mode
                            strncpy(state.settings.m17_dest, "", 1);
                            ui_state.edit_mode = false;
                            *sync_rtx = true;
                            vp_announceM17Info(NULL,  ui_state.edit_mode,
                                               queueFlags);
                        }
                        else if(msg.keys & KEY_ESC)
                            // Discard selected dst ID and disable input mode
                            ui_state.edit_mode = false;
                        else if(msg.keys & KEY_UP || msg.keys & KEY_DOWN ||
                                msg.keys & KEY_LEFT || msg.keys & KEY_RIGHT)
                            _ui_textInputDel(ui_state.new_callsign);
                        else if(input_isCharPressed(msg))
                            _ui_textInputKeypad(ui_state.new_callsign, 9, msg, true);
                        break;
                    }
                    #endif
                }
                else
                {
#ifdef CONFIG_TETRA
                    // TETRA pages: *, and the SDS page's keys
                    if(_ui_fsm_tetraPages(msg, sync_rtx))
                    {
                    }
                    else
#endif
#ifdef CONFIG_ACARS
                    // ACARS message page
                    if(_ui_fsm_acarsPage(msg))
                    {
                    }
                    else
#endif
#ifdef CONFIG_AIS
                    // AIS station page
                    if(_ui_fsm_aisPage(msg))
                    {
                    }
                    else
#endif
#ifdef CONFIG_DMR_RX
                    // DMR station page
                    if(_ui_fsm_dmrPage(msg))
                    {
                    }
                    else
#endif
                    if(msg.keys & KEY_ENTER)
                    {
                        // Save current main state
                        ui_state.last_main_state = state.ui_screen;
                        // Open Menu
                        state.ui_screen = MENU_TOP;
                        // The selected item will be announced when the item is first selected.
                    }
                    else if(msg.keys & KEY_ESC)
                    {
                        // Save VFO channel
                        state.vfo_channel = state.channel;
#ifdef CONFIG_UI_SAVE_CHANNEL
                        // The memory last used, or the nearest one if its
                        // slot was emptied
                        int16_t mem = _ui_nearestMemory(state.channel_index);
                        int result = (mem >= 0)
                                   ? _ui_fsm_loadChannel(mem, sync_rtx) : -1;
#else
                        int result = _ui_fsm_loadChannel(state.channel_index, sync_rtx);
#endif
                        // Read successful and channel is valid
                        if(result != -1)
                        {
                            // Switch to MEM screen
                            state.ui_screen = MAIN_MEM;
                            // anounce the active channel name.
                            vp_announceChannelName(&state.channel,
                                                   state.channel_index,
                                                   queueFlags);
                        }
                    }
                    else if(msg.keys & KEY_HASH)
                    {
                        #ifdef CONFIG_M17
                        // Only enter edit mode when using M17
                        if(state.channel.mode == OPMODE_M17)
                        {
                            // Enable dst ID input
                            ui_state.edit_mode = true;
                            // Reset text input variables
                            _ui_textInputReset(ui_state.new_callsign,
                                    sizeof(ui_state.new_callsign));
                            vp_announceM17Info(NULL,  ui_state.edit_mode,
                                               queueFlags);
                        }
                        else
                        #endif
                        {
                            if(!state.tone_enabled)
                            {
                                state.tone_enabled = true;
                                *sync_rtx = true;
                            }
                        }
                    }
                    else if(msg.keys & KEY_UP || msg.keys & KNOB_RIGHT)
                    {
                        // Increment TX and RX frequency of 12.5KHz
                        if(_ui_freq_check_limits(state.channel.rx_frequency + freq_steps[state.step_index]) &&
                           _ui_freq_check_limits(state.channel.tx_frequency + freq_steps[state.step_index]))
                        {
                            state.channel.rx_frequency += freq_steps[state.step_index];
                            state.channel.tx_frequency += freq_steps[state.step_index];
                            *sync_rtx = true;
                            vp_announceFrequencies(state.channel.rx_frequency,
                                                   state.channel.tx_frequency,
                                                   queueFlags);
                        }
                    }
                    else if(msg.keys & KEY_DOWN || msg.keys & KNOB_LEFT)
                    {
                        // Decrement TX and RX frequency of 12.5KHz
                        if(_ui_freq_check_limits(state.channel.rx_frequency - freq_steps[state.step_index]) &&
                           _ui_freq_check_limits(state.channel.tx_frequency - freq_steps[state.step_index]))
                        {
                            state.channel.rx_frequency -= freq_steps[state.step_index];
                            state.channel.tx_frequency -= freq_steps[state.step_index];
                            *sync_rtx = true;
                            vp_announceFrequencies(state.channel.rx_frequency,
                                                   state.channel.tx_frequency,
                                                   queueFlags);
                        }
                    }
#ifdef CONFIG_UI_SAVE_CHANNEL
                    // P1: the memory list; held, the channel summary if
                    // voice prompts are on
                    else if((msg.keys & KEY_F1)
                            && !(msg.long_press
                                 && (state.settings.vpLevel > vpBeep)))
                    {
                        _ui_openMemories();
                        f1Handled = true;
                    }
#endif
                    else if(msg.keys & KEY_F1)
                    {
                        if (state.settings.vpLevel > vpBeep)
                        {// quick press repeat vp, long press summary.
                            if (msg.long_press)
                                vp_announceChannelSummary(&state.channel, 0,
                                                          state.bank, vpAllInfo);
                            else
                                vp_replayLastPrompt();
                            f1Handled = true;
                        }
                    }
#ifdef CONFIG_UI_SAVE_CHANNEL
                    else if(msg.keys & KEY_F2)
                    {
                        // Save the VFO in a memory, the first empty slot
                        // by default
                        ui_state.menu_selected = _ui_firstFreeMemory();
                        ui_state.save_delete_armed = false;
                        state.ui_screen = CHANNEL_SAVE;
                    }
#endif
                    else if(input_isNumberPressed(msg))
                    {
                        // Open Frequency input screen
                        state.ui_screen = MAIN_VFO_INPUT;
                        // Reset input position and selection
                        ui_state.input_position = 1;
                        ui_state.input_set = SET_RX;
                        // do not play  because we will also announce the number just entered.
                        vp_announceInputReceiveOrTransmit(false, vpqInit);
                        vp_queueInteger(input_getPressedNumber(msg));
                        vp_play();

                        ui_state.new_rx_frequency = 0;
                        ui_state.new_tx_frequency = 0;
                        // Save pressed number to calculare frequency and show in GUI
                        ui_state.input_number = input_getPressedNumber(msg);
                        // Calculate portion of the new frequency
                        ui_state.new_rx_frequency = _ui_freq_add_digit(ui_state.new_rx_frequency,
                                                                       ui_state.input_position,
                                                                       ui_state.input_number);
                    }
                }
            }
                break;
#ifdef CONFIG_SPECTRUM
            // Spectrum screen
            case SPECTRUM:
                _ui_fsm_spectrum(msg, sync_rtx);
                break;
#endif
#ifdef CONFIG_UI_SAVE_CHANNEL
            // Save VFO screen
            case CHANNEL_SAVE:
                _ui_fsm_channelSave(msg);
                break;
#endif
#ifdef CONFIG_FM_BROADCAST
            // Broadcast FM screen
            case FM_RADIO:
                _ui_fsm_fmRadio(msg);
                break;
#endif
            // VFO frequency input screen
            case MAIN_VFO_INPUT:
                if(msg.keys & KEY_ENTER)
                {
                    _ui_fsm_confirmVFOInput(sync_rtx);
                }
                else if(msg.keys & KEY_ESC)
                {
                    // Cancel frequency input, return to VFO mode
                    state.ui_screen = MAIN_VFO;
                }
                else if(msg.keys & KEY_UP || msg.keys & KEY_DOWN)
                {
                    if(ui_state.input_set == SET_RX)
                    {
                        ui_state.input_set = SET_TX;
                        vp_announceInputReceiveOrTransmit(true, queueFlags);
                    }
                    else if(ui_state.input_set == SET_TX)
                    {
                        ui_state.input_set = SET_RX;
                        vp_announceInputReceiveOrTransmit(false, queueFlags);
                    }
                    // Reset input position
                    ui_state.input_position = 0;
                }
                else if(input_isNumberPressed(msg))
                {
                    _ui_fsm_insertVFONumber(msg, sync_rtx);
                }
                break;
            // MEM screen
            case MAIN_MEM:
                // Enable Tx in MAIN_MEM mode
                if (state.pttDisable)
                {
                    state.pttDisable = false;
                    *sync_rtx = true;
                }
                if (ui_state.input_locked)
                    break;
                // M17 Destination callsign input
                if(ui_state.edit_mode)
                {
                    {
                        if(msg.keys & KEY_ENTER)
                        {
                            _ui_textInputConfirm(ui_state.new_callsign);
                            // Save selected dst ID and disable input mode
                            strncpy(state.settings.m17_dest, ui_state.new_callsign, 10);
                            ui_state.edit_mode = false;
                            *sync_rtx = true;
                        }
                        else if(msg.keys & KEY_HASH)
                        {
                            // Save selected dst ID and disable input mode
                            strncpy(state.settings.m17_dest, "", 1);
                            ui_state.edit_mode = false;
                            *sync_rtx = true;
                        }
                        else if(msg.keys & KEY_ESC)
                            // Discard selected dst ID and disable input mode
                            ui_state.edit_mode = false;
                        else if(msg.keys & KEY_F1)
                        {
                            if (state.settings.vpLevel > vpBeep)
                            {
                                // Quick press repeat vp, long press summary.
                                if (msg.long_press)
                                {
                                    vp_announceChannelSummary(
                                            &state.channel,
                                            state.channel_index,
                                            state.bank,
                                            vpAllInfo);
                                }
                                else
                                {
                                    vp_replayLastPrompt();
                                }

                                f1Handled = true;
                            }
                        }
                        else if(msg.keys & KEY_UP || msg.keys & KEY_DOWN ||
                                msg.keys & KEY_LEFT || msg.keys & KEY_RIGHT)
                            _ui_textInputDel(ui_state.new_callsign);
                        else if(input_isCharPressed(msg))
                            _ui_textInputKeypad(ui_state.new_callsign, 9, msg, true);
                        break;
                    }
                }
                else
                {
#ifdef CONFIG_TETRA
                    // TETRA pages: *, and the SDS page's keys
                    if(_ui_fsm_tetraPages(msg, sync_rtx))
                    {
                    }
                    else
#endif
#ifdef CONFIG_ACARS
                    // ACARS message page
                    if(_ui_fsm_acarsPage(msg))
                    {
                    }
                    else
#endif
#ifdef CONFIG_AIS
                    // AIS station page
                    if(_ui_fsm_aisPage(msg))
                    {
                    }
                    else
#endif
#ifdef CONFIG_DMR_RX
                    // DMR station page
                    if(_ui_fsm_dmrPage(msg))
                    {
                    }
                    else
#endif
                    if(msg.keys & KEY_ENTER)
                    {
                        // Save current main state
                        ui_state.last_main_state = state.ui_screen;
                        // Open Menu
                        state.ui_screen = MENU_TOP;
                    }
                    else if(msg.keys & KEY_ESC)
                    {
                        // Restore VFO channel
                        state.channel = state.vfo_channel;
                        // Update RTX configuration
                        *sync_rtx = true;
                        // Switch to VFO screen
                        state.ui_screen = MAIN_VFO;
                    }
                    else if(msg.keys & KEY_HASH)
                    {
                        // Only enter edit mode when using M17
                        if(state.channel.mode == OPMODE_M17)
                        {
                            // Enable dst ID input
                            ui_state.edit_mode = true;
                            // Reset text input variables
                            _ui_textInputReset(ui_state.new_callsign,
                                    sizeof(ui_state.new_callsign));
                        }
                        else
                        {
                            if(!state.tone_enabled)
                            {
                                state.tone_enabled = true;
                                *sync_rtx = true;
                            }
                        }
                    }
#ifdef CONFIG_UI_SAVE_CHANNEL
                    // P1: the memory list; held, the channel summary if
                    // voice prompts are on
                    else if((msg.keys & KEY_F1)
                            && !(msg.long_press
                                 && (state.settings.vpLevel > vpBeep)))
                    {
                        _ui_openMemories();
                        f1Handled = true;
                    }
#endif
                    else if(msg.keys & KEY_F1)
                    {
                        if (state.settings.vpLevel > vpBeep)
                        {// quick press repeat vp, long press summary.
                            if (msg.long_press)
                            {
                                vp_announceChannelSummary(&state.channel,
                                                          state.channel_index+1,
                                                          state.bank, vpAllInfo);
                            }
                            else
                            {
                                vp_replayLastPrompt();
                            }

                            f1Handled = true;
                        }
                    }
#ifdef CONFIG_UI_SAVE_CHANNEL
                    else if(msg.keys & KEY_F2)
                    {
                        // The memory to the VFO: its channel, to tune on
                        state.vfo_channel = state.channel;
                        state.ui_screen = MAIN_VFO;
                        *sync_rtx = true;
                        vp_announceFrequencies(state.channel.rx_frequency,
                                               state.channel.tx_frequency,
                                               queueFlags);
                    }
#endif
                    else if(msg.keys & KEY_UP || msg.keys & KNOB_RIGHT)
                    {
#ifdef CONFIG_UI_SAVE_CHANNEL
                        // The next memory, past the empty slots
                        int16_t next = _ui_stepMemory(state.channel_index, 1);
                        if(next >= 0)
                            _ui_fsm_loadChannel(next, sync_rtx);
#else
                        _ui_fsm_loadChannel(state.channel_index + 1, sync_rtx);
#endif
                        vp_announceChannelName(&state.channel,
                                               state.channel_index+1,
                                               queueFlags);
                    }
                    else if(msg.keys & KEY_DOWN || msg.keys & KNOB_LEFT)
                    {
#ifdef CONFIG_UI_SAVE_CHANNEL
                        int16_t prev = _ui_stepMemory(state.channel_index, -1);
                        if(prev >= 0)
                            _ui_fsm_loadChannel(prev, sync_rtx);
#else
                        _ui_fsm_loadChannel(state.channel_index - 1, sync_rtx);
#endif
                        vp_announceChannelName(&state.channel,
                                               state.channel_index+1,
                                               queueFlags);
                    }
                }
                break;
            // Top menu screen
            case MENU_TOP:
                if(msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
                    _ui_menuUp(menu_num);
                else if(msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
                    _ui_menuDown(menu_num);
                else if(msg.keys & KEY_ENTER)
                {
                    switch(ui_state.menu_selected)
                    {
                        case M_BANK:
                            state.ui_screen = MENU_BANK;
                            break;
                        case M_CHANNEL:
                            state.ui_screen = MENU_CHANNEL;
#ifdef CONFIG_UI_SAVE_CHANNEL
                            ui_state.memories_quick = false;
#endif
                            break;
                        case M_CONTACTS:
                            state.ui_screen = MENU_CONTACTS;
                            break;
#ifdef CONFIG_GPS
                        case M_GPS:
                            state.ui_screen = MENU_GPS;
                            break;
#endif
#ifdef CONFIG_MESSAGES
                        case M_MESSAGES:
                            state.ui_screen = MESSAGES_LIST;
                            break;
#endif
                        case M_SETTINGS:
                            state.ui_screen = MENU_SETTINGS;
                            break;
                        case M_INFO:
                            state.ui_screen = MENU_INFO;
                            break;
                        case M_ABOUT:
                            state.ui_screen = MENU_ABOUT;
                            break;
                    }
                    // Reset menu selection
                    ui_state.menu_selected = 0;
                }
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(ui_state.last_main_state);
                break;
            // Zone menu screen
            case MENU_BANK:
            // Channel menu screen
            case MENU_CHANNEL:
            // Contacts menu screen
            case MENU_CONTACTS:
#ifdef CONFIG_UI_SAVE_CHANNEL
                // Memory list: a number goes to the first memory of that
                // page, if it has any; UP/DOWN skip the empty slots
                if((state.ui_screen == MENU_CHANNEL)
                   && input_isNumberPressed(msg))
                {
                    int16_t first = input_getPressedNumber(msg)
                                  * _ui_menuRows();
                    int16_t sel = _ui_nextMemory(first - 1, 1);
                    if((sel >= 0) && (sel < first + _ui_menuRows()))
                        ui_state.menu_selected = sel;
                }
                else if((state.ui_screen == MENU_CHANNEL)
                        && (msg.keys & (KEY_UP | KNOB_LEFT
                                        | KEY_DOWN | KNOB_RIGHT)))
                {
                    int8_t dir = (msg.keys & (KEY_UP | KNOB_LEFT)) ? -1 : 1;
                    int16_t sel = _ui_nextMemory(ui_state.menu_selected, dir);
                    if(sel >= 0)
                        ui_state.menu_selected = sel;
                }
                else
#endif
                if(msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
                    // Using 1 as parameter disables menu wrap around
                    _ui_menuUp(1);
                else if(msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
                {
#ifdef CONFIG_UI_SAVE_CHANNEL
                    if(state.ui_screen == MENU_BANK)
                    {
                        // "All channels", then the pages
                        if(ui_state.menu_selected < SAVE_BANKS)
                            ui_state.menu_selected += 1;
                    }
#else
                    if(state.ui_screen == MENU_BANK)
                    {
                        bankHdr_t bank;
                        // manu_selected is 0-based
                        // bank 0 means "All Channel" mode
                        // banks (1, n) are mapped to banks (0, n-1)
                        if(cps_readBankHeader(&bank, ui_state.menu_selected) != -1)
                            ui_state.menu_selected += 1;
                    }
#endif
                    else if(state.ui_screen == MENU_CHANNEL)
                    {
                        channel_t channel;
                        if(cps_readChannel(&channel, ui_state.menu_selected + 1) != -1)
                            ui_state.menu_selected += 1;
                    }
                    else if(state.ui_screen == MENU_CONTACTS)
                    {
                        contact_t contact;
                        if(cps_readContact(&contact, ui_state.menu_selected + 1) != -1)
                            ui_state.menu_selected += 1;
                    }
                }
                else if(msg.keys & KEY_ENTER)
                {
#ifdef CONFIG_UI_SAVE_CHANNEL
                    if(state.ui_screen == MENU_BANK)
                    {
                        // A page of memories: its first one. "All
                        // channels" keeps the memory in use.
                        int16_t mem;
                        if(ui_state.menu_selected == 0)
                        {
                            state.bank_enabled = false;
                            mem = _ui_nearestMemory(state.channel_index);
                        }
                        else
                        {
                            uint16_t bank = ui_state.menu_selected - 1;
                            int16_t first = bank * _ui_menuRows();
                            mem = _ui_nextMemory(first - 1, 1);
                            if((mem >= 0)
                               && ((mem / _ui_menuRows()) == bank))
                            {
                                state.bank_enabled = true;
                                state.bank = bank;
                            }
                            else
                                mem = -1;
                        }
                        if(mem < 0)
                            vp_beep(BEEP_FUNCTION_LATCH_OFF, LONG_BEEP);
                        else
                        {
                            if(ui_state.last_main_state == MAIN_VFO)
                                state.vfo_channel = state.channel;
                            _ui_fsm_loadChannel(mem, sync_rtx);
                            state.ui_screen = MAIN_MEM;
                        }
                    }
#else
                    if(state.ui_screen == MENU_BANK)
                    {
                        bankHdr_t newbank;
                        int result = 0;
                        // If "All channels" is selected, load default bank
                        if(ui_state.menu_selected == 0)
                            state.bank_enabled = false;
                        else
                        {
                            state.bank_enabled = true;
                            result = cps_readBankHeader(&newbank, ui_state.menu_selected - 1);
                        }
                        if(result != -1)
                        {
                            state.bank = ui_state.menu_selected - 1;
                            // If we were in VFO mode, save VFO channel
                            if(ui_state.last_main_state == MAIN_VFO)
                                state.vfo_channel = state.channel;
                            // Load bank first channel
                            _ui_fsm_loadChannel(0, sync_rtx);
                            // Switch to MEM screen
                            state.ui_screen = MAIN_MEM;
                        }
                    }
#endif
                    if(state.ui_screen == MENU_CHANNEL)
                    {
#ifdef CONFIG_UI_SAVE_CHANNEL
                        ui_state.memories_quick = false;
#endif
                        // If we were in VFO mode, save VFO channel
                        if(ui_state.last_main_state == MAIN_VFO)
                            state.vfo_channel = state.channel;
                        _ui_fsm_loadChannel(ui_state.menu_selected, sync_rtx);
                        // Switch to MEM screen
                        state.ui_screen = MAIN_MEM;
                    }
                }
#ifdef CONFIG_UI_SAVE_CHANNEL
                // Opened with P1: back to the main screen
                else if((msg.keys & (KEY_ESC | KEY_F1))
                        && (state.ui_screen == MENU_CHANNEL)
                        && ui_state.memories_quick)
                {
                    ui_state.memories_quick = false;
                    state.ui_screen = ui_state.last_main_state;
                    f1Handled = true;
                }
#endif
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_TOP);
                break;
#ifdef CONFIG_GPS
            // GPS menu screen
            case MENU_GPS:
                if ((msg.keys & KEY_F1) && (state.settings.vpLevel > vpBeep))
                {// quick press repeat vp, long press summary.
                    if (msg.long_press)
                        vp_announceGPSInfo(vpGPSAll);
                    else
                        vp_replayLastPrompt();
                    f1Handled = true;
                }
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_TOP);
                break;
#endif
            // Settings menu screen
            case MENU_SETTINGS:
                if(msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
                    _ui_menuUp(settings_num);
                else if(msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
                    _ui_menuDown(settings_num);
                else if(msg.keys & KEY_ENTER)
                {

                    switch(ui_state.menu_selected)
                    {
                        case S_DISPLAY:
                            state.ui_screen = SETTINGS_DISPLAY;
                            break;
#ifdef CONFIG_RTC
                        case S_TIMEDATE:
                            state.ui_screen = SETTINGS_TIMEDATE;
                            break;
#endif
#ifdef CONFIG_GPS
                        case S_GPS:
                            state.ui_screen = SETTINGS_GPS;
                            break;
#endif
                        case S_RADIO:
                            state.ui_screen = SETTINGS_RADIO;
                            break;
#ifdef CONFIG_M17
                        case S_M17:
                            state.ui_screen = SETTINGS_M17;
                            break;
#endif
#ifdef CONFIG_DMR_TX
                        case S_DMR:
                            state.ui_screen = SETTINGS_DMR;
                            break;
#endif
#ifdef CONFIG_TETRA
                        case S_TETRA:
                            state.ui_screen = SETTINGS_TETRA;
                            break;
#endif
                        case S_FM:
                            state.ui_screen = SETTINGS_FM;
                            break;
                        case S_ACCESSIBILITY:
                            state.ui_screen = SETTINGS_ACCESSIBILITY;
                            break;
                        case S_RESET2DEFAULTS:
                            state.ui_screen = SETTINGS_RESET2DEFAULTS;
                            break;
                        default:
                            state.ui_screen = MENU_SETTINGS;
                    }
                    // Reset menu selection
                    ui_state.menu_selected = 0;
                }
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_TOP);
                break;
            // Flash backup and restore menu screen
            case MENU_BACKUP_RESTORE:
                if(msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
                    _ui_menuUp(settings_num);
                else if(msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
                    _ui_menuDown(settings_num);
                else if(msg.keys & KEY_ENTER)
                {

                    switch(ui_state.menu_selected)
                    {
                        case BR_BACKUP:
                            state.ui_screen = MENU_BACKUP;
                            break;
                        case BR_RESTORE:
                            state.ui_screen = MENU_RESTORE;
                            break;
                        default:
                            state.ui_screen = MENU_BACKUP_RESTORE;
                    }
                    // Reset menu selection
                    ui_state.menu_selected = 0;
                }
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_TOP);
                break;
            case MENU_BACKUP:
            case MENU_RESTORE:
                if(msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_TOP);
                break;
            // Info menu screen
            case MENU_INFO:
                if(msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
                    _ui_menuUp(info_num);
                else if(msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
                    _ui_menuDown(info_num);
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_TOP);
                break;
            // About screen, scroll without rollover
            case MENU_ABOUT:
                if(msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
                {
                    if(ui_state.menu_selected > 0)
                        ui_state.menu_selected -= 1;
                }
                else if(msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
                    ui_state.menu_selected += 1;
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_TOP);
                break;
#ifdef CONFIG_RTC
            // Time&Date settings screen
            case SETTINGS_TIMEDATE:
                if(msg.keys & KEY_ENTER)
                {
                    // Switch to set Time&Date mode
                    state.ui_screen = SETTINGS_TIMEDATE_SET;
                    // Reset input position and selection
                    ui_state.input_position = 0;
                    memset(&ui_state.new_timedate, 0, sizeof(datetime_t));
                    vp_announceBuffer(&currentLanguage->timeAndDate,
                                      true, false, "dd/mm/yy");
                }
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_SETTINGS);
                break;
            // Time&Date settings screen, edit mode
            case SETTINGS_TIMEDATE_SET:
                if(msg.keys & KEY_ENTER)
                {
                    // Save time only if all digits have been inserted
                    if(ui_state.input_position < TIMEDATE_DIGITS)
                        break;
                    // Return to Time&Date menu, saving values
                    // NOTE: The user inserted a local time, we must save an UTC time
                    datetime_t utc_time = localTimeToUtc(ui_state.new_timedate,
                                                         state.settings.utc_timezone);
                    platform_setTime(utc_time);
                    state.time = utc_time;
                    vp_announceSettingsTimeDate();
                    state.ui_screen = SETTINGS_TIMEDATE;
                }
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(SETTINGS_TIMEDATE);
                else if(input_isNumberPressed(msg))
                {
                    // Discard excess digits
                    if(ui_state.input_position > TIMEDATE_DIGITS)
                        break;
                    ui_state.input_position += 1;
                    ui_state.input_number = input_getPressedNumber(msg);
                    _ui_timedate_add_digit(&ui_state.new_timedate, ui_state.input_position,
                                            ui_state.input_number);
                }
                break;
#endif
            case SETTINGS_DISPLAY:
                if(msg.keys & KEY_LEFT || (ui_state.edit_mode &&
                   (msg.keys & KEY_DOWN || msg.keys & KNOB_LEFT)))
                {
                    switch(ui_state.menu_selected)
                    {
#ifdef CONFIG_SCREEN_BRIGHTNESS
                        case D_BRIGHTNESS:
                            _ui_changeBrightness(-5);
                            vp_announceSettingsInt(&currentLanguage->brightness, queueFlags,
                                                   *state_brightness());
                            break;
#endif
#ifdef CONFIG_SCREEN_CONTRAST
                        case D_CONTRAST:
                            _ui_changeContrast(-4);
                            vp_announceSettingsInt(&currentLanguage->brightness, queueFlags,
                                                   state.settings.contrast);
                            break;
#endif
                        case D_TIMER:
                            _ui_changeTimer(-1);
                            vp_announceDisplayTimer();
                            break;
                        case D_BATTERY:
                            state.settings.showBatteryIcon = !state.settings.showBatteryIcon;
                            break;
                        case D_RX_WAKE:
                            state.settings.noRxWake = !state.settings.noRxWake;
                            break;
#ifdef CONFIG_DISPLAY_THEME
                        case D_THEME:
                            _ui_nextTheme(-1);
                            break;
#endif
                        default:
                            state.ui_screen = SETTINGS_DISPLAY;
                    }
                }
                else if(msg.keys & KEY_RIGHT || (ui_state.edit_mode &&
                        (msg.keys & KEY_UP || msg.keys & KNOB_RIGHT)))
                {
                    switch(ui_state.menu_selected)
                    {
#ifdef CONFIG_SCREEN_BRIGHTNESS
                        case D_BRIGHTNESS:
                            _ui_changeBrightness(+5);
                            vp_announceSettingsInt(&currentLanguage->brightness, queueFlags,
                                                   *state_brightness());
                            break;
#endif
#ifdef CONFIG_SCREEN_CONTRAST
                        case D_CONTRAST:
                            _ui_changeContrast(+4);
                            vp_announceSettingsInt(&currentLanguage->brightness, queueFlags,
                                                   state.settings.contrast);
                            break;
#endif
                        case D_TIMER:
                            _ui_changeTimer(+1);
                            vp_announceDisplayTimer();
                            break;
                        case D_BATTERY:
                            state.settings.showBatteryIcon = !state.settings.showBatteryIcon;
                            break;
                        case D_RX_WAKE:
                            state.settings.noRxWake = !state.settings.noRxWake;
                            break;
#ifdef CONFIG_DISPLAY_THEME
                        case D_THEME:
                            _ui_nextTheme(+1);
                            break;
#endif
                        default:
                            state.ui_screen = SETTINGS_DISPLAY;
                    }
                }
                else if(msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
                    _ui_menuUp(display_num);
                else if(msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
                    _ui_menuDown(display_num);
                else if(msg.keys & KEY_ENTER)
                    ui_state.edit_mode = !ui_state.edit_mode;
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_SETTINGS);
                break;
#ifdef CONFIG_GPS
            case SETTINGS_GPS:
                if(msg.keys & KEY_LEFT || msg.keys & KEY_RIGHT ||
                   (ui_state.edit_mode &&
                   (msg.keys & KEY_DOWN || msg.keys & KNOB_LEFT ||
                    msg.keys & KEY_UP || msg.keys & KNOB_RIGHT)))
                {
                    switch(ui_state.menu_selected)
                    {
                        case G_ENABLED:
                            if(state.settings.gps_enabled)
                                state.settings.gps_enabled = 0;
                            else
                                state.settings.gps_enabled = 1;
                            vp_announceSettingsOnOffToggle(&currentLanguage->gpsEnabled,
                                                           queueFlags,
                                                           state.settings.gps_enabled);
                            break;
#ifdef CONFIG_RTC
                        case G_SET_TIME:
                            state.settings.gpsSetTime = !state.settings.gpsSetTime;
                            vp_announceSettingsOnOffToggle(&currentLanguage->gpsSetTime,
                                                           queueFlags,
                                                           state.settings.gpsSetTime);
                            break;
                        case G_TIMEZONE:
                            if(msg.keys & KEY_LEFT || msg.keys & KEY_DOWN ||
                               msg.keys & KNOB_LEFT)
                                state.settings.utc_timezone -= 1;
                            else if(msg.keys & KEY_RIGHT || msg.keys & KEY_UP ||
                                    msg.keys & KNOB_RIGHT)
                                state.settings.utc_timezone += 1;
                            vp_announceTimeZone(state.settings.utc_timezone, queueFlags);
                            break;
#endif
                        default:
                            state.ui_screen = SETTINGS_GPS;
                    }
                }
                else if(msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
                    _ui_menuUp(settings_gps_num);
                else if(msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
                    _ui_menuDown(settings_gps_num);
                else if(msg.keys & KEY_ENTER)
                    ui_state.edit_mode = !ui_state.edit_mode;
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_SETTINGS);
                break;
#endif
            // Radio Settings
            case SETTINGS_RADIO:
                // If the entry is selected with enter we are in edit_mode
                if (ui_state.edit_mode)
                {
                    switch(ui_state.menu_selected)
                    {
                        case R_OFFSET:
                            // Handle offset frequency input
#if defined(CONFIG_UI_NO_KEYBOARD)
                            if(msg.long_press && msg.keys & KEY_ENTER)
                            {
                                // Long press on CONFIG_UI_NO_KEYBOARD causes digits to advance by one
                                ui_state.new_offset /= 10;
#else
                            if(msg.keys & KEY_ENTER)
                            {
#endif
                                // Apply new offset if it is within the hardware
                                // limits of the radio
                                freq_t new_freq = state.channel.rx_frequency + ui_state.new_offset;
                                if (_ui_freq_check_limits(new_freq))
                                {
                                    state.channel.tx_frequency = new_freq;
                                    vp_queueStringTableEntry(&currentLanguage->offset);
                                    vp_queueFrequency(ui_state.new_offset);
                                    ui_state.edit_mode = false;
                                }
                            }
                            else
                            if(msg.keys & KEY_ESC)
                            {
                                // Announce old frequency offset
                                vp_queueStringTableEntry(&currentLanguage->offset);
                                vp_queueFrequency((int32_t)state.channel.tx_frequency - (int32_t)state.channel.rx_frequency);
                            }
                            else if(msg.keys & KEY_UP || msg.keys & KEY_DOWN ||
                                    msg.keys & KEY_LEFT || msg.keys & KEY_RIGHT)
                            {
                                _ui_numberInputDel(&ui_state.new_offset);
                            }
#if defined(CONFIG_UI_NO_KEYBOARD)
                            else if(msg.keys & KNOB_LEFT || msg.keys & KNOB_RIGHT || msg.keys & KEY_ENTER)
#else
                            else if(input_isNumberPressed(msg))
#endif
                            {
                                _ui_numberInputKeypad(&ui_state.new_offset, msg);
                                ui_state.input_position += 1;
                            }
                            else if (msg.long_press && (msg.keys & KEY_F1) && (state.settings.vpLevel > vpBeep))
                            {
                                vp_queueFrequency(ui_state.new_offset);
                                f1Handled=true;
                            }
                            break;
                        case R_DIRECTION:
                            if(msg.keys & KEY_UP || msg.keys & KEY_DOWN ||
                               msg.keys & KEY_LEFT || msg.keys & KEY_RIGHT ||
                               msg.keys & KNOB_LEFT || msg.keys & KNOB_RIGHT)
                            {
                                // Invert frequency offset direction
                                if (state.channel.tx_frequency >= state.channel.rx_frequency)
                                    state.channel.tx_frequency -= 2 * ((int32_t)state.channel.tx_frequency - (int32_t)state.channel.rx_frequency);
                                else // Switch to positive offset
                                    state.channel.tx_frequency -= 2 * ((int32_t)state.channel.tx_frequency - (int32_t)state.channel.rx_frequency);
                            }
                            break;
                        case R_STEP:
                            if (msg.keys & KEY_UP || msg.keys & KEY_RIGHT || msg.keys & KNOB_RIGHT)
                            {
                                // Cycle over the available frequency steps
                                state.step_index++;
                                state.step_index %= n_freq_steps;
                            }
                            else if(msg.keys & KEY_DOWN || msg.keys & KEY_LEFT || msg.keys & KNOB_LEFT)
                            {
                                state.step_index += n_freq_steps;
                                state.step_index--;
                                state.step_index %= n_freq_steps;
                            }
                            break;
#ifdef CONFIG_QTH_GRID
                        case R_LOCATOR:
                            // Typed as the M17 callsign; ENTER keeps a valid
                            // one (none if empty), ESC leaves it as it was
                            if(msg.keys & KEY_ENTER)
                            {
                                char grid[sizeof(ui_state.new_callsign)];
                                _ui_textInputConfirm(ui_state.new_callsign);
                                strncpy(grid, ui_state.new_callsign,
                                        sizeof(grid));
                                grid[sizeof(grid) - 1] = '\0';
                                if(strcmp(grid, "_") == 0)
                                    grid[0] = '\0';
                                if(_ui_locatorCheck(grid))
                                {
                                    strncpy(state.qth_grid, grid,
                                            sizeof(state.qth_grid) - 1);
                                    state.qth_grid[sizeof(state.qth_grid)
                                                   - 1] = '\0';
                                    ui_state.edit_mode = false;
                                    vp_beep(BEEP_FUNCTION_LATCH_ON,
                                            LONG_BEEP);
                                }
                                else
                                    vp_beep(BEEP_FUNCTION_LATCH_OFF,
                                            LONG_BEEP);
                            }
                            else if(msg.keys & (KEY_UP | KEY_DOWN | KEY_LEFT
                                                | KEY_RIGHT))
                                _ui_textInputDel(ui_state.new_callsign);
                            else if(input_isCharPressed(msg))
                                _ui_textInputKeypad(ui_state.new_callsign, 6,
                                                    msg, true);
                            break;
#endif
#ifdef CONFIG_BOOT_PIN
                        case R_BOOT_PIN:
                            // 4 digits and ENTER set the code, ENTER alone
                            // turns it off, ESC leaves it as it was
                            if(msg.keys & KEY_ENTER)
                            {
                                // The wipe code cannot be the code
                                if((ui_state.pin_len == 4)
                                   && (_ui_pinValue() == BOOT_PIN_WIPE))
                                {
                                    _ui_pinClear();
                                    vp_beep(BEEP_FUNCTION_LATCH_OFF,
                                            LONG_BEEP);
                                }
                                else if(ui_state.pin_len == 4)
                                {
                                    state.boot_pin = _ui_pinValue();
                                    ui_state.edit_mode = false;
                                    vp_beep(BEEP_FUNCTION_LATCH_ON, LONG_BEEP);
                                }
                                else if(ui_state.pin_len == 0)
                                {
                                    state.boot_pin = BOOT_PIN_OFF;
                                    ui_state.edit_mode = false;
                                    vp_beep(BEEP_FUNCTION_LATCH_OFF, LONG_BEEP);
                                }
                            }
                            else
                                _ui_pinType(msg);
                            break;
#endif
                        default:
                            state.ui_screen = SETTINGS_RADIO;
                    }
                    // If ENTER or ESC are pressed, exit edit mode, R_OFFSET
                    // and the boot PIN are managed separately
                    bool ownEnter = (ui_state.menu_selected == R_OFFSET);
#ifdef CONFIG_BOOT_PIN
                    ownEnter = ownEnter
                            || (ui_state.menu_selected == R_BOOT_PIN);
#endif
#ifdef CONFIG_QTH_GRID
                    ownEnter = ownEnter
                            || (ui_state.menu_selected == R_LOCATOR);
#endif
                    if((!ownEnter && msg.keys & KEY_ENTER) || msg.keys & KEY_ESC)
                        ui_state.edit_mode = false;
                }
                else if(msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
                    _ui_menuUp(settings_radio_num);
                else if(msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
                    _ui_menuDown(settings_radio_num);
                else if((msg.keys & KEY_ENTER)
                        && (ui_state.menu_selected == R_TX_INHIBIT))
                {
                    // On and off with ENTER, no edit mode
                    state.settings.txInhibit = !state.settings.txInhibit;
                    *sync_rtx = true;
                    vp_beep(state.settings.txInhibit ? BEEP_FUNCTION_LATCH_ON
                                                     : BEEP_FUNCTION_LATCH_OFF,
                            LONG_BEEP);
                }
                else if(msg.keys & KEY_ENTER) {
                    ui_state.edit_mode = true;
                    // If we are entering R_OFFSET clear temp offset
                    if (ui_state.menu_selected == R_OFFSET)
                        ui_state.new_offset = 0;
#ifdef CONFIG_BOOT_PIN
                    if (ui_state.menu_selected == R_BOOT_PIN)
                        _ui_pinClear();
#endif
#ifdef CONFIG_QTH_GRID
                    if (ui_state.menu_selected == R_LOCATOR)
                        _ui_textInputReset(ui_state.new_callsign,
                                           sizeof(ui_state.new_callsign));
#endif
                    // Reset input position
                    ui_state.input_position = 0;
                }
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_SETTINGS);
                break;
#ifdef CONFIG_DMR_TX
            // DMR Settings
            case SETTINGS_DMR:
                _ui_fsm_dmrSettings(msg);
                break;
#endif
#ifdef CONFIG_TETRA
            // TETRA Settings: ENTER turns the option picked on or off
            case SETTINGS_TETRA:
                // Group filter or priority being typed: digits, * between
                // prefixes, UP or DOWN deletes the last character, ENTER
                // keeps it (none if empty), ESC leaves it as it was
                if(ui_state.edit_mode
                   && ((ui_state.menu_selected == T_GROUP_FILTER)
                       || (ui_state.menu_selected == T_GROUP_PRIO)))
                {
                    char *b = ui_state.tetra_filter_buf;
                    size_t len = strlen(b);
                    if(msg.keys & KEY_ENTER)
                    {
                        char *kept = state.tetra_filter;
                        if(ui_state.menu_selected == T_GROUP_PRIO)
                        {
                            tetraStatus_setGroupPriority(b);
                            tetraStatus_groupPriority(state.tetra_prio);
                            kept = state.tetra_prio;
                        }
                        else
                        {
                            tetraStatus_setGroupFilter(b);
                            tetraStatus_groupFilter(state.tetra_filter);
                        }
                        ui_state.edit_mode = false;
                        vp_beep(kept[0] ? BEEP_FUNCTION_LATCH_ON
                                        : BEEP_FUNCTION_LATCH_OFF,
                                LONG_BEEP);
                    }
                    else if(msg.keys & KEY_ESC)
                        ui_state.edit_mode = false;
                    else if(msg.keys & (KEY_UP | KEY_DOWN))
                    {
                        if(len > 0)
                            b[len - 1] = '\0';
                    }
                    else if(msg.keys & KEY_STAR)
                    {
                        if(len > 0 && b[len - 1] != ' '
                           && len < sizeof(ui_state.tetra_filter_buf) - 1)
                        {
                            b[len] = ' ';
                            b[len + 1] = '\0';
                        }
                    }
                    else if(input_isNumberPressed(msg) && !msg.long_press)
                    {
                        if(len < sizeof(ui_state.tetra_filter_buf) - 1)
                        {
                            b[len] = (char)('0' + input_getPressedNumber(msg));
                            b[len + 1] = '\0';
                        }
                    }
                }
                else if(msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
                    _ui_menuUp(settings_tetra_num);
                else if(msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
                    _ui_menuDown(settings_tetra_num);
                else if(msg.keys & KEY_ENTER)
                {
                    switch(ui_state.menu_selected)
                    {
                        case T_ROAM:
                            _ui_setTetraRoam(!state.settings.tetraRoam);
                            break;
#ifdef CONFIG_TETRA_AFC
                        case T_AFC:
                            _ui_setTetraAfc(state.settings.tetraAfcOff);
                            break;
#endif
                        case T_LATE_CALLS:
                            _ui_setTetraLateCalls(!tetraStatus_lateCalls());
                            break;
                        case T_ENCRYPTED:
                            _ui_setTetraEncrypted(
                                !tetraStatus_playEncrypted());
                            break;
                        case T_TONES:
                            _ui_setTetraTones(!tetraSpeech_tones());
                            break;
                        case T_LIP_REQ:
                            _ui_setTetraLipHide(!tetraSds_hideLipOther());
                            break;
                        case T_GROUP_FILTER:
                            // Typed from the filter as it is
                            tetraStatus_groupFilter(ui_state.tetra_filter_buf);
                            ui_state.edit_mode = true;
                            break;
                        case T_GROUP_PRIO:
                            tetraStatus_groupPriority(
                                ui_state.tetra_filter_buf);
                            ui_state.edit_mode = true;
                            break;
                        case T_UL_DEMOD:
                            _ui_setTetraUlTrack(
                                !state.settings.tetraUlTrack);
                            break;
                        default:
                            break;
                    }
                }
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_SETTINGS);
                break;
#endif
#ifdef CONFIG_M17
            // M17 Settings
            case SETTINGS_M17:
                if(ui_state.edit_mode)
                {
                    switch (ui_state.menu_selected)
                    {
                        case M17_CALLSIGN:
                            // Handle text input for M17 callsign
                            if(msg.keys & KEY_ENTER)
                            {
                                _ui_textInputConfirm(ui_state.new_callsign);
                                // Save selected callsign and disable input mode
                                strncpy(state.settings.callsign, ui_state.new_callsign, 10);
                                ui_state.edit_mode = false;
                                vp_announceBuffer(&currentLanguage->callsign,
                                                  false, true, state.settings.callsign);
                            }
                            else if(msg.keys & KEY_ESC)
                            {
                                // Discard selected callsign and disable input mode
                                ui_state.edit_mode = false;
                                vp_announceBuffer(&currentLanguage->callsign,
                                                  false, true, state.settings.callsign);
                            }
                            else if(msg.keys & KEY_UP || msg.keys & KEY_DOWN ||
                                     msg.keys & KEY_LEFT || msg.keys & KEY_RIGHT)
                            {
                                _ui_textInputDel(ui_state.new_callsign);
                            }
                            else if(input_isCharPressed(msg))
                            {
                                _ui_textInputKeypad(ui_state.new_callsign, 9, msg, true);
                            }
                            else if (msg.long_press && (msg.keys & KEY_F1) && (state.settings.vpLevel > vpBeep))
                            {
                                vp_announceBuffer(&currentLanguage->callsign,
                                                  true, true, ui_state.new_callsign);
                                f1Handled=true;
                            }
                            break;
                        case M17_METATEXT:
                            // Handle text input for the M17 meta text
                            if(msg.keys & KEY_ENTER)
                            {
                                _ui_textInputConfirm(ui_state.new_meta_text);
                                // Save selected message and disable input mode
                                strncpy(state.settings.M17_meta_text, ui_state.new_meta_text, 52);
                                ui_state.edit_meta_text = false;
                                ui_state.edit_mode = false;
                                vp_announceBuffer(&currentLanguage->metaText,
                                                  false, true, state.settings.M17_meta_text);
                            }
                            else if(msg.keys & KEY_ESC)
                            {
                                // Discard selected message and disable input mode
                                ui_state.edit_meta_text = false;
                                ui_state.edit_mode = false;
                                vp_announceBuffer(&currentLanguage->metaText,
                                                  false, true, state.settings.M17_meta_text);
                            }
                            else if(msg.keys & KEY_UP || msg.keys & KEY_DOWN ||
                                     msg.keys & KEY_LEFT || msg.keys & KEY_RIGHT)
                            {
                                _ui_textInputDel(ui_state.new_meta_text);
                            }
                            else if(input_isCharPressed(msg))
                            {
                                _ui_textInputKeypad(ui_state.new_meta_text, 52, msg, false);
                            }
                            else if (msg.long_press && (msg.keys & KEY_F1) && (state.settings.vpLevel > vpBeep))
                            {
                                vp_announceBuffer(&currentLanguage->metaText,
                                                  true, true, ui_state.new_meta_text);
                                f1Handled=true;
                            }
                            break;
                        case M17_CAN:
                            if(msg.keys & KEY_DOWN || msg.keys & KNOB_LEFT)
                                _ui_changeM17Can(-1);
                            else if(msg.keys & KEY_UP || msg.keys & KNOB_RIGHT)
                                _ui_changeM17Can(+1);
                            else if(msg.keys & KEY_ENTER)
                                ui_state.edit_mode = !ui_state.edit_mode;
                            else if(msg.keys & KEY_ESC)
                                ui_state.edit_mode = false;
                            break;
                        case M17_CAN_RX:
                            if(msg.keys & KEY_LEFT || msg.keys & KEY_RIGHT ||
                                (ui_state.edit_mode &&
                                 (msg.keys & KEY_DOWN || msg.keys & KNOB_LEFT ||
                                  msg.keys & KEY_UP || msg.keys & KNOB_RIGHT)))
                            {
                                state.settings.m17_can_rx =
                                    !state.settings.m17_can_rx;
                            }
                            else if(msg.keys & KEY_ENTER)
                                ui_state.edit_mode = !ui_state.edit_mode;
                            else if(msg.keys & KEY_ESC)
                                ui_state.edit_mode = false;
                    }
                }
                else
                {
                    if(msg.keys & KEY_ENTER)
                    {
                        // Enable edit mode
                        ui_state.edit_mode = true;

                        // If callsign input, reset text input variables
                        if(ui_state.menu_selected == M17_CALLSIGN)
                        {
                            _ui_textInputReset(ui_state.new_callsign,
                                    sizeof(ui_state.new_callsign));
                            vp_announceBuffer(&currentLanguage->callsign,
                                            true, true, ui_state.new_callsign);
                        }
                        // If message input, reset text input variables
                        if(ui_state.menu_selected == M17_METATEXT)
                        {
                            //   ui_state.edit_mode = false;
                            ui_state.edit_meta_text = true;
                            _ui_textInputReset(ui_state.new_meta_text,
                                    sizeof(ui_state.new_meta_text));
                            vp_announceBuffer(&currentLanguage->metaText,
                                            true, true, ui_state.new_meta_text);
                        }
                    }
                    else if(msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
                        _ui_menuUp(settings_m17_num);
                    else if(msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
                        _ui_menuDown(settings_m17_num);
                    else if((msg.keys & KEY_RIGHT) && (ui_state.menu_selected == M17_CAN))
                            _ui_changeM17Can(+1);
                    else if((msg.keys & KEY_LEFT)  && (ui_state.menu_selected == M17_CAN))
                            _ui_changeM17Can(-1);
                    else if(msg.keys & KEY_ESC)
                    {
                        *sync_rtx = true;
                        _ui_menuBack(MENU_SETTINGS);
                    }
                }
                break;
#endif
            case SETTINGS_FM:
                if (ui_state.edit_mode)
                {
                    if (msg.keys & KEY_ESC)
                        ui_state.edit_mode = false;

                    switch (ui_state.menu_selected)
                    {
                        case CTCSS_Tone:
                            if (msg.keys & KEY_DOWN || msg.keys & KNOB_LEFT)
                            {
                                if (state.channel.fm.txTone == 0)
                                {
                                    state.channel.fm.txTone =
                                        CTCSS_FREQ_NUM - 1;
                                }
                                else
                                {
                                    state.channel.fm.txTone--;
                                }
                            }
                            else if (msg.keys & KEY_UP || msg.keys & KNOB_RIGHT)
                            {
                                state.channel.fm.txTone++;
                            } else if (msg.keys & KEY_ENTER) {
                                ui_state.edit_mode = false;
                            }
                            state.channel.fm.txTone %= CTCSS_FREQ_NUM;
                            state.channel.fm.rxTone = state.channel.fm.txTone;
                            *sync_rtx = true;
                            break;
                        case CTCSS_Enabled:
                            if (msg.keys & KEY_DOWN || msg.keys & KNOB_LEFT)
                            {
                                _ui_handleToneSelectScroll(true);
                            } else if (msg.keys & KEY_UP || msg.keys & KNOB_RIGHT)
                            {
                                _ui_handleToneSelectScroll(false);
                            } else if (msg.keys & KEY_ENTER) {
                                ui_state.edit_mode = false;
                            }

                            *sync_rtx = true;
                            break;
                    }
                }
                else if (msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
                    _ui_menuUp(settings_fm_num);
                else if (msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
                    _ui_menuDown(settings_fm_num);
                else if (msg.keys & KEY_ENTER)
                    ui_state.edit_mode = !ui_state.edit_mode;
                else if (msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_SETTINGS);
                else if (msg.keys & KEY_ENTER)
                    ui_state.edit_mode = !ui_state.edit_mode;
                else if (msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_SETTINGS);
                break;

            case SETTINGS_ACCESSIBILITY:
                if(msg.keys & KEY_LEFT || (ui_state.edit_mode &&
                   (msg.keys & KEY_DOWN || msg.keys & KNOB_LEFT)))
                {
                    switch(ui_state.menu_selected)
                    {
                        case A_MACRO_LATCH:
                            _ui_changeMacroLatch(false);
                            break;
                        case A_LEVEL:
                            _ui_changeVoiceLevel(-1);
                            break;
                        case A_PHONETIC:
                            _ui_changePhoneticSpell(false);
                            break;
                        default:
                            state.ui_screen = SETTINGS_ACCESSIBILITY;
                    }
                }
                else if(msg.keys & KEY_RIGHT || (ui_state.edit_mode &&
                        (msg.keys & KEY_UP || msg.keys & KNOB_RIGHT)))
                {
                    switch(ui_state.menu_selected)
                    {
                        case A_MACRO_LATCH:
                            _ui_changeMacroLatch(true);
                            break;
                        case A_LEVEL:
                            _ui_changeVoiceLevel(1);
                            break;
                        case A_PHONETIC:
                            _ui_changePhoneticSpell(true);
                            break;
                        default:
                            state.ui_screen = SETTINGS_ACCESSIBILITY;
                    }
                }
                else if(msg.keys & KEY_UP || msg.keys & KNOB_LEFT)
                    _ui_menuUp(settings_accessibility_num);
                else if(msg.keys & KEY_DOWN || msg.keys & KNOB_RIGHT)
                    _ui_menuDown(settings_accessibility_num);
                else if(msg.keys & KEY_ENTER)
                    ui_state.edit_mode = !ui_state.edit_mode;
                else if(msg.keys & KEY_ESC)
                    _ui_menuBack(MENU_SETTINGS);
                break;
            case SETTINGS_RESET2DEFAULTS:
                if(! ui_state.edit_mode){
                    //require a confirmation ENTER, then another
                    //edit_mode is slightly misused to allow for this
                    if(msg.keys & KEY_ENTER)
                    {
                        ui_state.edit_mode = true;
                    }
                    else if(msg.keys & KEY_ESC)
                    {
                        _ui_menuBack(MENU_SETTINGS);
                    }
                } else {
                    if(msg.keys & KEY_ENTER)
                    {
                        ui_state.edit_mode = false;
                        state_resetSettingsAndVfo();
#ifdef CONFIG_DISPLAY_THEME
                        _ui_setTheme(state.settings.displayTheme);
#endif
                        _ui_menuBack(MENU_SETTINGS);
                    }
                    else if(msg.keys & KEY_ESC)
                    {
                        ui_state.edit_mode = false;
                        _ui_menuBack(MENU_SETTINGS);
                    }
                }
                break;
#ifdef CONFIG_MESSAGES
            // Messages inbox list, detail view and compose form
            case MESSAGES_LIST:
                _ui_fsmMessagesList(&ui_state, msg);
                break;
            case MESSAGES_DETAIL:
                _ui_fsmMessagesDetail(&ui_state, msg);
                break;
            case MESSAGES_COMPOSE:
                _ui_fsmMessagesCompose(&ui_state, msg);
                break;
#endif
        }

        // Enable Tx only if in MAIN_VFO or MAIN_MEM states
        bool inMemOrVfo = (state.ui_screen == MAIN_VFO) || (state.ui_screen == MAIN_MEM);
        if ((macro_menu == true) || ((inMemOrVfo == false) && (state.pttDisable == false)))
        {
            state.pttDisable = true;
            *sync_rtx = true;
        }
        if (!f1Handled && (msg.keys & KEY_F1) && (state.settings.vpLevel > vpBeep))
        {
            vp_replayLastPrompt();
        }
        else if ((priorUIScreen!=state.ui_screen) && state.settings.vpLevel > vpLow)
        {
            // When we switch to VFO or Channel screen, we need to announce it.
            // Likewise for information screens.
            // All other cases are handled as needed.
            vp_announceScreen(state.ui_screen);
        }
        // generic beep for any keydown if beep is enabled.
        // At vp levels higher than beep, keys will generate voice so no need
        // to beep or you'll get an unwanted click.
        if ((msg.keys &0xffff) && (state.settings.vpLevel == vpBeep))
            vp_beep(BEEP_KEY_GENERIC, SHORT_BEEP);
        // If we exit and re-enter the same menu, we want to ensure it speaks.
        if (msg.keys & KEY_ESC)
            _ui_reset_menu_anouncement_tracking();
    }
    else if(event.type == EVENT_STATUS)
    {
#ifdef CONFIG_TETRA
        // Roaming kept on in the settings; a cell tuned by the roaming:
        // the VFO follows it
        if(state.channel.mode == OPMODE_TETRA)
        {
            _ui_tetraAutoRoam();
            _ui_tetraFollowRoaming(sync_rtx);
        }
#endif
#ifdef CONFIG_GPS
        if ((state.ui_screen == MENU_GPS) &&
            (!vp_isPlaying()) &&
            (state.settings.vpLevel > vpLow) &&
            (!txOngoing && !rtx_rxSquelchOpen()))
        {// automatically read speed and direction changes only!
            enum vpGPSInfoFlags whatChanged = GetGPSDirectionOrSpeedChanged();
            if (whatChanged != vpGPSNone)
                vp_announceGPSInfo(whatChanged);
        }
#endif //            CONFIG_GPS

        // A signal received wakes the screen and keeps it on, unless the
        // display settings say not to (RX Wake off)
        bool rxWake = !state.settings.noRxWake && rtx_rxSquelchOpen();
        if (txOngoing || rxWake || (state.volume != last_state.volume))
        {
            _ui_exitStandby(now);
            return;
        }

#ifdef CONFIG_SPECTRUM
        // Keep the spectrum on screen
        if (state.ui_screen == SPECTRUM)
            return;
#endif

        if (_ui_checkStandby(now - last_event_tick))
        {
            _ui_enterStandby();
        }
    }
}

bool ui_updateGUI()
{
#ifdef CONFIG_SPECTRUM
    // Draw every new sweep
    if((last_state.ui_screen == SPECTRUM) && (standby == false)
       && _ui_spectrumUpdate(&ui_state))
        redraw_needed = true;

    // Listening: the level at the marker, redrawn at most once a second
    // and when it moved enough, the display bus is heard in the audio
    if((last_state.ui_screen == SPECTRUM) && (standby == false)
       && ui_state.spec_listen && !ui_state.spec_listen_wait)
    {
        static long long rssiDrawn;
        long long now = getTick();
        rssi_t rssi   = rtx_getRssi();
        rssi_t diff   = rssi - ui_state.spec_listen_rssi;
        if(((diff >= SPECTRUM_LISTEN_RSSI_DB)
            || (diff <= -SPECTRUM_LISTEN_RSSI_DB))
           && ((now - rssiDrawn) >= SPECTRUM_LISTEN_DRAW_MS))
        {
            ui_state.spec_listen_rssi = rssi;
            rssiDrawn     = now;
            redraw_needed = true;
        }
    }
#endif

#ifdef CONFIG_FM_BROADCAST
    // Redraw when the station or a seek moves; the signal figures at most
    // every 3 s and if they moved enough: the display bus is heard as
    // clicks in the broadcast audio
    if((last_state.ui_screen == FM_RADIO) && (standby == false))
    {
        static long long fmDrawn;
        struct rtxBroadcast bc;
        const struct rtxBroadcast *s = &ui_state.fm_shown;
        rtx_broadcastRead(&bc);
        int drssi = (int)bc.rssi - (int)s->rssi;
        int dsnr = (int)bc.snr - (int)s->snr;
        if((bc.freq != s->freq) || (bc.station != s->station)
           || (bc.seek != s->seek))
            redraw_needed = true;
        else if(((drssi > 3) || (drssi < -3) || (dsnr > 1) || (dsnr < -1))
                && (getTick() - fmDrawn >= 3000))
            redraw_needed = true;
        if(redraw_needed)
            fmDrawn = getTick();
    }
#endif

    if(redraw_needed == false)
        return false;

    if(!layout_ready)
    {
        _ui_calculateLayout(&layout);
        layout_ready = true;
    }
    // Draw current GUI page
    switch(last_state.ui_screen)
    {
        // VFO main screen
        case MAIN_VFO:
            _ui_drawMainVFO(&ui_state);
            break;
        // VFO frequency input screen
        case MAIN_VFO_INPUT:
            _ui_drawMainVFOInput(&ui_state);
            break;
        // MEM main screen
        case MAIN_MEM:
            _ui_drawMainMEM(&ui_state);
            break;
        // Top menu screen
        case MENU_TOP:
            _ui_drawMenuTop(&ui_state);
            break;
        // Zone menu screen
        case MENU_BANK:
            _ui_drawMenuBank(&ui_state);
            break;
        // Channel menu screen
        case MENU_CHANNEL:
            _ui_drawMenuChannel(&ui_state);
            break;
        // Contacts menu screen
        case MENU_CONTACTS:
            _ui_drawMenuContacts(&ui_state);
            break;
#ifdef CONFIG_GPS
        // GPS menu screen
        case MENU_GPS:
            _ui_drawMenuGPS();
            break;
#endif
        // Settings menu screen
        case MENU_SETTINGS:
            _ui_drawMenuSettings(&ui_state);
            break;
        // Flash backup and restore screen
        case MENU_BACKUP_RESTORE:
            _ui_drawMenuBackupRestore(&ui_state);
            break;
        // Flash backup screen
        case MENU_BACKUP:
            _ui_drawMenuBackup(&ui_state);
            break;
        // Flash restore screen
        case MENU_RESTORE:
            _ui_drawMenuRestore(&ui_state);
            break;
        // Info menu screen
        case MENU_INFO:
            _ui_drawMenuInfo(&ui_state);
            break;
        // About menu screen
        case MENU_ABOUT:
            _ui_drawMenuAbout(&ui_state);
            break;
#ifdef CONFIG_RTC
        // Time&Date settings screen
        case SETTINGS_TIMEDATE:
            _ui_drawSettingsTimeDate();
            break;
        // Time&Date settings screen, edit mode
        case SETTINGS_TIMEDATE_SET:
            _ui_drawSettingsTimeDateSet(&ui_state);
            break;
#endif
        // Display settings screen
        case SETTINGS_DISPLAY:
            _ui_drawSettingsDisplay(&ui_state);
            break;
#ifdef CONFIG_GPS
        // GPS settings screen
        case SETTINGS_GPS:
            _ui_drawSettingsGPS(&ui_state);
            break;
#endif
#ifdef CONFIG_M17
        // M17 settings screen
        case SETTINGS_M17:
            _ui_drawSettingsM17(&ui_state);
            break;
#endif
#ifdef CONFIG_DMR_TX
        // DMR settings screen
        case SETTINGS_DMR:
            _ui_drawSettingsDmr(&ui_state);
            break;
#endif
        // FM settings screen
        case SETTINGS_FM:
            _ui_drawSettingsFM(&ui_state);
            break;
#ifdef CONFIG_TETRA
        // TETRA settings screen
        case SETTINGS_TETRA:
            _ui_drawSettingsTetra(&ui_state);
            break;
#endif
#ifdef CONFIG_BOOT_PIN
        // Power-on code screen
        case BOOT_PIN:
            _ui_drawBootPin();
            break;
#endif
        case SETTINGS_ACCESSIBILITY:
            _ui_drawSettingsAccessibility(&ui_state);
            break;
        // Screen to support resetting Settings and VFO to defaults
        case SETTINGS_RESET2DEFAULTS:
            _ui_drawSettingsReset2Defaults(&ui_state);
            break;
        // Screen to set frequency offset and step
        case SETTINGS_RADIO:
            _ui_drawSettingsRadio(&ui_state);
            break;
        // Low battery screen
        case LOW_BAT:
            _ui_drawLowBatteryScreen();
            break;
#ifdef CONFIG_SPECTRUM
        // Spectrum screen
        case SPECTRUM:
            _ui_drawSpectrum(&ui_state);
            break;
#endif
#ifdef CONFIG_UI_SAVE_CHANNEL
        // Save VFO screen
        case CHANNEL_SAVE:
            _ui_drawChannelSave(&ui_state);
            break;
#endif
#ifdef CONFIG_FM_BROADCAST
        // Broadcast FM screen
        case FM_RADIO:
            _ui_drawFmRadio(&ui_state);
            break;
#endif
#ifdef CONFIG_MESSAGES
        // Messages inbox list view
        case MESSAGES_LIST:
            _ui_drawMessagesList(&ui_state);
            break;
        // Messages detail view
        case MESSAGES_DETAIL:
            _ui_drawMessagesDetail(&ui_state);
            break;
        // Messages compose screen
        case MESSAGES_COMPOSE:
            _ui_drawMessagesCompose(&ui_state);
            break;
#endif
    }

    // If MACRO menu is active draw it
    if(macro_menu)
    {
        _ui_drawDarkOverlay();
        _ui_drawMacroMenu(&ui_state);
    }

    redraw_needed = false;
    return true;
}

bool ui_pushEvent(const uint8_t type, const uint32_t data)
{
    uint8_t newHead = (evQueue_wrPos + 1) % MAX_NUM_EVENTS;

    // Queue is full
    if(newHead == evQueue_rdPos) return false;

    // Preserve atomicity when writing the new element into the queue.
    event_t event;
    event.type    = type;
    event.payload = data;

    evQueue[evQueue_wrPos] = event;
    evQueue_wrPos = newHead;

    return true;
}

void ui_terminate()
{
#ifdef CONFIG_SPECTRUM
    // Not to save the VFO settings replaced while listening on the spectrum
    bool sync_rtx;
    _ui_spectrumListenStop(&sync_rtx);
#endif
}
