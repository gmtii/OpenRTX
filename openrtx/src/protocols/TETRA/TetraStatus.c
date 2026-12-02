/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <tetra/tetra.h>
#include "interfaces/delays.h"
#include "protocols/TETRA/TetraCell.h"
#include "protocols/TETRA/TetraHeard.h"
#include "protocols/TETRA/TetraScan.h"
#include "protocols/TETRA/TetraSds.h"
#include "protocols/TETRA/TetraSpeech.h"
#include "protocols/TETRA/TetraStatus.h"
#include "protocols/TETRA/TetraTones.h"
#ifdef __ZEPHYR__
#include <zephyr/sys/printk.h>
#define CALL_PRINT printk
#else
#define CALL_PRINT printf
#endif

/* A call is shown this long after its last activity, if no release is seen */
#define CALL_TIMEOUT_MS 10000
#define VOICE_TIMEOUT_MS 1000

static pthread_mutex_t statusMutex = PTHREAD_MUTEX_INITIALIZER;
static struct tetraStatus status; /* Under statusMutex */
static long long lastCall;        /* Tick of the last call activity */
static long long lastVoice;       /* Tick of the last traffic slot */

/*
 * Two clear calls at once, on two timeslots: only one is played, else
 * their speech frames interleave in the one decoder and the audio jumps
 * between them. The first one heard holds its timeslot until it is
 * released, or has been silent for LOCK_RELEASE_MS (longer than the pause
 * between two overs); the other one's slots are skipped and its
 * signalling leaves the call card alone. A call of a higher group priority
 * (tetraStatus_setGroupPriority()) takes the timeslot over at once.
 */
#define LOCK_RELEASE_MS 4000
#define OTHER_SHOWN_MS 2000
static uint8_t lockTn;      /* Timeslot played, 0 none */
static uint8_t lockRank;    /* Its call's priority, see prioRank() */
static long long lockLast;  /* Tick of its last speech slot */
static long long lastOther; /* Tick of the last slot of a second call */

static bool lockHeld(long long now)
{
    return (lockTn != 0) && (now - lockLast <= LOCK_RELEASE_MS);
}

/*
 * Calls whose signalling was received, to tell which call a traffic slot
 * belongs to. libtetra matches traffic to its calls by usage marker only,
 * and in promiscuous mode passes on unmatched traffic flagged clear: it
 * would play air-encrypted calls, whose signalling it cannot read, as
 * noise. As on the ESP32-P4 SDR, a slot belongs to a call by its usage
 * marker or by the timeslots of the call's channel allocation.
 */
#define MAX_CALLS 4
/* A call is forgotten this long after its last signalling, if no release */
#define KNOWN_CALL_TIMEOUT_MS 60000

/*
 * Traffic of a call whose set-up was not heard, as the calls under way when
 * the radio tunes in: its speech frames tell. Clear speech passes their CRC,
 * air-encrypted traffic is noise to the decoder and passes the 8 parity
 * bits of a full slot about once in 256. After this many full slots in a
 * row passing it on a timeslot, the call is taken as clear and played. A
 * half slot (its first half stolen) has only 4 parity bits: it neither
 * counts nor breaks the run.
 */
#define LEARN_SLOTS 3
static uint8_t learnRun[5]; /* Per timeslot 1..4; under statusMutex */
/*
 * Off by default: end-to-end encrypted speech is encrypted before the
 * channel coding, so it passes the speech CRC as clear speech does, and
 * would be played as noise when its set-up was missed. Under statusMutex.
 */
static bool learnOn;

/*
 * Play the encrypted calls too, and those whose encryption is not known:
 * end-to-end encrypted speech plays as noise, air-encrypted traffic as
 * near silence. Off by default; under statusMutex.
 */
static bool playEncrypted;

/*
 * Uplink: whether the last call signalling a radio sent flagged
 * encryption (U-SETUP, U-TX-DEMAND), and when; the uplink traffic does not
 * tell. Under statusMutex.
 */
#define UL_CIPHER_MS 30000
static bool ulEncrypted;
static long long ulCipherAt;

struct knownCall {
    bool used;
    bool learned; /* Its set-up not heard: taken as clear from its speech */
    bool cipherKnown; /* A set-up or connect told whether it is encrypted */
    uint16_t id;
    uint8_t usageMarker; /* 0 if unknown */
    uint8_t timeslots;   /* Bit 0 = TN1, 0 if unknown */
    bool encrypted;
    bool data;
    uint32_t dst;   /* Called group or radio, 0 if unknown */
    bool group;     /* dst is a group */
    long long last; /* Tick of the last signalling */
};

/* Groups whose calls only are played, none for all; under statusMutex */
static uint32_t selected[TETRA_SELECTED_MAX];
static int nSelected;

/* Groups whose calls are never played; under statusMutex */
static uint32_t excluded[TETRA_EXCLUDED_MAX];
static int nExcluded;

/* Prefixes of group numbers, as text; under statusMutex */
struct prefixList {
    char p[TETRA_FILTER_MAX][TETRA_FILTER_LEN];
    int n;
};

