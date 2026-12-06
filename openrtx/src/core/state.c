/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 * 
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "core/ui.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "core/event.h"
#include "core/state.h"
#include "core/battery.h"
#include "hwconfig.h"
#include "interfaces/platform.h"
#include "interfaces/nvmem.h"
#include "interfaces/delays.h"
#ifdef CONFIG_NVM_SAVE_ON_CHANGE
#include "core/crc.h"
#endif
#include "core/graphics.h"

state_t state;
pthread_mutex_t state_mutex;
static long long int lastUpdate = 0;

// Commonly used frequency steps, expressed in Hz
const uint32_t freq_steps[] = { 1000,  5000,  6250,  10000, 12500,
                                15000, 20000, 25000, 50000, 100000 };
const size_t n_freq_steps = sizeof(freq_steps) / sizeof(freq_steps[0]);

void state_init()
{
    pthread_mutex_init(&state_mutex, NULL);

    /*
     * Try loading settings from nonvolatile memory and default to sane values
     * in case of failure.
     */
    if (nvm_readSettings(&state.settings) < 0) {
        state.settings = default_settings;
    }

    /*
     * Try loading VFO configuration from nonvolatile memory and default to sane
     * values in case of failure.
     */
    if (nvm_readVfoChannelData(&state.channel) < 0) {
        state.channel = cps_getDefaultChannel();
    }

#ifdef CONFIG_DMR_TX
    if (nvm_readDmrSettings(&state.dmr_settings) < 0)
        state.dmr_settings = default_dmr_settings;
#endif
#ifdef CONFIG_TETRA_AFC
    if (nvm_readTetraAfc(&state.tetra_afc) < 0)
        state.tetra_afc = 0;
#endif
#ifdef CONFIG_BOOT_PIN
    if (nvm_readBootPin(&state.boot_pin) < 0)
        state.boot_pin = BOOT_PIN_OFF;
    // The UI asks for it before anything else (see ui_init())
    state.boot_locked = (state.boot_pin != BOOT_PIN_OFF);
#endif
#ifdef CONFIG_QTH_GRID
    if (nvm_readQthGrid(state.qth_grid) < 0) {
        strncpy(state.qth_grid, CONFIG_QTH_GRID, sizeof(state.qth_grid) - 1);
        state.qth_grid[sizeof(state.qth_grid) - 1] = '\0';
    }
#endif
#ifdef CONFIG_DISPLAY_THEME
    if (nvm_readNightBrightness(&state.night_brightness) < 0)
        state.night_brightness = DISPLAY_NIGHT_BRIGHTNESS;
    state.sun_brightness = 100;
#endif
#ifdef CONFIG_TETRA
    if (nvm_readTetraFilter(state.tetra_filter, state.tetra_prio) < 0) {
        state.tetra_filter[0] = '\0';
        state.tetra_prio[0] = '\0';
    }
#endif

/*
     * Initialise remaining fields
     */
#ifdef CONFIG_RTC
    state.time = platform_getCurrentTime();
#endif
    state.v_bat = platform_getVbat();
    state.charge = battery_getCharge(state.v_bat);
    state.rssi = -127.0f;
    state.volume = platform_getVolumeLevel();

    state.channel_index = 0; // Set default channel index (it is 0-based)
    state.bank_enabled = false;
    state.rtxStatus = RTX_OFF;
    state.emergency = false;
    state.pttDisable = false;
    state.step_index = 4; // Default frequency step 12.5kHz

    // Force brightness field to be in range 0 - 100
    if (state.settings.brightness > 100) {
        state.settings.brightness = 100;
    }

    // A theme this firmware does not know: the normal one
    if (state.settings.displayTheme >= GFX_THEME_COUNT)
        state.settings.displayTheme = GFX_THEME_NORMAL;
}

