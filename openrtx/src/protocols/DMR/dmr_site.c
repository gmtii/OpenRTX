/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "dmr_proto.h"
#include "dmr_fec.h"

#include <string.h>

/*
 * Control CSBKs of trunked DMR networks: what they tell of the site. The
 * field layouts are those of sdrtrunk (Dennis Sheirer, GPL-3.0-or-later,
 * https://github.com/DSheirer/sdrtrunk), module/decode/dmr/message/data/
 * csbk: motorola/CapacityPlusSiteStatus, motorola/CapacityPlusNeighbors,
 * standard/Aloha, standard/announcement/AdjacentSiteInformation and
 * message/type/SystemIdentityCode. Bit 0 is the first bit of the CSBK.
 */

#define FID_STANDARD 0x00
#define FID_MOTOROLA 0x10

enum csbkOpcode {
    OP_ALOHA = 25,              ///< Tier III C_ALOHA.
    OP_ANNOUNCEMENT = 40,       ///< Tier III C_BCAST.
    OP_CAPPLUS_NEIGHBOURS = 59, ///< Capacity Plus neighbour sites.
    OP_CAPPLUS_STATUS = 62,     ///< Capacity Plus site status.
};

/* Announcement types (C_BCAST), the one used here */
#define ANNOUNCE_ADJACENT_SITE 6

/* Capacity Plus site status: segment indicator, first or single segment */
#define SEGMENT_FIRST 2
#define SEGMENT_SINGLE 3
/* The last bit where an 8-bit field of the site status can start */
#define STATUS_LAST_FIELD 72

static uint32_t field(const uint8_t *bits, int start, int width)
{
    return dmr_bits_to_u32(&bits[start], width);
}

/*
 * System identity code at a bit: model, then network and site, their
 * widths set by the model.
 */
static void systemIdentity(const uint8_t *bits, int start, int8_t *model,
                           uint16_t *net, uint16_t *site)
{
    static const uint8_t netBits[] = { 9, 7, 4, 2 };
    const int m = (int)field(bits, start, 2);
    const int nb = netBits[m];

    *model = (int8_t)m;
    *net = (uint16_t)field(bits, start + 2, nb);
    *site = (uint16_t)field(bits, start + 2 + nb, 12 - nb);
}

/*
 * The talkgroups of a bitmap of 8 logical slots: one byte each, in order,
 * after the bitmap.
 */
static int busySlots(dmr_site_t *site, const uint8_t *bits, int pos,
                     int first)
{
    const uint32_t map = field(bits, pos, 8);
    if (map == 0)
        return pos + 8;

    const int bitmap = pos;
    pos += 8;
    for (int i = 0; i < 8; i++) {
        if (bits[bitmap + i] == 0)
            continue;
        const int lsn = first + i;
        site->cp_busy |= (uint16_t)(1u << (lsn - 1));
        if (pos <= STATUS_LAST_FIELD) {
            site->cp_tg[lsn - 1] = (int16_t)field(bits, pos, 8);
            pos += 8;
        }
    }
    return pos;
}

static void capPlusStatus(dmr_site_t *site, const uint8_t *bits)
{
    const uint32_t segment = field(bits, 16, 2);
    if ((segment != SEGMENT_FIRST) && (segment != SEGMENT_SINGLE))
        return;

    site->cp_rest = (int8_t)field(bits, 19, 5);
    site->cp_busy = 0;
    for (int i = 0; i < DMR_SITE_LSNS; i++)
        site->cp_tg[i] = -1;

    int pos = busySlots(site, bits, 24, 1);
    if (pos <= STATUS_LAST_FIELD)
        busySlots(site, bits, pos, 9);
}

static void capPlusNeighbours(dmr_site_t *site, const uint8_t *bits)
{
    int count = (int)field(bits, 29, 3);
    if (count > DMR_SITE_NEIGHBOURS)
        count = DMR_SITE_NEIGHBOURS;

    site->cp_rest = (int8_t)field(bits, 19, 5);
    site->cp_site = (int8_t)field(bits, 25, 4);
    site->cp_nb_count = (uint8_t)count;
    for (int i = 0; i < count; i++) {
        site->cp_nb_site[i] = (uint8_t)field(bits, 32 + 8 * i, 4);
        site->cp_nb_rest[i] = (uint8_t)field(bits, 36 + 8 * i, 4);
    }
}

static void tier3Adjacent(dmr_site_t *site, const uint8_t *bits)
{
    int8_t model;
    uint16_t net, id;
    systemIdentity(bits, 21, &model, &net, &id);
    const uint16_t chan = (uint16_t)field(bits, 68, 12);

    // Known already: its channel may have changed
    int i;
    for (i = 0; i < site->t3_adj_count; i++) {
        if ((site->t3_adj_net[i] == net) && (site->t3_adj_site[i] == id))
            break;
    }
    if (i == DMR_SITE_NEIGHBOURS)
        return;
    if (i == site->t3_adj_count)
        site->t3_adj_count++;
    site->t3_adj_net[i] = net;
    site->t3_adj_site[i] = id;
    site->t3_adj_chan[i] = chan;
}

void dmr_site_clear(dmr_site_t *site)
{
    memset(site, 0, sizeof(*site));
    site->cp_site = -1;
    site->cp_rest = -1;
    site->t3_model = -1;
    for (int i = 0; i < DMR_SITE_LSNS; i++)
        site->cp_tg[i] = -1;
}

bool dmr_site_update(dmr_site_t *site, const uint8_t bits[80], uint32_t t_ms)
{
    const unsigned op = field(bits, 2, 6);
    const unsigned fid = field(bits, 8, 8);
    // A stream time of 0 would read as nothing heard
    const uint32_t t = (t_ms != 0) ? t_ms : 1;

    if (fid == FID_MOTOROLA) {
        switch (op) {
            case OP_CAPPLUS_STATUS:
                capPlusStatus(site, bits);
                break;
            case OP_CAPPLUS_NEIGHBOURS:
                capPlusNeighbours(site, bits);
                break;
            default:
                return false;
        }
        site->cp_ms = t;
        return true;
    }

    if (fid != FID_STANDARD)
        return false;

    switch (op) {
        case OP_ALOHA:
            systemIdentity(bits, 40, &site->t3_model, &site->t3_net,
                           &site->t3_site);
            break;
        case OP_ANNOUNCEMENT:
            if (field(bits, 16, 5) != ANNOUNCE_ADJACENT_SITE)
                return false;
            tier3Adjacent(site, bits);
            break;
        default:
            return false;
    }
    site->t3_ms = t;
    return true;
}