/* Group filter: the groups it takes are left out */
static struct prefixList filter;
/* Group priority: in a list of concurrent calls, the first prefix first */
static struct prefixList prio;

/* Under statusMutex: the first prefix of a list a group's number starts
 * with, -1 if none */
static int prefixFind(const struct prefixList *l, uint32_t gssi)
{
    if (l->n == 0 || gssi == 0)
        return -1;
    char num[12];
    snprintf(num, sizeof(num), "%lu", (unsigned long)gssi);
    for (int i = 0; i < l->n; i++) {
        if (strncmp(num, l->p[i], strlen(l->p[i])) == 0)
            return i;
    }
    return -1;
}

static bool prefixMatch(uint32_t gssi)
{
    return prefixFind(&filter, gssi) >= 0;
}

/* Under statusMutex: the priority of a call to a group, 0 the highest;
 * TETRA_FILTER_MAX, the lowest, for any other call */
static uint8_t prioRank(uint32_t gssi)
{
    int i = prefixFind(&prio, gssi);
    return (i < 0) ? TETRA_FILTER_MAX : (uint8_t)i;
}

/* Under statusMutex */
static int findIn(const uint32_t *set, int n, uint32_t gssi)
{
    for (int i = 0; i < n; i++) {
        if (set[i] == gssi)
            return i;
    }
    return -1;
}

static int findExcluded(uint32_t gssi)
{
    return findIn(excluded, nExcluded, gssi);
}

static int findSelected(uint32_t gssi)
{
    return findIn(selected, nSelected, gssi);
}

/* Under statusMutex: take a group out of a set, if it is there */
static void removeFrom(uint32_t *set, int *n, uint32_t gssi)
{
    int i = findIn(set, *n, gssi);
    if (i >= 0)
        set[i] = set[--*n];
}

/* Under statusMutex: whether a group is left out by the exclusions or the
 * group filter; a group selected never is by the filter */
static bool groupOut(uint32_t gssi)
{
    if (gssi == 0)
        return false;
    if (findExcluded(gssi) >= 0)
        return true;
    return findSelected(gssi) < 0 && prefixMatch(gssi);
}

/* Under statusMutex: whether a clear call to a group or unit is left out,
 * by the groups selected, the exclusions or the group filter */
static bool leftOut(uint32_t dst, bool group)
{
    if (nSelected > 0 && (!group || findSelected(dst) < 0))
        return true;
    return group && groupOut(dst);
}

static struct knownCall calls[MAX_CALLS]; /* Under statusMutex */

/*
 * Call tones: the set-up of a call that would be played (speech, clear or
 * encrypted ones played, through the group selection and exclusions) gets
 * its tone, the priority one from priority 12 (pre-emptive, emergency);
 * the release of that call gets its own. Under statusMutex.
 */
#define PRIORITY_TONE 12
static uint16_t tonedCall;
static bool toned;

/* Under statusMutex */
static void callTone(const struct tetra_call *c)
{
    if (c->what == TETRA_CALL_SETUP) {
        if ((toned && c->call_id == tonedCall) || c->circuit_type != 0
            || (c->encrypted && !playEncrypted)
            || leftOut(c->dst_ssi, c->group))
            return;
        tonedCall = c->call_id;
        toned = true;
        tetraSpeech_tone((c->priority >= PRIORITY_TONE) ? TETRA_TONE_PRIORITY
                                                        : TETRA_TONE_SETUP);
    } else if (c->what == TETRA_CALL_RELEASE && toned
               && c->call_id == tonedCall) {
        toned = false;
        tetraSpeech_tone(TETRA_TONE_RELEASED);
    }
}

/*
 * A clear call set up on another carrier of the cell is followed there, one
 * at a time, until it is released, its traffic stops, or the burst
 * synchronisation is lost. Under statusMutex.
 */
#define FOLLOW_IDLE_MS 3000
/* Until the first traffic slot after the change: the demodulator may have to
 * start afresh on the new carrier first */
#define FOLLOW_ACQUIRE_MS 6000

static struct {
    bool active;
    uint16_t carrier;
    uint16_t callId;
    uint8_t usageMarker;
    uint8_t rank;          /* Its priority, see prioRank() */
    int32_t offsetHz;      /* From the main carrier */
    long long lastTraffic; /* May be in the future, see followCall() */
} follow;

static void countCalls(void)
{
    status.knownCalls = 0;
    for (int i = 0; i < MAX_CALLS; i++) {
        if (calls[i].used)
            status.knownCalls++;
    }
}

/**
 * Update the known calls with call signalling.
 */
