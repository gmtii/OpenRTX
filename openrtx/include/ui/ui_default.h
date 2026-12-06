/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 * 
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef UI_DEFAULT_H
#define UI_DEFAULT_H

#include <stdbool.h>
#include "core/state.h"
#include "core/graphics.h"
#include "interfaces/keyboard.h"
#include <stdint.h>
#include "core/event.h"
#include "hwconfig.h"
#include "core/ui.h"
#include "core/messages.h"

// Maximum menu entry length
#define MAX_ENTRY_LEN 21
// Frequency digits
#define FREQ_DIGITS 7
// Time & Date digits
#define TIMEDATE_DIGITS 10
// Max number of UI events
#define MAX_NUM_EVENTS 16
#ifdef CONFIG_UI_SAVE_CHANNEL
// Memory slots the CPS can hold, each in its place
#define SAVE_MAX_CHANNELS 128
// Banks: the first pages of memory slots, 0 to 9, as the number keys pick
#define SAVE_BANKS 10
#endif

enum uiScreen
{
    MAIN_VFO = 0,
    MAIN_VFO_INPUT,
    MAIN_MEM,
    MODE_VFO,
    MODE_MEM,
    MENU_TOP,
    MENU_BANK,
    MENU_CHANNEL,
    MENU_CONTACTS,
    MENU_GPS,
    MENU_SETTINGS,
    MENU_BACKUP_RESTORE,
    MENU_BACKUP,
    MENU_RESTORE,
    MENU_INFO,
    MENU_ABOUT,
    SETTINGS_TIMEDATE,
    SETTINGS_TIMEDATE_SET,
    SETTINGS_DISPLAY,
    SETTINGS_GPS,
    SETTINGS_RADIO,
    SETTINGS_M17,
    SETTINGS_DMR,
    SETTINGS_FM,
    SETTINGS_ACCESSIBILITY,
    SETTINGS_RESET2DEFAULTS,
    LOW_BAT,
    SPECTRUM,
    CHANNEL_SAVE,
    FM_RADIO,
    SETTINGS_TETRA,
    BOOT_PIN,
    MESSAGES_LIST,
    MESSAGES_DETAIL,
    MESSAGES_COMPOSE,
};

/* DMR pages of the VFO screen */
enum dmrPage
{
    DMR_PAGE_MAIN = 0,
    DMR_PAGE_INFO,     // Reception: network, slots, demodulator, decoding
    DMR_PAGE_SITE,     // Trunked site: rest channel, busy ones, neighbours
    DMR_PAGE_STATIONS, // Stations heard with an LRRP position, radar
    DMR_PAGE_NUM
};

/* TETRA pages of the VFO screen */
enum tetraPage
{
    TETRA_PAGE_MAIN = 0,
    TETRA_PAGE_CELL,
    TETRA_PAGE_SDS,
    TETRA_PAGE_GROUPS,
    TETRA_PAGE_RADIOS,
    TETRA_PAGE_CALLS,
    TETRA_PAGE_DEBUG,
    TETRA_PAGE_NEIGHBOURS,
    TETRA_PAGE_SCOPE,
    TETRA_PAGE_MAP,
    TETRA_PAGE_NUM
};

/* Points of the spectrum screen */
#define SPECTRUM_POINTS 80

// Fixed ranges of the AIS and DMR radar, after the automatic one
#define UI_RADAR_RANGES 7

enum SetRxTx
{
    SET_RX = 0,
    SET_TX
};

// This enum is needed to have item numbers that match
// menu elements even if some elements may be missing (GPS)
enum menuItems
{
    M_BANK = 0,
    M_CHANNEL,
    M_CONTACTS,
#ifdef CONFIG_GPS
    M_GPS,
#endif
#ifdef CONFIG_MESSAGES
    M_MESSAGES,
#endif
    M_SETTINGS,
    M_INFO,
    M_ABOUT
};

