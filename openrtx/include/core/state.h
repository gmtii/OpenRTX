/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 * 
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef STATE_H
#define STATE_H

#include "core/datatypes.h"
#include "core/settings.h"
#include <pthread.h>
#include <stdbool.h>
#include "core/cps.h"
#include "core/gps.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Part of this structure has been commented because the corresponding
 * functionality is not yet implemented.
 * Uncomment once the related feature is ready
 */
typedef struct {
    uint8_t devStatus;
    datetime_t time;
    uint16_t v_bat;
    uint8_t charge;
    rssi_t rssi;
    uint8_t volume;

    uint8_t ui_screen;
    uint8_t tuner_mode;

    uint16_t channel_index;
    channel_t channel;
    channel_t vfo_channel;
    bool bank_enabled;
    uint16_t bank;
    uint8_t rtxStatus;
    bool tone_enabled;

    bool emergency;
    settings_t settings;
#ifdef CONFIG_DMR_TX
    dmrSettings_t dmr_settings;
#endif
#ifdef CONFIG_TETRA_AFC
    int16_t tetra_afc; // TETRA frequency correction learned, Hz
#endif
#ifdef CONFIG_BOOT_PIN
    uint16_t boot_pin; // Code asked at power on, 0-9999, BOOT_PIN_OFF none
    bool boot_locked;  // Waiting for it: no reception, no transmission
#endif
#ifdef CONFIG_QTH_GRID
    char qth_grid[8]; // Own Maidenhead locator, 4 or 6 characters, or ""
#endif
#ifdef CONFIG_DISPLAY_THEME
    uint8_t night_brightness; // Backlight in the night theme, saved
    uint8_t sun_brightness;   // Backlight in the sun theme, 100 when set
#endif
#ifdef CONFIG_TETRA
    char tetra_filter[16]; // TETRA group filter: prefixes, "" for none
    char tetra_prio[16];   // TETRA group priority: prefixes, "" for none
#endif
    gps_t gps_data;
    bool gps_set_time;
    bool gpsDetected;
    bool backup_eflash;
    bool restore_eflash;
    bool pttDisable;
    uint8_t step_index;
} state_t;

extern const uint32_t freq_steps[];
extern const size_t n_freq_steps;

enum TunerMode {
    VFO = 0,
    CH,
    SCAN,
    CHSCAN,
};

enum RtxStatus {
    RTX_OFF = 0,
    RTX_RX,
    RTX_TX,
};

enum DeviceStatus {
    PWROFF = 0,
    STARTUP,
    RUNNING,
    DATATRANSFER,
    SHUTDOWN,
};

extern state_t state;
extern pthread_mutex_t state_mutex;

/**
 * Initialise radio state mutex and radio state variable, reading the
 * informations from device drivers.
 */
void state_init();

/**
 * Terminate the radio state saving persistent settings to flash and destroy
 * the state mutex.
 */
void state_terminate();

/**
 * Update radio state fetching data from device drivers.
 */
void state_task();

/**
 * Reset the fields of radio state containing user settings and VFO channel.
 */
void state_resetSettingsAndVfo();

/**
 * The backlight level of the screen theme in use (settings.displayTheme):
 * the brightness setting, or the one of the night or sun theme. Changing
 * the brightness changes the one this points to.
 *
 * @return the level, 0 to 100.
 */
uint8_t *state_brightness();

#ifdef __cplusplus
} // extern "C"
#endif

#endif /* STATE_H */