static void trackCall(const struct tetra_call *c)
{
    struct knownCall *k = NULL;
    for (int i = 0; i < MAX_CALLS; i++) {
        if (calls[i].used && calls[i].id == c->call_id)
            k = &calls[i];
    }

    if (c->what == TETRA_CALL_RELEASE) {
        if (k != NULL) {
            CALL_PRINT("TETRA call %u released\n", c->call_id);
            k->used = false;
        }
        countCalls();
        return;
    }

    bool isNew = (k == NULL);
    if (isNew) {
        /* A free entry, else the call with the oldest signalling */
        k = &calls[0];
        for (int i = 0; i < MAX_CALLS; i++) {
            if (!calls[i].used) {
                k = &calls[i];
                break;
            }
            if (calls[i].last < k->last)
                k = &calls[i];
        }
        memset(k, 0, sizeof(*k));
        k->used = true;
        k->id = c->call_id;
    }

    uint8_t usageMarker = k->usageMarker;
    uint8_t timeslots = k->timeslots;
    if (c->usage_marker != 0)
        k->usageMarker = c->usage_marker;
    if (c->timeslots != 0)
        k->timeslots = c->timeslots;
    k->encrypted |= c->encrypted;
    /* Only a set-up or a connect carries the basic service information
     * with the encryption flag: libtetra skips the encryption control of
     * D-TX GRANTED, so a call first heard by its grant may be end-to-end
     * encrypted with the flag clear */
    if (c->what == TETRA_CALL_SETUP || c->what == TETRA_CALL_CONNECT
        || c->encrypted)
        k->cipherKnown = true;
    k->data = (c->circuit_type != 0);
    if (c->dst_ssi != 0) {
        k->dst = c->dst_ssi;
        k->group = c->group;
    }
    k->last = getTick();

    status.lastCallId = k->id;
    status.lastCallMarker = k->usageMarker;
    status.lastCallSlots = k->timeslots;

    /* A call signalled on a timeslot replaces one taken from its speech
     * there, which could be clear where this one is encrypted */
    for (int i = 0; i < MAX_CALLS; i++) {
        struct knownCall *l = &calls[i];
        if (l != k && l->used && l->learned
            && ((l->timeslots & k->timeslots)
                || (k->usageMarker != 0 && l->usageMarker == k->usageMarker)))
            l->used = false;
    }

    countCalls();
    if (isNew || usageMarker != k->usageMarker || timeslots != k->timeslots)
        CALL_PRINT("TETRA call %u to %lu: usage marker %u, timeslots 0x%x%s\n",
                   k->id, (unsigned long)c->dst_ssi, k->usageMarker,
                   k->timeslots, k->encrypted ? ", encrypted" : "");
}

/**
 * What a known call's traffic is: clear only if a set-up or a connect said
 * so, or its speech did (late calls).
 */
static enum tetraTrafficCall callKind(const struct knownCall *k)
{
    if (k->encrypted)
        return TETRA_TRAFFIC_ENCRYPTED;
    if (!k->cipherKnown && !k->learned)
        return TETRA_TRAFFIC_UNKNOWN;
    return k->data ? TETRA_TRAFFIC_DATA : TETRA_TRAFFIC_CLEAR;
}

/**
 * Tell which known call a traffic slot belongs to.
 *
 * @param dst: the group it calls, 0 for a call to a radio or unknown.
 */
static enum tetraTrafficCall matchTraffic(const struct tetra_traffic *t,
                                          uint32_t *dst)
{
    *dst = 0;
    if (t->encrypted)
        return TETRA_TRAFFIC_ENCRYPTED;

    long long now = getTick();
    uint8_t slot = (t->time.tn >= 1) ? (uint8_t)(1u << (t->time.tn - 1)) : 0;
    for (int i = 0; i < MAX_CALLS; i++) {
        struct knownCall *k = &calls[i];
        if (!k->used)
            continue;
        if (now - k->last > KNOWN_CALL_TIMEOUT_MS) {
            k->used = false;
            continue;
        }
        bool marker = (k->usageMarker != 0)
                   && (k->usageMarker == t->usage_marker);
        if (marker || (k->timeslots & slot)) {
            /* No signalling keeps a call taken from its speech: its
             * traffic does */
            if (k->learned)
                k->last = now;
            *dst = k->group ? k->dst : 0;
            return callKind(k);
        }
    }

    /* libtetra matched it to a call of its own: as the call known here by
     * its identifier; one not known here is not known to be clear */
    if (t->call_id != 0) {
        for (int i = 0; i < MAX_CALLS; i++) {
            if (calls[i].used && calls[i].id == t->call_id) {
                *dst = calls[i].group ? calls[i].dst : 0;
                return callKind(&calls[i]);
            }
        }
    }

    return TETRA_TRAFFIC_UNKNOWN;
}

/**
 * Traffic of no known call: count the full slots in a row whose speech
 * passed the CRC on its timeslot, and once there are LEARN_SLOTS of them
 * take the call as clear, by its timeslot and usage marker. Under
 * statusMutex.
 *
 * @param good: speech frames of the slot passing the CRC.
 * @return true if the call is now known as clear.
 */