enum settingsItems
{
    S_DISPLAY = 0,
#ifdef CONFIG_RTC
    S_TIMEDATE,
#endif
#ifdef CONFIG_GPS
    S_GPS,
#endif
    S_RADIO,
#ifdef CONFIG_M17
    S_M17,
#endif
#ifdef CONFIG_DMR_TX
    S_DMR,
#endif
#ifdef CONFIG_TETRA
    S_TETRA,
#endif
    S_FM,
    S_ACCESSIBILITY,
    S_RESET2DEFAULTS,
};

enum backupRestoreItems
{
    BR_BACKUP = 0,
    BR_RESTORE
};

enum displayItems
{
#ifdef CONFIG_SCREEN_BRIGHTNESS
    D_BRIGHTNESS = 0,
#endif
#ifdef CONFIG_SCREEN_CONTRAST
    D_CONTRAST,
#endif
    D_TIMER,
    D_BATTERY,
    D_RX_WAKE,
#ifdef CONFIG_DISPLAY_THEME
    D_THEME,
#endif
};

#ifdef CONFIG_GPS
enum settingsGPSItems
{
    G_ENABLED = 0,
#ifdef CONFIG_RTC
    G_SET_TIME,
    G_TIMEZONE
#endif
};
#endif

enum settingsAccessibilityItems
{
    A_MACRO_LATCH = 0,
    A_LEVEL,
    A_PHONETIC,
};

enum settingsRadioItems
{
    R_OFFSET,
    R_DIRECTION,
    R_STEP,
#ifdef CONFIG_BOOT_PIN
    R_BOOT_PIN,
#endif
    R_TX_INHIBIT,
#ifdef CONFIG_QTH_GRID
    R_LOCATOR,
#endif
};

#ifdef CONFIG_TETRA
enum settingsTetraItems
{
    T_ROAM = 0,
#ifdef CONFIG_TETRA_AFC
    T_AFC,
#endif
    T_LATE_CALLS,
    T_ENCRYPTED,
    T_TONES,
    T_LIP_REQ,
    T_GROUP_FILTER,
    T_GROUP_PRIO,
    T_UL_DEMOD,
};
#endif

enum settingsM17Items
{
    M17_CALLSIGN = 0,
    M17_METATEXT,
    M17_CAN,
    M17_CAN_RX
};

#ifdef CONFIG_DMR_TX
enum settingsDmrItems
{
    DMR_S_ID = 0,
    DMR_S_DST,
    DMR_S_CALL,
    DMR_S_CC,
    DMR_S_SLOT,
    DMR_S_POLARITY
};
#endif

enum settingsFMItems
{
    CTCSS_Tone,
    CTCSS_Enabled
};

/**
 * Struct containing a set of positions and sizes that get
 * calculated for the selected display size.
 * Using these parameters make the UI automatically adapt
 * To displays of different sizes
 */
typedef struct layout_t
{
    uint16_t hline_h;
    uint16_t top_h;
    uint16_t line1_h;
    uint16_t line2_h;
    uint16_t line3_h;
    uint16_t line3_large_h;
    uint16_t line4_h;
    uint16_t menu_h;
    uint16_t bottom_h;
    uint16_t bottom_pad;
    uint16_t status_v_pad;
    uint16_t horizontal_pad;
    uint16_t text_v_offset;
    point_t top_pos;
    point_t line1_pos;
    point_t line2_pos;
    point_t line3_pos;
    point_t line3_large_pos;
    point_t line4_pos;
    point_t bottom_pos;
    fontSize_t top_font;
    symbolSize_t top_symbol_size;
    fontSize_t line1_font;
    symbolSize_t line1_symbol_size;
    fontSize_t line2_font;
    symbolSize_t line2_symbol_size;
    fontSize_t line3_font;
    symbolSize_t line3_symbol_size;
    fontSize_t line3_large_font;
    fontSize_t line4_font;
    symbolSize_t line4_symbol_size;
    fontSize_t bottom_font;
    fontSize_t input_font;
    fontSize_t menu_font;
    fontSize_t message_font;
} layout_t;

