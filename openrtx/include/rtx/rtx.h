/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 * 
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef RTX_H
#define RTX_H

#include "core/datatypes.h"
#include <stddef.h>
#include <stdint.h>
#include "core/cps.h"
#include <pthread.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t opMode;         /**< Operating mode (FM, DMR, ...) */

    uint8_t bandwidth  : 2; /**< Channel bandwidth              */
    uint8_t txDisable  : 1; /**< Hard channel TX lockout        */
    uint8_t pttDisable : 1; /**< PTT/voice TX gate              */
    uint8_t scan       : 1; /**< Scan enabled                   */
    uint8_t opStatus   : 2; /**< Operating status (OFF, ...)    */
    uint8_t            : 1; /**< Padding to 8 bits              */

    freq_t rxFrequency;     /**< RX frequency, in Hz           */
    freq_t txFrequency;     /**< TX frequency, in Hz           */

    uint32_t txPower;       /**< TX power, in mW               */
    uint8_t sqlLevel;       /**< Squelch opening level         */

    uint16_t rxToneEn : 1;  /**< RX CTC/DCS tone enable        */
    uint16_t rxTone   : 15; /**< RX CTC/DCS tone               */

    uint16_t txToneEn : 1;  /**< TX CTC/DCS tone enable        */
    uint16_t txTone   : 15; /**< TX CTC/DCS tone               */

    bool toneEn;

    uint8_t can     : 4; /**< M17 Channel Access Number     */
    uint8_t canRxEn : 1; /**< M17 Check CAN on RX           */
    uint8_t         : 3;

    char source_address[10];      /**< M17 call source address    */
    char destination_address[10]; /**< M17 call routing address   */
    bool invertRxPhase;           /**< M17 RX phase inversion     */
    bool lsfOk;                   /**  M17 LSF is valid           */
    char M17_dst[10];             /**  M17 LSF destination        */
    char M17_src[10];             /**  M17 LSF source             */
    char M17_link[10];            /**  M17 LSF traffic originator */
    char M17_refl[10];            /**  M17 LSF reflector module   */
    char M17_meta_text[53];       /**< M17 Meta Text              */
} rtxStatus_t;

/**
 * \enum bandwidth Enumeration type defining the current rtx bandwidth.
 */
enum bandwidth {
    BW_12_5 = 0, /**< 12.5kHz bandwidth */
    BW_25 = 1    /**< 25kHz bandwidth   */
};

/**
 * \enum opmode Enumeration type defining the current rtx operating mode.
 */
enum opmode
{
    OPMODE_NONE = 0,        /**< No opMode selected */
    OPMODE_FM   = 1,        /**< Analog FM          */
    OPMODE_DMR  = 2,        /**< DMR                */
    OPMODE_M17  = 3,        /**< M17                */
    OPMODE_TETRA = 4,       /**< TETRA (receive)    */
    OPMODE_AM   = 5,        /**< Analog AM (receive) */
    OPMODE_ACARS = 6,       /**< ACARS data on AM (receive) */
    OPMODE_AIS  = 7,        /**< AIS data on FM (receive) */
    OPMODE_NXDN = 8         /**< NXDN48 (receive) */
};

/**
 * \enum opstatus Enumeration type defining the current rtx operating status.
 */
enum opstatus {
    OFF = 0, /**< OFF          */
    RX = 1,  /**< Receiving    */
    TX = 2   /**< Transmitting */
};

/**
 * \enum pktStatus Enumeration type describing the status of a data packet.
 */
enum pktStatus {
    PKT_STATUS_IDLE,      /**< No operation in progress */
    PKT_STATUS_SUBMITTED, /**< Acquired by the rtx subsystem; descriptor
                           *   fields must not be modified by the
                           *   application layer until status transitions
                           *   to DONE or ERROR. */
    PKT_STATUS_DONE,      /**< RX/TX done */
    PKT_STATUS_ERROR,     /**< RX/TX error */
};

/**
 * Data packet descriptor
 */
struct pktDesc {
    enum pktStatus status;
    void *buffer;
    size_t size;
    ssize_t res;
};

/**
 * Initialise rtx stage.
 * @param m: pointer to the mutex protecting the shared configuration data
 * structure.
 */
void rtx_init(pthread_mutex_t *m);