static bool learnClear(const struct tetra_traffic *t, int good)
{
    uint8_t tn = t->time.tn;
    if (tn < 1 || tn > 4)
        return false;
    if (good <= 0) {
        learnRun[tn] = 0;
        return false;
    }
    if (good < 2)
        return false;
    if (++learnRun[tn] < LEARN_SLOTS)
        return false;
    learnRun[tn] = 0;

    /* A call known on the slot, its encryption not known: taken as clear */
    const uint8_t slot = (uint8_t)(1u << (tn - 1));
    for (int i = 0; i < MAX_CALLS; i++) {
        struct knownCall *l = &calls[i];
        if (l->used && !l->encrypted
            && ((l->timeslots & slot)
                || (l->usageMarker != 0
                    && l->usageMarker == t->usage_marker))) {
            l->learned = true;
            l->last = getTick();
            CALL_PRINT("TETRA: clear speech on timeslot %u, call %u "
                       "encryption not heard: played\n", tn, l->id);
            return true;
        }
    }

    /* A free entry, else the call with the oldest signalling */
    struct knownCall *k = &calls[0];
    for (int i = 0; i < MAX_CALLS; i++) {
        if (!calls[i].used) {
            k = &calls[i];
            break;
        }
        if (calls[i].last < k->last)
            k = &calls[i];
    }
    memset(k, 0, sizeof(*k));
    k->used = true;
    k->learned = true;
    k->id = t->call_id;
    k->usageMarker = t->usage_marker;
    k->timeslots = (uint8_t)(1u << (tn - 1));
    k->last = getTick();
    countCalls();
    CALL_PRINT("TETRA: clear speech on timeslot %u, set-up not heard: "
               "played\n", tn);
    return true;
}

/* Under statusMutex */
static void stopFollow(const char *why)
{
    if (follow.active) {
        CALL_PRINT("TETRA back to the main carrier: %s\n", why);
        /* The timeslot played was the followed carrier's */
        lockTn = 0;
    }
    follow.active = false;
}

/**
 * Follow a clear speech call set up on another carrier of the cell.
 * Under statusMutex.
 */
static void followCall(const struct tetra_call *c)
{
    if (c->what == TETRA_CALL_RELEASE) {
        if (follow.active && c->call_id == follow.callId)
            stopFollow("call released");
        return;
    }
    /* A call followed gives way to one of a higher priority only */
    const uint8_t rank = prioRank(c->group ? c->dst_ssi : 0);
    if ((follow.active && (c->call_id == follow.callId || rank >= follow.rank))
        || c->carrier == 0xffff || c->encrypted || c->circuit_type != 0)
        return;
    /* Only a call known to be clear, unless encrypted ones are played */
    if (!playEncrypted) {
        for (int i = 0; i < MAX_CALLS; i++) {
            if (calls[i].used && calls[i].id == c->call_id
                && callKind(&calls[i]) != TETRA_TRAFFIC_CLEAR)
                return;
        }
    }
    /* Another call is being played here: stay with it (see lockTn),
     * unless this one has a higher priority */
    if (lockHeld(getTick()) && rank >= lockRank)
        return;
    /* With groups selected, only their calls; never an excluded
     * group's */
    if (leftOut(c->dst_ssi, c->group))
        return;

    struct tetraCellInfo cell;
    tetraCell_get(&cell);
    if (!cell.sysinfo)
        return;
    /* On the main carrier: back there, if a call of a lower priority is
     * followed */
    if (c->carrier == cell.carrier) {
        if (follow.active)
            stopFollow("a call of a higher priority");
        return;
    }

    if (follow.active)
        CALL_PRINT("TETRA call %u gives way to call %u, priority %u\n",
                   follow.callId, c->call_id, rank + 1);
    /* The timeslot played here, if any, was another call's */
    lockTn = 0;
    follow.active = true;
    follow.rank = rank;
    follow.carrier = c->carrier;
    follow.callId = c->call_id;
    follow.usageMarker = c->usage_marker;
    follow.offsetHz = ((int32_t)c->carrier - (int32_t)cell.carrier) * 25000;
    /* The first traffic gets FOLLOW_ACQUIRE_MS instead of FOLLOW_IDLE_MS */
    follow.lastTraffic = getTick() + (FOLLOW_ACQUIRE_MS - FOLLOW_IDLE_MS);
    CALL_PRINT("TETRA call %u: following it to carrier %u\n", c->call_id,
               c->carrier);
}

uint32_t tetraStatus_followHz(uint32_t mainHz)
{
    pthread_mutex_lock(&statusMutex);
    if (follow.active && getTick() - follow.lastTraffic > FOLLOW_IDLE_MS)
        stopFollow("no traffic");
    uint32_t hz = mainHz;
    if (follow.active)
        hz = (uint32_t)((int32_t)mainHz + follow.offsetHz);
    status.followCarrier = follow.active ? follow.carrier : 0;
    status.followHz = follow.active ? hz : 0;
    pthread_mutex_unlock(&statusMutex);
    return hz;
}