void state_terminate()
{
    // Never store a brightness of 0 to avoid booting with a black screen
    if (state.settings.brightness == 0) {
        state.settings.brightness = 5;
    }

    nvm_writeSettingsAndVfo(&state.settings, &state.channel);
#ifdef CONFIG_DMR_TX
    nvm_writeDmrSettings(&state.dmr_settings);
#endif
#ifdef CONFIG_TETRA_AFC
    nvm_writeTetraAfc(state.tetra_afc);
#endif
#ifdef CONFIG_BOOT_PIN
    nvm_writeBootPin(state.boot_pin);
#endif
#ifdef CONFIG_QTH_GRID
    nvm_writeQthGrid(state.qth_grid);
#endif
#ifdef CONFIG_DISPLAY_THEME
    nvm_writeNightBrightness(state.night_brightness);
#endif
#ifdef CONFIG_TETRA
    nvm_writeTetraFilter(state.tetra_filter, state.tetra_prio);
#endif
    pthread_mutex_destroy(&state_mutex);
}

#ifdef CONFIG_NVM_SAVE_ON_CHANGE
/*
 * Settings and VFO (and the DMR settings and TETRA frequency correction)
 * saved some seconds after they last changed, also where the radio is not
 * turned off normally: battery removed or flat. From SP5WWP's c62/tetra
 * branch (7387a75b). Only what changed is written, a failed save is tried
 * again a minute later.
 */
#define SAVE_CHECK_MS 1000
#define SAVE_DELAY_MS 5000
#define SAVE_RETRY_MS 60000

static uint32_t savedCrc;   /* What is stored, or was loaded at boot */
static uint32_t pendingCrc; /* Changed contents waiting to settle */
static long long pendingSince;
static long long lastCheck;
static bool crcKnown;

static void saveOnChange()
{
    long long now = getTick();
    if ((now - lastCheck) < SAVE_CHECK_MS)
        return;
    lastCheck = now;

    settings_t settings;
    channel_t vfo;
    pthread_mutex_lock(&state_mutex);
    settings = state.settings;
    vfo = state.channel;
#ifdef CONFIG_DMR_TX
    dmrSettings_t dmr = state.dmr_settings;
#endif
#ifdef CONFIG_TETRA_AFC
    int16_t afc = state.tetra_afc;
#endif
#ifdef CONFIG_BOOT_PIN
    uint16_t pin = state.boot_pin;
#endif
#ifdef CONFIG_QTH_GRID
    char qth[sizeof(state.qth_grid)];
    memcpy(qth, state.qth_grid, sizeof(qth));
#endif
#ifdef CONFIG_DISPLAY_THEME
    uint8_t night = state.night_brightness;
#endif
#ifdef CONFIG_TETRA
    char tfilt[sizeof(state.tetra_filter)];
    char tprio[sizeof(state.tetra_prio)];
    memcpy(tfilt, state.tetra_filter, sizeof(tfilt));
    memcpy(tprio, state.tetra_prio, sizeof(tprio));
#endif
    pthread_mutex_unlock(&state_mutex);

    // Never store a brightness of 0, as in state_terminate()
    if (settings.brightness == 0)
        settings.brightness = 5;

    uint32_t crc = ((uint32_t)crc_ccitt(&settings, sizeof(settings)) << 16)
                 | crc_ccitt(&vfo, sizeof(vfo));
#ifdef CONFIG_DMR_TX
    crc ^= crc_ccitt(&dmr, sizeof(dmr)) * 2654435761u;
#endif
#ifdef CONFIG_TETRA_AFC
    crc ^= (uint16_t)afc * 40503u;
#endif
#ifdef CONFIG_BOOT_PIN
    crc ^= ((uint32_t)pin + 1) * 2246822519u;
#endif
#ifdef CONFIG_QTH_GRID
    crc ^= (uint32_t)crc_ccitt(qth, sizeof(qth)) * 3266489917u;
#endif
#ifdef CONFIG_DISPLAY_THEME
    crc ^= ((uint32_t)night + 1) * 374761393u;
#endif
#ifdef CONFIG_TETRA
    crc ^= (uint32_t)crc_ccitt(tfilt, sizeof(tfilt)) * 668265263u;
    crc ^= (uint32_t)crc_ccitt(tprio, sizeof(tprio)) * 2246822519u;
#endif
    if (!crcKnown) {
        savedCrc = pendingCrc = crc;
        crcKnown = true;
        return;
    }
    if (crc == savedCrc)
        return;
    if (crc != pendingCrc) {
        pendingCrc = crc;
        pendingSince = now;
        return;
    }
    if ((now - pendingSince) < SAVE_DELAY_MS)
        return;

    int ret = nvm_writeSettingsAndVfo(&settings, &vfo);
#ifdef CONFIG_DMR_TX
    if (ret == 0)
        ret = nvm_writeDmrSettings(&dmr);
#endif
#ifdef CONFIG_TETRA_AFC
    if (ret == 0)
        ret = nvm_writeTetraAfc(afc);
#endif
#ifdef CONFIG_BOOT_PIN
    if (ret == 0)
        ret = nvm_writeBootPin(pin);
#endif
#ifdef CONFIG_QTH_GRID
    if (ret == 0)
        ret = nvm_writeQthGrid(qth);
#endif
#ifdef CONFIG_DISPLAY_THEME
    if (ret == 0)
        ret = nvm_writeNightBrightness(night);
#endif
#ifdef CONFIG_TETRA
    if (ret == 0)
        ret = nvm_writeTetraFilter(tfilt, tprio);
#endif
    if (ret == 0)
        savedCrc = crc;
    else
        pendingSince = now + SAVE_RETRY_MS - SAVE_DELAY_MS;
}
#endif