/**
 * This structs contains state variables internal to the
 * UI that need to be kept between executions of the UI
 * This state does not need to be saved on device poweroff
 */
typedef struct ui_state_t
{
    // Index of the currently selected menu entry
    uint8_t menu_selected;
    // If true we can change a menu entry value with UP/DOWN
    bool edit_mode;
    bool input_locked;
    // Variables used for VFO input
    uint8_t input_number;
    uint16_t input_position;
    uint8_t input_set;
    long long last_keypress;
    freq_t new_rx_frequency;
    freq_t new_tx_frequency;
    char new_rx_freq_buf[14];
    char new_tx_freq_buf[14];
    size_t m17_meta_text_scroll_position;
    long long m17_meta_text_last_scroll_tick;
    char new_meta_text[53];
    bool edit_meta_text;
#ifdef CONFIG_RTC
    // Variables used for Time & Date input
    datetime_t new_timedate;
    char new_date_buf[9];
    char new_time_buf[9];
#endif
    char new_callsign[10];
    freq_t new_offset;
#ifdef CONFIG_DMR_TX
    // DMR ID or talkgroup being typed in the DMR settings
    uint32_t new_dmr_number;
#endif
    // Which state to return to when we exit menu
    uint8_t last_main_state;
#if defined(CONFIG_UI_NO_KEYBOARD)
    uint8_t macro_menu_selected;
#endif // UI_NO_KEYBOARD
#ifdef CONFIG_ACARS
    // ACARS message page on the VFO screen (*), message shown
    bool acars_page;
    uint8_t acars_sel;
#endif
#ifdef CONFIG_AIS
    // AIS station page on the VFO screen (*), station shown
    bool ais_page;
    uint8_t ais_sel;
#endif
#ifdef CONFIG_DMR_RX
    // DMR pages on the VFO screen (*): DMR_PAGE_*, and the station shown
    // on the position page
    uint8_t dmr_page;
    uint8_t dmr_sel;
#endif
#if defined(CONFIG_AIS) || defined(CONFIG_DMR_RX) || defined(CONFIG_TETRA)
    // Radar view of the AIS or DMR station page (ENTER), and its range (#),
    // also of the TETRA map page; 0 for the smallest one holding every
    // station
    bool radar;
    uint8_t radar_range;
#endif
#ifdef CONFIG_UI_SAVE_CHANNEL
    // Save VFO screen: # pressed once on a memory, again deletes it
    bool save_delete_armed;
    // Memory list opened with P1 from the main screen: ESC goes back there
    bool memories_quick;
#endif
#ifdef CONFIG_TETRA
    // TETRA page on the VFO screen, cycled with *: main, diagnostics, SDS
    uint8_t tetra_page;
    // SDS, groups and radios pages: entry picked, 0 the most recent
    uint8_t tetra_sds_sel;
    // Neighbours page: # pressed, a scan on release unless held for roaming
    bool tetra_hash_held;
    // Cells tuned by roaming that the VFO followed
    uint32_t tetra_roam_seen;
    // Settings > TETRA > Group filter or Group priority: the prefixes
    // being typed
    char tetra_filter_buf[16];
#ifdef CONFIG_BOOT_PIN
    // Power-on code: digits typed (asked, or set in Settings > Radio), the
    // wrong codes in a row, the end of the wait after three, and whether
    // the last one was wrong
    char pin_buf[5];
    uint8_t pin_len;
    uint8_t pin_fails;
    long long pin_wait_until;
    bool pin_wrong;
#endif
#endif
#ifdef CONFIG_SPECTRUM
    // Spectrum screen: range swept, marker point, sweeps drawn
    freq_t spec_start;
    freq_t spec_step;
    uint8_t spec_span;
    uint8_t spec_marker;
    uint32_t spec_sweeps;
    // Centre frequency being typed (5 opens it): digits so far
    bool spec_input;
    uint8_t spec_digits;
    char spec_input_buf[8];
    // Listening to the marker (2): sweep paused, NFM with the squelch open.
    // The range and the VFO settings it replaces, put back by 2 again
    freq_t spec_prev_centre;
    freq_t spec_prev_rx;
    uint8_t spec_prev_span;
    uint8_t spec_prev_mode;
    uint8_t spec_prev_bw;
    uint8_t spec_prev_sql;
    bool spec_prev_tone;
    bool spec_listen;
    bool spec_listen_wait; // Zoomed sweep not complete yet
    rssi_t spec_listen_rssi; // Level last drawn
#endif
#ifdef CONFIG_FM_BROADCAST
    // Broadcast FM screen (MONI + #): station, volume 0-15, frequency
    // being typed (digits, tenths of MHz)
    freq_t fm_freq;
    uint8_t fm_volume;
    bool fm_input;
    uint8_t fm_digits;
    char fm_input_buf[6];
    struct rtxBroadcast fm_shown; // State last drawn
#endif
    // Sequence number of the message currently highlighted in
    // MESSAGES_LIST, pinned the same way as messages_detail_seq below: a
    // keypress can be processed many UI-loop ticks after the frame the
    // user saw, and a new message arriving in between shifts every later
    // entry's index (newest-first sort), which would otherwise make
    // ENTER act on the wrong row. 0 means "not yet pinned" (screen just
    // entered); UINT32_MAX means the virtual "New Message" row.
    uint32_t messages_list_seq;
    // Sequence number of the message pinned in MESSAGES_DETAIL. Using the
    // sequence (rather than a snapshot index) means the detail view keeps
    // showing the same message across a snapshot rebuild even if its
    // position shifts; see messages_findBySequence().
    uint32_t messages_detail_seq;
    // Body scroll offset (pixels) and its current maximum in MESSAGES_DETAIL.
    int16_t detail_scroll;
    int16_t detail_scroll_max;
    char compose_recipient[MSG_ADDR_MAX_LEN];
    // Compose draft, MSG_BODY_MAX_LEN bytes on the heap rather than paid
    // for statically: allocated when the compose screen is entered and
    // freed when it is left, so it is non-NULL exactly while ui_screen ==
    // MESSAGES_COMPOSE.
    char *compose_body;
    uint8_t compose_focus;
    bool compose_editing;
    bool compose_body_editing;
    bool compose_is_reply;
}
ui_state_t;