void tetra_getStatus(struct tetraStatus *out)
{
    pthread_mutex_lock(&statusMutex);
    long long now = getTick();
    status.call = status.call && (now - lastCall < CALL_TIMEOUT_MS);
    status.voice = status.call && (now - lastVoice < VOICE_TIMEOUT_MS);
    status.callOther = (lastOther != 0) && (now - lastOther < OTHER_SHOWN_MS);
    *out = status;
    pthread_mutex_unlock(&statusMutex);
}

static void onSds(const struct tetra_sds *s)
{
    struct tetraSds m;
    if (!tetraSds_receive(s, &m))
        return;
    tetraHeard_sds(&m);

    /* Line 1 shows text and status; locations and data are listed only */
    if (m.kind != TETRA_SDS_KIND_TEXT && m.kind != TETRA_SDS_KIND_STATUS)
        return;

    strncpy(status.sds, m.text, sizeof(status.sds) - 1);
    status.sds[sizeof(status.sds) - 1] = '\0';
    status.sdsSrc = m.from;
    status.sdsTime = getTick();
}

static void onCall(const struct tetra_call *c)
{
    /* The release of the call played frees its timeslot */
    if (c->what == TETRA_CALL_RELEASE && lockTn != 0) {
        for (int i = 0; i < MAX_CALLS; i++) {
            if (calls[i].used && calls[i].id == c->call_id
                && (calls[i].timeslots & (1u << (lockTn - 1))))
                lockTn = 0;
        }
    }

    trackCall(c);
    tetraHeard_call(c);
    callTone(c);

    /* Signalling of a second call, on other timeslots than the call being
     * played: listed, but the call card stays on the played one */
    if (lockHeld(getTick()) && (c->timeslots != 0)
        && !(c->timeslots & (1u << (lockTn - 1))))
        return;

    switch (c->what) {
        case TETRA_CALL_RELEASE:
            status.call = false;
            status.talker = 0;
            return;
        case TETRA_CALL_TX_CEASED:
            status.talker = 0;
            break;
        case TETRA_CALL_ALERT:
        case TETRA_CALL_PROCEEDING:
            return;
        default:
            if (c->src_ssi != 0)
                status.talker = c->src_ssi;
            break;
    }
    /* A new call identifier replaces the shown call */
    if (!status.call || c->call_id != status.callId) {
        status.callDst = 0;
        status.callEncrypted = false;
        status.callUnknown = false;
        status.callFiltered = false;
        /* Its timeslot: from its first traffic slot */
        status.lastTrafficTn = 0;
    }
    status.call = true;
    status.callId = c->call_id;
    if (c->dst_ssi != 0) {
        status.callDst = c->dst_ssi;
        status.callGroup = c->group;
    }
    status.callEncrypted |= c->encrypted;
    lastCall = getTick();
}

/* Under statusMutex */
static void ulNote(uint32_t src, uint32_t dst, bool group, uint8_t what)
{
    if (src != 0)
        status.ulSrc = src;
    status.ulDst = dst;
    status.ulGroup = group;
    status.ulWhat = what;
    status.ulTime = getTick();
    if (status.ulPdus < UINT16_MAX)
        status.ulPdus++;
}

/*
 * An event decoded from the uplink: what a radio sends to the cell. The
 * calls on the downlink are tracked by their identifier and timeslots,
 * which the uplink does not always carry: its calls go to the lists of
 * radios, groups and calls heard and to the uplink line, not to the call
 * card. Its clear speech is played as it comes, but for slots with no
 * good speech frame.
 */
static void onUplink(const struct tetra_event *ev)
{
    if (ev->type == TETRA_EV_TRAFFIC) {
        /* Encrypted if air encryption was signalled, or the last call
         * signalling a radio sent, lately, flagged encryption */
        pthread_mutex_lock(&statusMutex);
        bool enc = ev->u.traffic.encrypted
                || (ulEncrypted && getTick() - ulCipherAt < UL_CIPHER_MS);
        bool play = !enc || playEncrypted;
        pthread_mutex_unlock(&statusMutex);
        tetraSpeech_uplinkTraffic(&ev->u.traffic, play ? TETRA_TRAFFIC_CLEAR
                                                 : TETRA_TRAFFIC_ENCRYPTED);
    }

    pthread_mutex_lock(&statusMutex);
    switch (ev->type) {
        case TETRA_EV_CALL: {
            const struct tetra_call *c = &ev->u.call;
            uint8_t what = TETRA_UL_CALL;
            if (c->what == TETRA_CALL_SETUP)
                what = TETRA_UL_SETUP;
            else if (c->what == TETRA_CALL_TX_DEMAND)
                what = TETRA_UL_TX_DEMAND;
            /* Both carry the encryption flag */
            if (c->what == TETRA_CALL_SETUP
                || c->what == TETRA_CALL_TX_DEMAND) {
                ulEncrypted = c->encrypted;
                ulCipherAt = getTick();
            }
            tetraHeard_call(c);
            ulNote(c->src_ssi, c->dst_ssi, c->group, what);
            break;
        }

        case TETRA_EV_SDS:
            onSds(&ev->u.sds);
            ulNote(ev->u.sds.src_ssi, ev->u.sds.dst_ssi, false, TETRA_UL_SDS);
            break;

        case TETRA_EV_TRAFFIC:
            /* One note per second of speech is enough */
            if (status.ulWhat != TETRA_UL_VOICE
                || getTick() - status.ulTime > 1000)
                ulNote(ev->u.traffic.talker_ssi, 0, false, TETRA_UL_VOICE);
            break;

        default:
            break;
    }
    pthread_mutex_unlock(&statusMutex);
}