/**
 * Shut down rtx stage
 */
void rtx_terminate();

/**
 * Post a new RTX configuration on the internal message queue. Data structure
 * \b must be protected by the same mutex whose pointer has been passed as a
 * parameter to rtx_init(). This driver only copies its content into the internal
 * data structure, eventual garbage collection has to be performed by caller.
 * @param cfg: pointer to a structure containing the new RTX configuration.
 */
void rtx_configure(const rtxStatus_t *cfg);

/**
 * Obtain a read-only pointer to the RTX driver's internal status data
 * structure. The pointer is valid for the lifetime of the process.
 * Callers must not write through it.  No copy is made; suitable for
 * use on threads with small stacks (e.g. the embedded RTX thread).
 * @return pointer to the RTX driver's internal status data structure.
 */
const rtxStatus_t *rtx_getStatus();

/**
 * High-level code is in charge of calling this function periodically, since it
 * contains all the RTX management functionalities.
 */
void rtx_task();

/**
 * Get current RSSI in dBm.
 * @return RSSI value in dBm.
 */
rssi_t rtx_getRssi();

/**
 * Get current status of the RX squelch. This function is thread-safe and can
 * be called also from threads other than the one running the RTX task.
 * @return true if RX squelch is open.
 */
bool rtx_rxSquelchOpen();

/** Most points in a spectrum sweep */
#define RTX_SPECTRUM_MAX_POINTS 160

/**
 * Sweep a frequency range measuring the RSSI, for a spectrum view, until
 * rtx_spectrumStop(). The current operating mode is suspended meanwhile:
 * no audio, no transmission. A new range replaces the previous one. Only on
 * radios building the spectrum view (CONFIG_SPECTRUM).
 *
 * @param start: first frequency, in Hz.
 * @param step: distance between the points, in Hz.
 * @param points: number of points, at most RTX_SPECTRUM_MAX_POINTS.
 */
void rtx_spectrumStart(freq_t start, freq_t step, size_t points);

/**
 * Stop the spectrum sweep and resume the current operating mode.
 */
void rtx_spectrumStop();

/**
 * Get the last complete sweep of the range given to rtx_spectrumStart().
 * Thread-safe.
 *
 * @param rssi: RSSI of each point in dBm, RTX_SPECTRUM_MAX_POINTS entries.
 * @return number of sweeps completed so far, 0 if none of this range yet.
 */
uint32_t rtx_spectrumRead(rssi_t *rssi);

/**
 * Broadcast FM receiver state, see rtx_broadcastRead().
 */
struct rtxBroadcast {
    freq_t freq;   /**< Tuned, in Hz (moves while seeking) */
    uint8_t rssi;  /**< Chip units, 0 to 255 */
    uint8_t snr;   /**< Chip units, 0 to 15 */
    bool station;  /**< A station is tuned */
    int8_t seek;   /**< Seeking up (1), down (-1), or not (0) */
};

/**
 * Play broadcast FM in place of the current operating mode, which is
 * suspended, or retune or change the volume. Thread-safe. Only on radios
 * with a broadcast receiver (CONFIG_FM_BROADCAST).
 *
 * @param freq: frequency in Hz, 87.5 to 108 MHz.
 * @param volume: 0 to 15.
 */
void rtx_broadcastStart(freq_t freq, uint8_t volume);

/**
 * Seek the next station up (1) or down (-1) from the current frequency,
 * wrapping around the band; 0 stops a seek.
 */
void rtx_broadcastSeek(int8_t dir);

/**
 * Stop broadcast FM and resume the current operating mode.
 */
void rtx_broadcastStop();

/**
 * Get the broadcast receiver state. Thread-safe.
 */
void rtx_broadcastRead(struct rtxBroadcast *out);

/**
 * Submit a packet reception request.
 *
 * @param packet: pointer to packet descriptor.
 * @return zero on success a negative error code otherwise.
 */
int rtx_addPacketRx(struct pktDesc *packet);

/**
 * Submit a packet transmission request.
 *
 * @param packet: pointer to packet descriptor.
 * @return zero on success a negative error code otherwise.
 */
int rtx_addPacketTx(struct pktDesc *packet);

#ifdef __cplusplus
}
#endif

#endif /* RTX_H */
