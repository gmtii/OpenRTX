/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <catch2/catch_test_macros.hpp>

#include <cstring>

extern "C" {
#include "protocols/DMR/dmr_proto.h"
}

static constexpr uint32_t NOW = 5000;

/* A field into a CSBK of one bit per byte, most significant bit first */
static void put(uint8_t *bits, int start, int width, uint32_t value)
{
    for (int i = 0; i < width; i++)
        bits[start + i] = (value >> (width - 1 - i)) & 1u;
}

/* A CSBK: opcode and feature set ID, the rest zero */
static void csbk(uint8_t bits[80], unsigned op, unsigned fid)
{
    memset(bits, 0, 80);
    put(bits, 2, 6, op);
    put(bits, 8, 8, fid);
}

TEST_CASE("DMR site: Capacity Plus site status", "[dmr][site]")
{
    dmr_site_t site;
    uint8_t bits[80];
    dmr_site_clear(&site);

    csbk(bits, 62, 0x10);
    put(bits, 16, 2, 3);       // Single segment
    put(bits, 19, 5, 2);       // Rest channel: LSN 2
    put(bits, 24, 8, 0x50);    // LSN 2 and 4 busy (MSB is LSN 1)
    put(bits, 32, 8, 11);      // Talkgroup on LSN 2
    put(bits, 40, 8, 22);      // Talkgroup on LSN 4
    put(bits, 48, 8, 0x80);    // LSN 9 busy
    put(bits, 56, 8, 33);      // Its talkgroup

    REQUIRE(dmr_site_update(&site, bits, NOW));
    REQUIRE(site.cp_ms == NOW);
    REQUIRE(site.cp_rest == 2);
    REQUIRE(site.cp_busy == ((1u << 1) | (1u << 3) | (1u << 8)));
    REQUIRE(site.cp_tg[1] == 11);
    REQUIRE(site.cp_tg[3] == 22);
    REQUIRE(site.cp_tg[8] == 33);
    REQUIRE(site.cp_tg[0] == -1);

    SECTION("A continuation segment changes nothing")
    {
        put(bits, 16, 2, 0);
        put(bits, 19, 5, 5);
        REQUIRE(dmr_site_update(&site, bits, NOW + 1));
        REQUIRE(site.cp_rest == 2);
    }

    SECTION("An idle site: no slot busy")
    {
        csbk(bits, 62, 0x10);
        put(bits, 16, 2, 3);
        put(bits, 19, 5, 1);
        REQUIRE(dmr_site_update(&site, bits, NOW + 1));
        REQUIRE(site.cp_rest == 1);
        REQUIRE(site.cp_busy == 0);
        REQUIRE(site.cp_tg[1] == -1);
    }
}

TEST_CASE("DMR site: Capacity Plus neighbours", "[dmr][site]")
{
    dmr_site_t site;
    uint8_t bits[80];
    dmr_site_clear(&site);

    csbk(bits, 59, 0x10);
    put(bits, 19, 5, 3);    // Own rest channel
    put(bits, 25, 4, 7);    // Own site
    put(bits, 29, 3, 2);    // Two neighbours
    put(bits, 32, 4, 4);
    put(bits, 36, 4, 1);
    put(bits, 40, 4, 9);
    put(bits, 44, 4, 6);

    REQUIRE(dmr_site_update(&site, bits, NOW));
    REQUIRE(site.cp_site == 7);
    REQUIRE(site.cp_rest == 3);
    REQUIRE(site.cp_nb_count == 2);
    REQUIRE(site.cp_nb_site[0] == 4);
    REQUIRE(site.cp_nb_rest[0] == 1);
    REQUIRE(site.cp_nb_site[1] == 9);
    REQUIRE(site.cp_nb_rest[1] == 6);
}

TEST_CASE("DMR site: Tier III aloha and adjacent sites", "[dmr][site]")
{
    dmr_site_t site;
    uint8_t bits[80];
    dmr_site_clear(&site);

    // Aloha, small model: network 7 bits, site 5 bits
    csbk(bits, 25, 0x00);
    put(bits, 40, 2, 1);
    put(bits, 42, 7, 100);
    put(bits, 49, 5, 17);
    REQUIRE(dmr_site_update(&site, bits, NOW));
    REQUIRE(site.t3_ms == NOW);
    REQUIRE(site.t3_model == 1);
    REQUIRE(site.t3_net == 100);
    REQUIRE(site.t3_site == 17);

    // Adjacent site, large model: network 4 bits, site 8 bits
    csbk(bits, 40, 0x00);
    put(bits, 16, 5, 6);
    put(bits, 21, 2, 2);
    put(bits, 23, 4, 5);
    put(bits, 27, 8, 200);
    put(bits, 68, 12, 1234);
    REQUIRE(dmr_site_update(&site, bits, NOW + 1));
    REQUIRE(site.t3_adj_count == 1);
    REQUIRE(site.t3_adj_net[0] == 5);
    REQUIRE(site.t3_adj_site[0] == 200);
    REQUIRE(site.t3_adj_chan[0] == 1234);

    // The same site again, on another channel: still one
    put(bits, 68, 12, 77);
    REQUIRE(dmr_site_update(&site, bits, NOW + 2));
    REQUIRE(site.t3_adj_count == 1);
    REQUIRE(site.t3_adj_chan[0] == 77);

    // Other announcements and other vendors tell nothing
    put(bits, 16, 5, 3);
    REQUIRE_FALSE(dmr_site_update(&site, bits, NOW + 3));
    csbk(bits, 25, 0x68);
    REQUIRE_FALSE(dmr_site_update(&site, bits, NOW + 3));
}