void tetraStatus_onEvent(void *user, const struct tetra_event *ev)
{
    (void)user;

    if (ev->uplink) {
        onUplink(ev);
        return;
    }

    /* Speech first, outside the status lock */
    enum tetraTrafficCall call = TETRA_TRAFFIC_UNKNOWN;
    /* What a call played as clear was, if encrypted or not known */
    enum tetraTrafficCall playedEnc = TETRA_TRAFFIC_CLEAR;
    /* The call played now is another one, of a higher priority */
    bool preempted = false;
    uint32_t dst = 0;
    if (ev->type == TETRA_EV_TRAFFIC) {
        pthread_mutex_lock(&statusMutex);
        call = matchTraffic(&ev->u.traffic, &dst);
        /* No known call: its speech tells whether it is clear. Decoded
         * outside the lock, as the UI reads the status meanwhile */
        if (call == TETRA_TRAFFIC_UNKNOWN && learnOn) {
            pthread_mutex_unlock(&statusMutex);
            int good = tetraSpeech_probe(&ev->u.traffic);
            pthread_mutex_lock(&statusMutex);
            if (learnClear(&ev->u.traffic, good))
                call = matchTraffic(&ev->u.traffic, &dst);
        }
        /* Encrypted calls played too, if asked: as clear ones from here,
         * the call card still telling */
        if (playEncrypted && (call == TETRA_TRAFFIC_ENCRYPTED
                              || call == TETRA_TRAFFIC_UNKNOWN)) {
            playedEnc = call;
            call = TETRA_TRAFFIC_CLEAR;
        }
        /* Groups selected: only their calls are played; an excluded or
         * filtered group's never are */
        if (call == TETRA_TRAFFIC_CLEAR
            && ((nSelected > 0 && findSelected(dst) < 0) || groupOut(dst)))
            call = TETRA_TRAFFIC_FILTERED;
        /* One clear call at a time, see lockTn; one of a higher priority
         * takes over */
        if (call == TETRA_TRAFFIC_CLEAR) {
            long long now = getTick();
            uint8_t tn = ev->u.traffic.time.tn;
            uint8_t rank = prioRank(dst);
            if (!lockHeld(now) || tn == lockTn) {
                if (lockTn != tn)
                    CALL_PRINT("TETRA: playing timeslot %u\n", tn);
                lockTn = tn;
                lockLast = now;
                lockRank = rank;
            } else if (rank < lockRank) {
                CALL_PRINT("TETRA: timeslot %u, priority %u, takes over "
                           "timeslot %u\n", tn, rank + 1, lockTn);
                lockTn = tn;
                lockLast = now;
                lockRank = rank;
                preempted = true;
            } else {
                call = TETRA_TRAFFIC_OTHER;
            }
        }
        pthread_mutex_unlock(&statusMutex);
        tetraSpeech_traffic(&ev->u.traffic, call);
    }

    pthread_mutex_lock(&statusMutex);
    switch (ev->type) {
        case TETRA_EV_SYNC:
            status.sync = ev->u.sync.locked;
            if (!status.sync) {
                status.call = false;
                stopFollow("synchronisation lost");
            }
            break;

        case TETRA_EV_CELL: {
            const struct tetra_cell *c = ev->u.cell;
            tetraCell_onCell(c);
            status.cell = true;
            status.mcc = c->mcc;
            status.mnc = c->mnc;
            status.colourCode = c->colour_code;
            if (c->have_sysinfo) {
                status.sysinfo = true;
                status.la = c->location_area;
                status.dlFreq = c->dl_freq_hz;
                status.airEncryption = c->air_encryption;
            }
            break;
        }

        case TETRA_EV_CALL:
            onCall(&ev->u.call);
            followCall(&ev->u.call);
            break;

        case TETRA_EV_TRAFFIC: {
            const struct tetra_traffic *t = &ev->u.traffic;
            if (call == TETRA_TRAFFIC_OTHER) {
                /* The second call: noted, the card stays on the first */
                lastOther = getTick();
                break;
            }
            /* The call card goes to the call taking over */
            if (preempted) {
                status.call = false;
                status.talker = 0;
                status.callDst = dst;
                status.callGroup = (dst != 0);
                status.callEncrypted = false;
            }
            if (t->talker_ssi != 0)
                status.talker = t->talker_ssi;
            status.callEncrypted |= (call == TETRA_TRAFFIC_ENCRYPTED)
                                 || (playedEnc == TETRA_TRAFFIC_ENCRYPTED);
            status.callUnknown = (call == TETRA_TRAFFIC_UNKNOWN)
                              || (playedEnc == TETRA_TRAFFIC_UNKNOWN);
            status.callFiltered = (call == TETRA_TRAFFIC_FILTERED);
            status.lastTrafficMarker = t->usage_marker;
            status.lastTrafficTn = t->time.tn;
            if (!status.call)
                status.callId = t->call_id;
            status.call = true;
            lastCall = lastVoice = getTick();
            /* Never earlier: just after a change it is in the future */
            if (follow.active
                && (t->call_id == follow.callId
                    || t->usage_marker == follow.usageMarker)
                && lastVoice > follow.lastTraffic)
                follow.lastTraffic = lastVoice;
            break;
        }

        case TETRA_EV_SDS:
            onSds(&ev->u.sds);
            break;

        case TETRA_EV_MM:
            tetraHeard_mm(ev->u.mm);
            break;

        case TETRA_EV_NETWORK:
            tetraCell_onNetwork(ev->u.network);
            break;

        default:
            break;
    }
    pthread_mutex_unlock(&statusMutex);
}