extern layout_t layout;
extern state_t last_state;
extern bool    macro_latched;
extern const char *menu_items[];
extern const char *settings_items[];
extern const char *display_items[];
#ifdef CONFIG_DISPLAY_THEME
extern const char *display_theme_values[];
#endif
extern const char *settings_gps_items[];
extern const char *settings_radio_items[];
extern const char *settings_m17_items[];
extern const char *settings_fm_items[];
extern const char * settings_accessibility_items[];
extern const char *backup_restore_items[];
extern const char *info_items[];
extern const char *authors[];
extern const uint8_t menu_num;
extern const uint8_t settings_num;
extern const uint8_t display_num;
extern const uint8_t settings_gps_num;
extern const uint8_t settings_radio_num;
extern const uint8_t settings_m17_num;
#ifdef CONFIG_DMR_TX
extern const char *settings_dmr_items[];
extern const uint8_t settings_dmr_num;
#endif
extern const uint8_t settings_fm_num;
#ifdef CONFIG_TETRA
extern const char *settings_tetra_items[];
extern const uint8_t settings_tetra_num;
#endif
extern const uint8_t settings_accessibility_num;
extern const uint8_t backup_restore_num;
extern const uint8_t info_num;
extern const uint8_t author_num;
extern const color_t color_black;
extern const color_t color_grey;
extern const color_t color_white;
extern const color_t yellow_fab413;

#endif /* UI_DEFAULT_H */