void state_task()
{
    // Update radio state once every 100ms
    if ((getTick() - lastUpdate) < 100)
        return;

    lastUpdate = getTick();

    pthread_mutex_lock(&state_mutex);

    /*
     * Low-pass filtering with a time constant of 10s when updated at 1Hz
     * Original computation: state.v_bat = 0.02*vbat + 0.98*state.v_bat
     * Peak error is 18mV when input voltage is 49mV.
     *
     * NOTE: GD77 and DM-1801 already have an hardware low-pass filter on the
     * vbat pin. Adding also the digital one seems to cause more troubles than
     * benefits.
     */
    uint16_t vbat = platform_getVbat();
#if defined(PLATFORM_GD77) || defined(PLATFORM_DM1801)
    state.v_bat = vbat;
#else
    state.v_bat -= (state.v_bat * 2) / 100;
    state.v_bat += (vbat * 2) / 100;
#endif

    /*
     * Update volume level, as a 50% average between previous value and a new
     * read of the knob position. This gives a good reactivity while preventing
     * the volume level to jitter when the knob is not being moved.
     */
    uint16_t vol = platform_getVolumeLevel() + state.volume;
    state.volume = vol / 2;

    state.charge = battery_getCharge(state.v_bat);
    state.rssi = rtx_getRssi();

#ifdef CONFIG_RTC
    state.time = platform_getCurrentTime();
#endif

    pthread_mutex_unlock(&state_mutex);

#ifdef CONFIG_NVM_SAVE_ON_CHANGE
    saveOnChange();
#endif

    ui_pushEvent(EVENT_STATUS, 0);
}

void state_resetSettingsAndVfo()
{
    state.settings = default_settings;
    state.channel = cps_getDefaultChannel();
#ifdef CONFIG_DMR_TX
    state.dmr_settings = default_dmr_settings;
#endif
}

uint8_t *state_brightness()
{
#ifdef CONFIG_DISPLAY_THEME
    switch (state.settings.displayTheme) {
        case GFX_THEME_NIGHT:
            return &state.night_brightness;
        case GFX_THEME_SUN:
            return &state.sun_brightness;
        default:
            break;
    }
#endif
    return &state.settings.brightness;
}