void tetraStatus_reset(void)
{
    pthread_mutex_lock(&statusMutex);
    memset(&status, 0, sizeof(status));
    memset(calls, 0, sizeof(calls));
    memset(learnRun, 0, sizeof(learnRun));
    toned = false;
    /* A new frequency is a new cell: nothing to follow from the old one */
    memset(&follow, 0, sizeof(follow));
    pthread_mutex_unlock(&statusMutex);
    tetraSds_reset();
    tetraHeard_reset();
    tetraCell_reset();
    tetraScan_reset();
}

void tetraStatus_lostSync(bool overrun)
{
    pthread_mutex_lock(&statusMutex);
    status.sync = false;
    status.resyncs++;
    if (overrun)
        status.overruns++;
    pthread_mutex_unlock(&statusMutex);
}

void tetraStatus_scanDone(void)
{
    pthread_mutex_lock(&statusMutex);
    stopFollow("site scan");
    status.call = false;
    pthread_mutex_unlock(&statusMutex);
}

void tetraStatus_demodRestart(void)
{
    pthread_mutex_lock(&statusMutex);
    status.resyncs++;
    pthread_mutex_unlock(&statusMutex);
}

void tetraStatus_setDemod(unsigned phaseErr, int carrierHz, bool present)
{
    pthread_mutex_lock(&statusMutex);
    status.phaseErr = phaseErr;
    status.carrierHz = carrierHz;
    status.ulPresent = present;
    pthread_mutex_unlock(&statusMutex);
}

void tetraStatus_setUplink(bool on)
{
    pthread_mutex_lock(&statusMutex);
    status.uplinkWanted = on;
    pthread_mutex_unlock(&statusMutex);
}

bool tetraStatus_uplinkWanted(void)
{
    pthread_mutex_lock(&statusMutex);
    bool on = status.uplinkWanted;
    pthread_mutex_unlock(&statusMutex);
    return on;
}

void tetraStatus_uplinkActive(bool on, uint32_t hz)
{
    pthread_mutex_lock(&statusMutex);
    if (on) {
        stopFollow("uplink");
        status.call = false;
    }
    status.uplink = on;
    status.ulHz = on ? hz : 0;
    status.ulPresent = false;
    pthread_mutex_unlock(&statusMutex);
}

bool tetraStatus_sync(void)
{
    pthread_mutex_lock(&statusMutex);
    bool sync = status.sync;
    pthread_mutex_unlock(&statusMutex);
    return sync;
}

bool tetraStatus_toggleSelected(uint32_t gssi)
{
    bool now = false;
    pthread_mutex_lock(&statusMutex);
    if (findSelected(gssi) >= 0) {
        removeFrom(selected, &nSelected, gssi);
    } else if (gssi != 0 && nSelected < TETRA_SELECTED_MAX) {
        selected[nSelected++] = gssi;
        /* Selected, it is not excluded any more */
        removeFrom(excluded, &nExcluded, gssi);
        now = true;
    }
    pthread_mutex_unlock(&statusMutex);
    return now;
}

bool tetraStatus_selected(uint32_t gssi)
{
    pthread_mutex_lock(&statusMutex);
    bool sel = (gssi != 0) && findSelected(gssi) >= 0;
    pthread_mutex_unlock(&statusMutex);
    return sel;
}

int tetraStatus_selectedCount(void)
{
    pthread_mutex_lock(&statusMutex);
    int n = nSelected;
    pthread_mutex_unlock(&statusMutex);
    return n;
}

bool tetraStatus_toggleExcluded(uint32_t gssi)
{
    bool now = false;
    pthread_mutex_lock(&statusMutex);
    if (findExcluded(gssi) >= 0) {
        removeFrom(excluded, &nExcluded, gssi);
    } else if (gssi != 0 && nExcluded < TETRA_EXCLUDED_MAX) {
        excluded[nExcluded++] = gssi;
        /* Excluded, it is not selected any more */
        removeFrom(selected, &nSelected, gssi);
        now = true;
    }
    pthread_mutex_unlock(&statusMutex);
    return now;
}

bool tetraStatus_excluded(uint32_t gssi)
{
    pthread_mutex_lock(&statusMutex);
    bool ex = (gssi != 0) && findExcluded(gssi) >= 0;
    pthread_mutex_unlock(&statusMutex);
    return ex;
}

int tetraStatus_excludedCount(void)
{
    pthread_mutex_lock(&statusMutex);
    int n = nExcluded;
    pthread_mutex_unlock(&statusMutex);
    return n;
}

int tetraStatus_selectedList(uint32_t *out)
{
    pthread_mutex_lock(&statusMutex);
    int n = nSelected;
    memcpy(out, selected, (size_t)n * sizeof(*out));
    pthread_mutex_unlock(&statusMutex);
    return n;
}

int tetraStatus_excludedList(uint32_t *out)
{
    pthread_mutex_lock(&statusMutex);
    int n = nExcluded;
    memcpy(out, excluded, (size_t)n * sizeof(*out));
    pthread_mutex_unlock(&statusMutex);
    return n;
}

/* Under statusMutex: digit runs apart by anything else */
static void prefixParse(struct prefixList *l, const char *text)
{
    l->n = 0;
    const char *p = text;
    while (*p != '\0' && l->n < TETRA_FILTER_MAX) {
        while (*p == ' ' || *p == ',')
            p++;
        size_t n = 0;
        while (p[n] >= '0' && p[n] <= '9')
            n++;
        if (n > 0 && n < TETRA_FILTER_LEN) {
            memcpy(l->p[l->n], p, n);
            l->p[l->n][n] = '\0';
            l->n++;
        }
        p += n;
        /* Anything else is skipped */
        if (n == 0 && *p != '\0')
            p++;
    }
}

/* Under statusMutex: the prefixes apart by a space */
static int prefixText(const struct prefixList *l, char *out)
{
    size_t len = 0;
    out[0] = '\0';
    for (int i = 0; i < l->n; i++) {
        int w = snprintf(out + len, TETRA_FILTER_LEN - len, "%s%s",
                         i ? " " : "", l->p[i]);
        if (w < 0 || (size_t)w >= TETRA_FILTER_LEN - len)
            break;
        len += (size_t)w;
    }
    return l->n;
}

void tetraStatus_setGroupFilter(const char *text)
{
    pthread_mutex_lock(&statusMutex);
    prefixParse(&filter, text);
    pthread_mutex_unlock(&statusMutex);
}

int tetraStatus_groupFilter(char *out)
{
    pthread_mutex_lock(&statusMutex);
    int n = prefixText(&filter, out);
    pthread_mutex_unlock(&statusMutex);
    return n;
}

void tetraStatus_setGroupPriority(const char *text)
{
    pthread_mutex_lock(&statusMutex);
    prefixParse(&prio, text);
    pthread_mutex_unlock(&statusMutex);
}

int tetraStatus_groupPriority(char *out)
{
    pthread_mutex_lock(&statusMutex);
    int n = prefixText(&prio, out);
    pthread_mutex_unlock(&statusMutex);
    return n;
}

int tetraStatus_priority(uint32_t gssi)
{
    pthread_mutex_lock(&statusMutex);
    int i = prefixFind(&prio, gssi);
    pthread_mutex_unlock(&statusMutex);
    return i + 1;
}

bool tetraStatus_filtered(uint32_t gssi)
{
    pthread_mutex_lock(&statusMutex);
    bool f = (gssi != 0) && findSelected(gssi) < 0 && prefixMatch(gssi);
    pthread_mutex_unlock(&statusMutex);
    return f;
}

void tetraStatus_setLateCalls(bool on)
{
    pthread_mutex_lock(&statusMutex);
    learnOn = on;
    if (!on) {
        /* The calls taken from their speech are dropped; those signalled
         * go back to their encryption not known */
        for (int i = 0; i < MAX_CALLS; i++) {
            if (!calls[i].learned)
                continue;
            if (calls[i].cipherKnown || calls[i].dst != 0)
                calls[i].learned = false;
            else
                calls[i].used = false;
        }
        memset(learnRun, 0, sizeof(learnRun));
        countCalls();
    }
    pthread_mutex_unlock(&statusMutex);
}

bool tetraStatus_lateCalls(void)
{
    pthread_mutex_lock(&statusMutex);
    bool on = learnOn;
    pthread_mutex_unlock(&statusMutex);
    return on;
}

void tetraStatus_setPlayEncrypted(bool on)
{
    pthread_mutex_lock(&statusMutex);
    playEncrypted = on;
    pthread_mutex_unlock(&statusMutex);
}

bool tetraStatus_playEncrypted(void)
{
    pthread_mutex_lock(&statusMutex);
    bool on = playEncrypted;
    pthread_mutex_unlock(&statusMutex);
    return on;
}
