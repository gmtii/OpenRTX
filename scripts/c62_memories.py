#!/usr/bin/env python3
# SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
#
# SPDX-License-Identifier: GPL-3.0-or-later
"""
Edit the channel memories and the settings of the Retevis C62 on the PC.

Both live at the start of the OpenRTX storage partition of the internal
flash, 0x2b0000, 32 kB in all:

  0x2b0000  16 kB  the settings, an emulated EEPROM (eeep): settings_t,
                   the DMR settings, the TETRA frequency correction, the
                   power-on code and the VFO, each a record of its own
                   (see platform/drivers/NVM/nvmem_C62.c)
  0x2b4000  16 kB  the memories: 128 slots of 128 bytes, M001 to M128,
                   each with a magic, a CRC-CCITT and the packed channel_t
                   (see platform/drivers/NVM/cps_io_C62.c)

This tool reads both from the radio with cskburn, shows the memories by
pages of 6 as the radio does, lets you edit, move and delete memories and
change the settings, and writes both back. It never writes anywhere else:
the factory calibration (0x3b0000) is never touched.

The radio must be in burn mode for each read or write: radio off, hold the
lower side key, power on, release the key. The screen stays dark.

Every read from the radio is also kept in the backup folder, by date, to go
back to it.

Examples:
  # The editor window (needs Tk: sudo apt install python3-tk)
  c62_memories.py
  c62_memories.py storage.bin
  # List the settings and memories of a file without a window
  c62_memories.py --list storage.bin
"""

import argparse
import binascii
import datetime
import glob
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import threading

# The storage partition: the settings (eeep), then the memory table
STORAGE_ADDR = 0x2B0000
EEEP_SIZE = 0x4000
TABLE_ADDR = STORAGE_ADDR + EEEP_SIZE
SLOTS = 128
SLOT_SIZE = 128
TABLE_SIZE = SLOTS * SLOT_SIZE
STORAGE_SIZE = EEEP_SIZE + TABLE_SIZE
SLOT_MAGIC = 0xC62C4A11
SLOT_HEADER = struct.Struct("<IHH")  # magic, CRC of the channel, its size

# channel_t, packed, as the firmware lays it out (core/cps.h)
CHANNEL_SIZE = 94
OFF_MODE = 0
OFF_FLAGS = 1  # bandwidth : 2, rx_only : 1
OFF_POWER = 2
OFF_RX = 6
OFF_TX = 10
OFF_NAME = 16
OFF_DESCR = 48
OFF_UNION = 89  # fm, dmr or m17 block
STR_SIZE = 32

# Memories shown on a page of the radio's lists
PAGE_ROWS = 6
PAGES = (SLOTS + PAGE_ROWS - 1) // PAGE_ROWS
# Characters of a name the radio shows after "M001 "
NAME_SHOWN = 16

# Frequencies the C62 tunes (platform/targets/c62/platform.c), in Hz
FREQ_MIN = 18_000_000
FREQ_MAX = 660_000_000

MODES = ["None", "FM", "DMR", "M17", "TETRA", "AM", "ACARS", "AIS", "NXDN"]
# Labels the radio puts in front of a memory's name (_ui_modeLabel)
MODE_LABELS = ["", "FM", "DMR", "M17", "T", "AM", "ACARS", "AIS", "NXDN"]
MODE_FM, MODE_DMR, MODE_M17 = 1, 2, 3
BANDWIDTHS = ["12.5 kHz", "25 kHz"]
POWERS = {1000: "1 W", 2500: "2.5 W", 5000: "5 W"}

# CTCSS tones, in tenths of Hz (core/cps.c)
CTCSS = [
    670, 693, 719, 744, 770, 797, 825, 854, 885, 915, 948, 974, 1000, 1035,
    1072, 1109, 1148, 1188, 1230, 1273, 1318, 1365, 1413, 1462, 1514, 1567,
    1598, 1622, 1655, 1679, 1713, 1738, 1773, 1799, 1835, 1862, 1899, 1928,
    1966, 1995, 2035, 2065, 2107, 2181, 2257, 2291, 2336, 2418, 2503, 2541,
]

BURN_MODE_HINT = ("Put the radio in burn mode: radio off, hold the lower "
                  "side key, power on, release the key. The screen stays "
                  "dark.")


def crc_ccitt(data):
    """CRC-16 of the firmware's crc_ccitt(): polynomial 0x1021, from 0."""
    return binascii.crc_hqx(bytes(data), 0)


def ctcss_label(index):
    return "%.1f" % (CTCSS[index] / 10) if index < len(CTCSS) else "?"


class Memory:
    """
    A channel_t, kept as its bytes: the fields the editor does not know
    (description, location, scan lists) are written back as they were.
    """

    def __init__(self, raw=None):
        if raw is None:
            raw = bytearray(CHANNEL_SIZE)
            raw[OFF_MODE] = MODE_FM
            raw[OFF_FLAGS] = 1  # 25 kHz
            struct.pack_into("<I", raw, OFF_POWER, 1000)
            struct.pack_into("<II", raw, OFF_RX, 145_500_000, 145_500_000)
        assert len(raw) == CHANNEL_SIZE
        self.raw = bytearray(raw)

    def copy(self):
        return Memory(self.raw)

    def _u32(self, off):
        return struct.unpack_from("<I", self.raw, off)[0]

    def _set_u32(self, off, value):
        struct.pack_into("<I", self.raw, off, value)

    def _nibbles(self, off):
        b = self.raw[off]
        return b & 0x0F, b >> 4

    def _set_nibbles(self, off, low, high):
        self.raw[off] = (low & 0x0F) | ((high & 0x0F) << 4)

    @property
    def mode(self):
        return self.raw[OFF_MODE]

    @mode.setter
    def mode(self, value):
        if value == self.raw[OFF_MODE]:
            return
        self.raw[OFF_MODE] = value
        # The block after the name is read by the new mode: clear it
        self.raw[OFF_UNION:OFF_UNION + 5] = bytes(5)
        if value == MODE_DMR:
            self.dmr_cc = (1, 1)
            self.dmr_timeslot = 1
        elif value == MODE_M17:
            self.raw[OFF_UNION + 1] = 1  # Voice, no encryption

    @property
    def bandwidth(self):
        return self.raw[OFF_FLAGS] & 0x03

    @bandwidth.setter
    def bandwidth(self, value):
        self.raw[OFF_FLAGS] = (self.raw[OFF_FLAGS] & ~0x03) | (value & 0x03)

    @property
    def rx_only(self):
        return bool(self.raw[OFF_FLAGS] & 0x04)

    @rx_only.setter
    def rx_only(self, value):
        self.raw[OFF_FLAGS] = (self.raw[OFF_FLAGS] & ~0x04) | (4 if value
                                                               else 0)

    @property
    def power(self):
        return self._u32(OFF_POWER)

    @power.setter
    def power(self, mw):
        self._set_u32(OFF_POWER, mw)

    @property
    def rx(self):
        return self._u32(OFF_RX)

    @rx.setter
    def rx(self, hz):
        self._set_u32(OFF_RX, hz)

    @property
    def tx(self):
        return self._u32(OFF_TX)

    @tx.setter
    def tx(self, hz):
        self._set_u32(OFF_TX, hz)

    @property
    def name(self):
        raw = bytes(self.raw[OFF_NAME:OFF_NAME + STR_SIZE])
        return raw.split(b"\0", 1)[0].decode("ascii", "replace")

    @name.setter
    def name(self, text):
        data = text.encode("ascii")[:STR_SIZE - 1]
        self.raw[OFF_NAME:OFF_NAME + STR_SIZE] = data.ljust(STR_SIZE, b"\0")

    def shown_name(self):
        """The name as the radio lists it: old ones get their mode first."""
        name = self.name
        if name.startswith(" "):
            return self.mode_label() + name
        return name

    def mode_label(self):
        m = self.mode
        return MODE_LABELS[m] if m < len(MODE_LABELS) else ""

    def auto_name(self):
        """The name the radio gives a memory saved with P2."""
        mhz, rest = divmod(self.rx, 1_000_000)
        return "%s %u.%04u" % (self.mode_label(), mhz, rest // 100)

    # FM: tone enable in bit 0, tone index in bits 1-7, RX then TX
    def _tone(self, off):
        b = self.raw[off]
        return (b >> 1) if (b & 1) else None

    def _set_tone(self, off, index):
        self.raw[off] = 0 if index is None else ((index << 1) | 1)

    @property
    def rx_tone(self):
        return self._tone(OFF_UNION)

    @rx_tone.setter
    def rx_tone(self, index):
        self._set_tone(OFF_UNION, index)

    @property
    def tx_tone(self):
        return self._tone(OFF_UNION + 1)

    @tx_tone.setter
    def tx_tone(self, index):
        self._set_tone(OFF_UNION + 1, index)

    # DMR: RX and TX color codes, timeslot
    @property
    def dmr_cc(self):
        return self._nibbles(OFF_UNION)

    @dmr_cc.setter
    def dmr_cc(self, rx_tx):
        self._set_nibbles(OFF_UNION, rx_tx[0], rx_tx[1])

    @property
    def dmr_timeslot(self):
        return self.raw[OFF_UNION + 1]

    @dmr_timeslot.setter
    def dmr_timeslot(self, ts):
        self.raw[OFF_UNION + 1] = ts

    # M17: RX and TX channel access numbers
    @property
    def m17_can(self):
        return self._nibbles(OFF_UNION)

    @m17_can.setter
    def m17_can(self, rx_tx):
        self._set_nibbles(OFF_UNION, rx_tx[0], rx_tx[1])

    def mode_name(self):
        m = self.mode
        return MODES[m] if m < len(MODES) else "Mode %u" % m

    def power_label(self):
        p = self.power
        return POWERS.get(p, "%u mW" % p)

    def details(self):
        """The mode's own settings, short."""
        m = self.mode
        if m == MODE_FM:
            parts = []
            if self.rx_tone is not None:
                parts.append("RX " + ctcss_label(self.rx_tone))
            if self.tx_tone is not None:
                parts.append("TX " + ctcss_label(self.tx_tone))
            return ", ".join(parts)
        if m == MODE_DMR:
            rx, tx = self.dmr_cc
            return "CC %u/%u TS %u" % (rx, tx, self.dmr_timeslot)
        if m == MODE_M17:
            rx, tx = self.m17_can
            return "CAN %u/%u" % (rx, tx)
        return ""

    def problems(self):
        """Why the radio would not load it, empty if it would."""
        out = []
        for what, f in (("RX", self.rx), ("TX", self.tx)):
            if not FREQ_MIN <= f <= FREQ_MAX:
                out.append("%s frequency out of 18-660 MHz" % what)
        return out


class TableError(Exception):
    pass


def parse_table(data):
    """
    The memories of a table read from the radio, None for the empty slots.

    @raise TableError: the table is not one, or its slots hold a channel_t
                       of another size (another firmware).
    """
    if len(data) != TABLE_SIZE:
        raise TableError("%u bytes, a memory table has %u"
                         % (len(data), TABLE_SIZE))
    memories = []
    for i in range(SLOTS):
        slot = data[i * SLOT_SIZE:(i + 1) * SLOT_SIZE]
        magic, crc, size = SLOT_HEADER.unpack_from(slot)
        if magic != SLOT_MAGIC:
            memories.append(None)
            continue
        if size != CHANNEL_SIZE:
            raise TableError("M%03u holds a %u-byte channel, this tool knows "
                             "the %u-byte one: another firmware version"
                             % (i + 1, size, CHANNEL_SIZE))
        raw = slot[SLOT_HEADER.size:SLOT_HEADER.size + CHANNEL_SIZE]
        # A bad CRC is an empty slot for the radio too
        memories.append(Memory(raw) if crc == crc_ccitt(raw) else None)
    return memories


def build_table(memories):
    """The table to write: empty slots erased (0xff), as the radio does."""
    out = bytearray(b"\xff" * TABLE_SIZE)
    for i, mem in enumerate(memories):
        if mem is None:
            continue
        slot = bytearray(b"\xff" * SLOT_SIZE)
        SLOT_HEADER.pack_into(slot, 0, SLOT_MAGIC, crc_ccitt(mem.raw),
                              CHANNEL_SIZE)
        slot[SLOT_HEADER.size:SLOT_HEADER.size + CHANNEL_SIZE] = mem.raw
        out[i * SLOT_SIZE:(i + 1) * SLOT_SIZE] = slot
    return bytes(out)


# The settings: an emulated EEPROM (platform/drivers/NVM/eeep.c) ---------
#
# 4 pages of 4 kB, one of them active (a 0x000000ff header). Records follow
# the header: a status (0x05 valid), the size, the virtual address (16 bits)
# and the data, padded to the flash's 4-byte write blocks. A record is
# written again at the end on each change: the last valid one counts.
EEEP_PAGE = 0x1000
EEEP_ACTIVE = 0x000000FF
EEEP_VALID = 0x05
EEEP_INVALID = 0x55
EEEP_EMPTY = 0xFF
EEEP_RECORD = struct.Struct("<BBH")  # status, size, virtual address
WRITE_BLOCK = 4

# The record addresses carry the size of the structure (nvmem_C62.c)
SETTINGS_SIZE = 84  # settings_t, core/settings.h
DMR_SIZE = 20       # dmrSettings_t
REC_VFO = 0x1000 + CHANNEL_SIZE
REC_SETTINGS = 0x2000 + SETTINGS_SIZE
REC_DMR = 0x3000 + DMR_SIZE
REC_AFC = 0x4000 + 2
REC_PIN = 0x5000 + 4
REC_QTH = 0x6000 + 8
# Group filter then group priority, 16 bytes each; a record of 16 bytes,
# as first stored, has the filter only
REC_TFILT = 0x7000 + 16
RECORD_NAMES = {
    REC_VFO: "VFO",
    REC_SETTINGS: "Settings",
    REC_DMR: "DMR settings",
    REC_AFC: "TETRA frequency correction",
    REC_PIN: "Power-on code",
    REC_QTH: "Locator",
    REC_TFILT: "TETRA group filter and priority",
}
PIN_OFF = 0xFFFF
PIN_WIPE = 1234  # Typed at power on, it erases everything stored
DMR_ID_MAX = 16777215


def padded(n):
    return (n + WRITE_BLOCK - 1) // WRITE_BLOCK * WRITE_BLOCK


def default_record(addr):
    """The record the firmware starts from when it has none stored."""
    if addr == REC_SETTINGS:
        raw = bytearray(padded(SETTINGS_SIZE))
        raw[0] = 100    # Brightness
        raw[1] = 255    # Contrast
        raw[2] = 4      # Squelch, S3
        raw[6:16] = b"N0CALL".ljust(10, b"\0")
        raw[16] = 6     # Timer 30 s, M17 CAN 0
        raw[17] = 0x10  # Macro latch
        raw[31:84] = b"OpenRTX".ljust(53, b"\0")
        return raw
    if addr == REC_DMR:
        raw = bytearray(padded(DMR_SIZE))
        struct.pack_into("<IIBB", raw, 0, 0, 9, 1, 1)
        return raw
    if addr == REC_AFC:
        return bytearray(padded(2))
    if addr == REC_QTH:
        return bytearray(8)
    if addr == REC_TFILT:
        return bytearray(32)
    if addr == REC_PIN:
        raw = bytearray(padded(4))
        struct.pack_into("<HH", raw, 0, PIN_OFF, (~PIN_OFF) & 0xFFFF)
        return raw
    return None


def parse_eeep(data):
    """
    The records of the settings area, {virtual address: data}: the last
    valid one of each. Empty when no page is active (a radio that never
    saved its settings).
    """
    if len(data) != EEEP_SIZE:
        raise TableError("%u bytes, the settings area has %u"
                         % (len(data), EEEP_SIZE))
    records = {}
    for page in range(0, EEEP_SIZE, EEEP_PAGE):
        if struct.unpack_from("<I", data, page)[0] != EEEP_ACTIVE:
            continue
        addr = page + 4
        end = page + EEEP_PAGE
        while addr + EEEP_RECORD.size <= end:
            status, size, virt = EEEP_RECORD.unpack_from(data, addr)
            if (status, size, virt) == (EEEP_EMPTY, 0xFF, 0xFFFF):
                break
            start = addr + EEEP_RECORD.size
            if status == EEEP_VALID and start + size <= end:
                records[virt] = bytearray(data[start:start + size])
            # As nextRecordAddress() in eeep.c
            if status != EEEP_EMPTY and not (status == EEEP_INVALID
                                             and size == 0xFF):
                addr += size
            addr += EEEP_RECORD.size
        break
    return records


def build_eeep(records):
    """
    A settings area with one active page holding each record once, as the
    firmware leaves it after it moves to a new page.
    """
    out = bytearray(b"\xff" * EEEP_SIZE)
    struct.pack_into("<I", out, 0, EEEP_ACTIVE)
    addr = 4
    for virt in sorted(records):
        data = bytes(records[virt])
        data += bytes(padded(len(data)) - len(data))
        if addr + EEEP_RECORD.size + len(data) > EEEP_PAGE:
            raise TableError("the settings do not fit in a page")
        EEEP_RECORD.pack_into(out, addr, EEEP_VALID, len(data), virt)
        addr += EEEP_RECORD.size
        out[addr:addr + len(data)] = data
        addr += len(data)
    return bytes(out)


class Field:
    """
    A setting the editor shows: its group, label, record, and how it is
    read from and written to that record's bytes. A field with choices
    reads and writes the index of its label; any other parses its text.
    """

    def __init__(self, group, label, rec, get, put, choices=None,
                 fmt=str, parse=None, hint=""):
        self.group = group
        self.label = label
        self.rec = rec
        self.get = get
        self.put = put
        self.choices = choices
        self.fmt = fmt
        self.parse = parse
        self.hint = hint

    def text(self, raw):
        value = self.get(raw)
        if self.choices is not None:
            return (self.choices[value] if value < len(self.choices)
                    else "? (%u)" % value)
        return self.fmt(value)

    def value(self, text):
        """The value of a text, or ValueError with why not."""
        if self.choices is not None:
            return self.choices.index(text)
        return self.parse(text.strip())


def _bits(rec, off, shift=0, width=8):
    mask = (1 << width) - 1

    def get(raw):
        return (raw[off] >> shift) & mask

    def put(raw, v):
        raw[off] = (raw[off] & ~(mask << shift) & 0xFF) | ((v & mask) << shift)

    return get, put


def _number(fmt, off, lo, hi, what):
    def get(raw):
        return struct.unpack_from(fmt, raw, off)[0]

    def put(raw, v):
        struct.pack_into(fmt, raw, off, v)

    def parse(text):
        try:
            v = int(text)
        except ValueError:
            raise ValueError("%s: a whole number" % what)
        if not lo <= v <= hi:
            raise ValueError("%s: %d to %d" % (what, lo, hi))
        return v

    return get, put, parse


def _text(off, size, what):
    def get(raw):
        return bytes(raw[off:off + size]).split(b"\0", 1)[0].decode(
            "ascii", "replace")

    def put(raw, v):
        raw[off:off + size] = v.encode("ascii").ljust(size, b"\0")

    def parse(text):
        try:
            text.encode("ascii")
        except UnicodeEncodeError:
            raise ValueError("%s: plain ASCII only" % what)
        if len(text) > size - 1:
            raise ValueError("%s: %u characters at most" % (what, size - 1))
        return text

    return get, put, parse


def choice(group, label, rec, off, shift, width, choices, hint=""):
    get, put = _bits(rec, off, shift, width)
    return Field(group, label, rec, get, put, choices=choices, hint=hint)


def number(group, label, rec, fmt, off, lo, hi, hint=""):
    get, put, parse = _number(fmt, off, lo, hi, label)
    return Field(group, label, rec, get, put, parse=parse, hint=hint)


def text(group, label, rec, off, size, hint=""):
    get, put, parse = _text(off, size, label)
    return Field(group, label, rec, get, put, parse=parse, hint=hint)


def _timezone():
    def get(raw):
        return struct.unpack_from("<b", raw, 4)[0]

    def put(raw, v):
        struct.pack_into("<b", raw, 4, v)

    def fmt(v):
        return "%+g" % (v / 2)

    def parse(text):
        try:
            v = round(float(text.replace(",", ".")) * 2)
        except ValueError:
            raise ValueError("UTC offset: hours, as +1 or -3.5")
        if not -24 <= v <= 28:
            raise ValueError("UTC offset: -12 to +14 hours")
        return v

    return Field("Clock and GPS", "UTC offset (h)", REC_SETTINGS, get, put,
                 fmt=fmt, parse=parse)


def _pin():
    def get(raw):
        return struct.unpack_from("<H", raw, 0)[0]

    def put(raw, v):
        struct.pack_into("<HH", raw, 0, v, (~v) & 0xFFFF)

    def fmt(v):
        return "Off" if v == PIN_OFF else "%04u" % v

    def parse(text):
        if text.lower() in ("", "off"):
            return PIN_OFF
        if not (text.isdigit() and len(text) == 4):
            raise ValueError("Power-on code: 4 digits, or Off")
        if int(text) == PIN_WIPE:
            raise ValueError("Power-on code: %04u is the wipe code"
                             % PIN_WIPE)
        return int(text)

    return Field("Radio", "Power-on code", REC_PIN, get, put, fmt=fmt,
                 parse=parse, hint="4 digits or Off")


def _locator():
    get, put, _ = _text(0, 8, "Locator")

    def parse(text):
        g = text.strip()
        if not g:
            return ""
        ok = len(g) in (4, 6) and all(
            ("A" <= c.upper() <= "R") if i < 2 else
            c.isdigit() if i < 4 else ("A" <= c.upper() <= "X")
            for i, c in enumerate(g))
        if not ok:
            raise ValueError("Locator: 4 or 6 characters, as IL18 or "
                             "IL18ul")
        return g[:2].upper() + g[2:4] + g[4:].lower()

    return Field("Radio", "Locator", REC_QTH, get, put, parse=parse,
                 hint="Not stored: the build's C62_QTH_GRID")


def _group_prefixes(label, off, hint):
    get, put, _ = _text(off, 16, label)

    def parse(text):
        parts = text.replace(",", " ").split()
        if not all(p.isdigit() for p in parts):
            raise ValueError("%s: group number prefixes, apart by spaces"
                             % label)
        out = " ".join(parts[:6])
        if len(out) > 15:
            raise ValueError("%s: 15 characters at most" % label)
        return out

    return Field("TETRA", label, REC_TFILT, get, put, parse=parse, hint=hint)


TIMERS = ["OFF", "5 s", "10 s", "15 s", "20 s", "25 s", "30 s", "1 min",
          "2 min", "3 min", "4 min", "5 min", "15 min", "30 min", "45 min",
          "1 hour"]
VOICE = ["None", "Beep", "Low", "Medium", "High"]
ON_OFF = ["Off", "On"]
OFF_ON = ["On", "Off"]  # A bit set turns the thing off

# Every setting the firmware keeps across power cycles, as its menus name
# them. The TETRA late calls and encrypted calls are not kept: they are
# not here.
FIELDS = [
    number("Display", "Brightness (%)", REC_SETTINGS, "<B", 0, 5, 100),
    choice("Display", "Timer", REC_SETTINGS, 16, 0, 4, TIMERS),
    choice("Display", "Battery icon", REC_SETTINGS, 29, 0, 8,
           ["Percentage", "Icon"]),
    choice("Display", "RX wake", REC_SETTINGS, 17, 6, 1, OFF_ON,
           hint="A signal received wakes the screen"),
    number("Radio", "Squelch", REC_SETTINGS, "<B", 2, 0, 15,
           hint="0 to 15, 4 = S3"),
    number("Radio", "VOX level", REC_SETTINGS, "<B", 3, 0, 255),
    _pin(),
    _locator(),
    choice("Radio", "TX inhibit", REC_SETTINGS, 30, 3, 1, ON_OFF,
           hint="On: no transmission at all"),
    choice("TETRA", "Roaming", REC_SETTINGS, 17, 5, 1, ON_OFF),
    choice("TETRA", "AFC", REC_SETTINGS, 17, 7, 1, OFF_ON),
    number("TETRA", "AFC correction (Hz)", REC_AFC, "<h", 0, -32768,
           32767, hint="Learned by the radio"),
    choice("TETRA", "Tones", REC_SETTINGS, 30, 1, 1, OFF_ON),
    choice("TETRA", "LIP requests", REC_SETTINGS, 30, 2, 1,
           ["Show", "Hide"]),
    choice("TETRA", "UL demod", REC_SETTINGS, 30, 4, 1, ["Burst", "Track"],
           hint="Uplink demodulator: Burst, or the tracking one"),
    _group_prefixes("Group filter", 0, "Prefixes, as 10 560; empty: off"),
    _group_prefixes("Group priority", 16,
                    "Prefixes, highest first, as 100 101; empty: off"),
    text("M17", "Callsign", REC_SETTINGS, 6, 10),
    text("M17", "Destination", REC_SETTINGS, 19, 10,
         hint="Empty: broadcast"),
    text("M17", "Meta text", REC_SETTINGS, 31, 53),
    choice("M17", "CAN", REC_SETTINGS, 16, 4, 4,
           [str(n) for n in range(16)]),
    choice("M17", "CAN RX check", REC_SETTINGS, 18, 0, 8, ON_OFF),
    number("DMR", "DMR ID", REC_DMR, "<I", 0, 0, DMR_ID_MAX,
           hint="0: not set, no TX"),
    number("DMR", "TG/ID", REC_DMR, "<I", 4, 0, DMR_ID_MAX),
    choice("DMR", "Call", REC_DMR, 10, 0, 8, ["Group", "Private"]),
    choice("DMR", "CC", REC_DMR, 8, 0, 8, [str(n) for n in range(16)]),
    choice("DMR", "Slot", REC_DMR, 9, 0, 8, ["?", "1", "2"]),
    choice("DMR", "TX polarity", REC_DMR, 11, 0, 8, ["Normal", "Inverted"]),
    choice("Accessibility", "Macro latch", REC_SETTINGS, 17, 4, 1, ON_OFF),
    choice("Accessibility", "Voice", REC_SETTINGS, 17, 0, 3, VOICE),
    choice("Accessibility", "Phonetic", REC_SETTINGS, 17, 3, 1, ON_OFF),
    choice("Clock and GPS", "GPS", REC_SETTINGS, 5, 0, 8, ON_OFF),
    choice("Clock and GPS", "GPS sets time", REC_SETTINGS, 30, 0, 1,
           ON_OFF),
    _timezone(),
]
GROUPS = ["Display", "Radio", "TETRA", "M17", "DMR", "Accessibility",
          "Clock and GPS"]


def record_summary(records):
    """What the settings area holds, short."""
    out = []
    vfo = records.get(REC_VFO)
    if vfo is not None and len(vfo) >= CHANNEL_SIZE:
        mem = Memory(bytes(vfo[:CHANNEL_SIZE]))
        out.append("VFO %.5f MHz %s" % (mem.rx / 1e6, mem.mode_name()))
    missing = [RECORD_NAMES[r] for r in (REC_SETTINGS, REC_DMR, REC_AFC,
                                         REC_PIN, REC_QTH)
               if r not in records]
    if missing:
        out.append("not stored yet, the defaults are shown: "
                   + ", ".join(missing))
    other = [r for r in records if r not in RECORD_NAMES]
    if other:
        out.append("%u record%s of another firmware kept as %s"
                   % (len(other), "" if len(other) == 1 else "s",
                      "it is" if len(other) == 1 else "they are"))
    return "; ".join(out)


def parse_storage(data):
    """
    The settings records and the memories of a file: a whole storage area
    (32 kB) or a memory table alone (16 kB, records None).
    """
    if len(data) == STORAGE_SIZE:
        return (parse_eeep(data[:EEEP_SIZE]),
                parse_table(data[EEEP_SIZE:]))
    if len(data) == TABLE_SIZE:
        return None, parse_table(data)
    raise TableError("%u bytes: a storage area has %u, a memory table %u"
                     % (len(data), STORAGE_SIZE, TABLE_SIZE))


def list_settings(records):
    print(record_summary(records))
    for group in GROUPS:
        print("%s:" % group)
        for f in FIELDS:
            if f.group != group:
                continue
            raw = records.get(f.rec)
            if raw is None:
                raw = default_record(f.rec)
            print("  %-22s %s" % (f.label, f.text(raw)))


def config_path():
    base = os.environ.get("XDG_CONFIG_HOME", os.path.expanduser("~/.config"))
    return os.path.join(base, "c62-memories.json")


def load_config():
    """The port and cskburn picked last time."""
    try:
        with open(config_path()) as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def save_config(config):
    try:
        os.makedirs(os.path.dirname(config_path()), exist_ok=True)
        with open(config_path(), "w") as f:
            json.dump(config, f, indent=1)
    except OSError:
        pass


def find_cskburn():
    found = shutil.which("cskburn")
    return found or ""


def cskburn_read_cmd(cskburn, port, path, addr, size):
    return [cskburn, "-s", port, "-C", "6", "-b", "115200", "-v",
            "--read", "0x%x:0x%x:%s" % (addr, size, path)]


def cskburn_write_cmd(cskburn, port, path, addr):
    return [cskburn, "-s", port, "-C", "6", "-b", "115200", "-v",
            "--verify-all", "0x%x" % addr, path]


def backup_dir():
    base = os.environ.get("XDG_DATA_HOME",
                          os.path.expanduser("~/.local/share"))
    return os.path.join(base, "c62-memories")


def list_table(path):
    with open(path, "rb") as f:
        records, memories = parse_storage(f.read())
    if records is not None:
        list_settings(records)
        print("Memories:")
    for i, mem in enumerate(memories):
        if mem is None:
            continue
        print("M%03u  p%-2u %-20s %-6s %11.5f %11.5f %-6s %-8s %s"
              % (i + 1, i // PAGE_ROWS, mem.shown_name(), mem.mode_name(),
                 mem.rx / 1e6, mem.tx / 1e6, mem.power_label(),
                 BANDWIDTHS[mem.bandwidth] if mem.bandwidth < 2 else "?",
                 mem.details()))


def run_gui(path):
    try:
        import tkinter as tk
        from tkinter import filedialog, messagebox, ttk
    except ImportError:
        sys.exit("Tk is missing: sudo apt install python3-tk "
                 "(or use --list)")

    class Editor:
        def __init__(self, root):
            self.root = root
            self.memories = [None] * SLOTS
            # The settings records, None for a memory table alone
            self.records = None
            self.clipboard = None
            self.dirty = False
            self.busy = False
            self.path = None
            self.selected = 0

            root.title("C62 memories and settings")
            root.minsize(900, 600)
            self._build_bar()
            self.tabs = ttk.Notebook(root)
            self.tabs.pack(fill="both", expand=True, padx=6)
            self.mem_tab = ttk.Frame(self.tabs)
            self.set_tab = ttk.Frame(self.tabs, padding=6)
            self.tabs.add(self.mem_tab, text="Memories")
            self.tabs.add(self.set_tab, text="Settings")
            self._build_table()
            self._build_form()
            self._build_settings()
            self._build_log()
            self.refresh()
            self.select(0)
            root.protocol("WM_DELETE_WINDOW", self.quit)
            for d in range(10):
                root.bind("<Alt-Key-%d>" % d,
                          lambda e, d=d: self.go_page(d))

        # Layout --------------------------------------------------------

        def _build_bar(self):
            bar = ttk.Frame(self.root, padding=6)
            bar.pack(fill="x")
            ttk.Label(bar, text="Port").pack(side="left")
            ports = sorted(glob.glob("/dev/ttyUSB*")
                           + glob.glob("/dev/ttyACM*"))
            config = load_config()
            self.port = tk.StringVar(value=config.get("port") or (
                ports[0] if ports else "/dev/ttyUSB0"))
            ttk.Combobox(bar, textvariable=self.port, values=ports,
                         width=14).pack(side="left", padx=(4, 10))
            ttk.Label(bar, text="cskburn").pack(side="left")
            self.cskburn = tk.StringVar(value=config.get("cskburn")
                                        or find_cskburn())
            ttk.Entry(bar, textvariable=self.cskburn, width=28).pack(
                side="left", padx=4)
            ttk.Button(bar, text="...", width=3,
                       command=self.pick_cskburn).pack(side="left")
            self.btn_write = ttk.Button(bar, text="Write radio",
                                        command=self.write_radio)
            self.btn_write.pack(side="right")
            self.btn_read = ttk.Button(bar, text="Read radio",
                                       command=self.read_radio)
            self.btn_read.pack(side="right", padx=4)
            ttk.Separator(bar, orient="vertical").pack(side="right",
                                                       fill="y", padx=6)
            ttk.Button(bar, text="Save .bin",
                       command=self.save_file).pack(side="right")
            ttk.Button(bar, text="Open .bin",
                       command=self.open_file).pack(side="right", padx=4)

        def _build_table(self):
            mid = ttk.Frame(self.mem_tab, padding=(0, 6, 0, 0))
            mid.pack(fill="both", expand=True)

            pages = ttk.Frame(mid)
            pages.pack(fill="x", pady=(0, 4))
            ttk.Label(pages, text="Page").pack(side="left")
            self.page = tk.StringVar(value="All")
            values = ["All"] + [str(p) for p in range(PAGES)]
            cb = ttk.Combobox(pages, textvariable=self.page, values=values,
                              width=5, state="readonly")
            cb.pack(side="left", padx=4)
            cb.bind("<<ComboboxSelected>>", lambda e: self.refresh())
            for p in range(10):
                ttk.Button(pages, text=str(p), width=2,
                           command=lambda p=p: self.go_page(p)).pack(
                               side="left")
            self.count = ttk.Label(pages, text="")
            self.count.pack(side="right")

            cols = ("slot", "page", "name", "mode", "rx", "tx", "power",
                    "bw", "details")
            heads = ("Memory", "Page", "Name", "Mode", "RX MHz", "TX MHz",
                     "Power", "Width", "Settings")
            widths = (70, 45, 170, 60, 95, 95, 60, 70, 150)
            self.tree = ttk.Treeview(mid, columns=cols, show="headings",
                                     selectmode="browse", height=14)
            for c, h, w in zip(cols, heads, widths):
                self.tree.heading(c, text=h)
                self.tree.column(c, width=w, anchor="w",
                                 stretch=(c in ("name", "details")))
            self.tree.tag_configure("empty", foreground="grey")
            self.tree.tag_configure("bad", foreground="red")
            self.tree.tag_configure("pagestart", background="#eef2f7")
            sb = ttk.Scrollbar(mid, orient="vertical",
                               command=self.tree.yview)
            self.tree.configure(yscrollcommand=sb.set)
            self.tree.pack(side="left", fill="both", expand=True)
            sb.pack(side="left", fill="y")
            self.tree.bind("<<TreeviewSelect>>", self.on_select)

        def _build_form(self):
            form = ttk.LabelFrame(self.mem_tab, text="Memory", padding=6)
            form.pack(fill="x", pady=6)
            self.form_title = tk.StringVar()
            ttk.Label(form, textvariable=self.form_title,
                      font=("TkDefaultFont", 10, "bold")).grid(
                          row=0, column=0, columnspan=8, sticky="w")

            self.v_name = tk.StringVar()
            self.v_mode = tk.StringVar()
            self.v_rx = tk.StringVar()
            self.v_tx = tk.StringVar()
            self.v_power = tk.StringVar()
            self.v_bw = tk.StringVar()
            self.v_rxonly = tk.BooleanVar()
            self.v_a_rx = tk.StringVar()
            self.v_a_tx = tk.StringVar()
            self.v_ts = tk.StringVar()

            def field(row, col, text, widget):
                ttk.Label(form, text=text).grid(row=row, column=col,
                                                sticky="e", padx=(8, 4),
                                                pady=2)
                widget.grid(row=row, column=col + 1, sticky="w", pady=2)
                return widget

            field(1, 0, "Name", ttk.Entry(form, textvariable=self.v_name,
                                          width=22))
            ttk.Button(form, text="Auto", width=5,
                       command=self.auto_name).grid(row=1, column=2,
                                                    sticky="w")
            mode = field(1, 3, "Mode", ttk.Combobox(
                form, textvariable=self.v_mode, values=MODES[1:], width=8,
                state="readonly"))
            mode.bind("<<ComboboxSelected>>", lambda e: self.mode_fields())
            field(1, 5, "Power", ttk.Combobox(
                form, textvariable=self.v_power,
                values=list(POWERS.values()), width=8))
            field(2, 0, "RX MHz", ttk.Entry(form, textvariable=self.v_rx,
                                            width=14))
            field(2, 3, "TX MHz", ttk.Entry(form, textvariable=self.v_tx,
                                            width=14))
            field(2, 5, "Width", ttk.Combobox(
                form, textvariable=self.v_bw, values=BANDWIDTHS, width=8,
                state="readonly"))
            ttk.Checkbutton(form, text="RX only",
                            variable=self.v_rxonly).grid(row=2, column=7,
                                                         sticky="w",
                                                         padx=8)

            # The mode's own settings: tones, color codes or CANs
            self.l_a_rx = ttk.Label(form)
            self.l_a_rx.grid(row=3, column=0, sticky="e", padx=(8, 4))
            self.c_a_rx = ttk.Combobox(form, textvariable=self.v_a_rx,
                                       width=12, state="readonly")
            self.c_a_rx.grid(row=3, column=1, sticky="w")
            self.l_a_tx = ttk.Label(form)
            self.l_a_tx.grid(row=3, column=3, sticky="e", padx=(8, 4))
            self.c_a_tx = ttk.Combobox(form, textvariable=self.v_a_tx,
                                       width=8, state="readonly")
            self.c_a_tx.grid(row=3, column=4, sticky="w")
            self.l_ts = ttk.Label(form, text="Timeslot")
            self.l_ts.grid(row=3, column=5, sticky="e", padx=(8, 4))
            self.c_ts = ttk.Combobox(form, textvariable=self.v_ts,
                                     values=["1", "2"], width=8,
                                     state="readonly")
            self.c_ts.grid(row=3, column=6, sticky="w")

            buttons = ttk.Frame(form)
            buttons.grid(row=4, column=0, columnspan=8, sticky="w",
                         pady=(8, 0))
            for text, cmd in (("Apply", self.apply),
                              ("New here", self.new_here),
                              ("Delete", self.delete),
                              ("Copy", self.copy),
                              ("Cut", self.cut),
                              ("Paste", self.paste)):
                ttk.Button(buttons, text=text, command=cmd).pack(
                    side="left", padx=(0, 4))
            self.hint = ttk.Label(buttons, foreground="#a05000")
            self.hint.pack(side="left", padx=8)

        def _build_settings(self):
            tab = self.set_tab
            self.set_vars = []
            self.set_widgets = []
            for n, group in enumerate(GROUPS):
                box = ttk.LabelFrame(tab, text=group, padding=6)
                box.grid(row=n // 3, column=n % 3, sticky="nsew", padx=4,
                         pady=4)
                row = 0
                for f in FIELDS:
                    if f.group != group:
                        continue
                    ttk.Label(box, text=f.label).grid(row=row, column=0,
                                                      sticky="e", padx=(0, 4),
                                                      pady=1)
                    var = tk.StringVar()
                    if f.choices is not None:
                        w = ttk.Combobox(box, textvariable=var,
                                         values=f.choices, state="readonly",
                                         width=11)
                    else:
                        w = ttk.Entry(box, textvariable=var, width=14)
                    w.grid(row=row, column=1, sticky="w", pady=1)
                    if f.hint:
                        ttk.Label(box, text=f.hint, foreground="grey").grid(
                            row=row + 1, column=1, sticky="w")
                        row += 1
                    row += 1
                    self.set_vars.append(var)
                    self.set_widgets.append(w)
            for c in range(3):
                tab.columnconfigure(c, weight=1)

            buttons = ttk.Frame(tab)
            buttons.grid(row=(len(GROUPS) + 2) // 3, column=0, columnspan=3,
                         sticky="w", pady=(8, 0))
            for label, cmd in (("Apply settings", self.apply_settings),
                               ("Undo changes", self.load_settings),
                               ("Defaults", self.default_settings)):
                ttk.Button(buttons, text=label, command=cmd).pack(
                    side="left", padx=(0, 4))
            self.set_hint = ttk.Label(buttons, foreground="#a05000",
                                      wraplength=600)
            self.set_hint.pack(side="left", padx=8)
            self.set_info = ttk.Label(tab, foreground="grey",
                                      wraplength=860)
            self.set_info.grid(row=(len(GROUPS) + 2) // 3 + 1, column=0,
                               columnspan=3, sticky="w", pady=(6, 0))
            self.load_settings()

        # Settings ------------------------------------------------------

        def record(self, rec):
            """A record's bytes, the firmware's defaults if not stored."""
            raw = self.records.get(rec) if self.records else None
            return raw if raw is not None else default_record(rec)

        def load_settings(self):
            have = self.records is not None
            for f, var, w in zip(FIELDS, self.set_vars, self.set_widgets):
                var.set(f.text(self.record(f.rec)) if have else "")
                if f.choices is not None:
                    w.configure(state="readonly" if have else "disabled")
                else:
                    w.configure(state="normal" if have else "disabled")
            self.set_hint.configure(text="")
            if have:
                self.set_info.configure(text=record_summary(self.records))
            else:
                self.set_info.configure(
                    text="No settings: read the radio, or open a whole "
                    "storage file (32 kB); a memory table alone (16 kB) "
                    "has none.")

        def apply_settings(self):
            if self.records is None:
                return
            changed = {}
            errors = []
            for f, var in zip(FIELDS, self.set_vars):
                if f.choices is not None and var.get() not in f.choices:
                    continue  # A value this tool does not know: kept
                try:
                    value = f.value(var.get())
                except ValueError as e:
                    errors.append(str(e))
                    continue
                raw = changed.get(f.rec)
                if raw is None:
                    raw = bytearray(self.record(f.rec))
                    changed[f.rec] = raw
                f.put(raw, value)
            if errors:
                self.set_hint.configure(text="; ".join(errors))
                return
            n = 0
            for rec, raw in changed.items():
                # Defaults not stored stay so: the firmware's own default
                # (the build's locator) keeps its say
                if rec not in self.records and raw == default_record(rec):
                    continue
                if self.records.get(rec) != raw:
                    self.records[rec] = raw
                    n += 1
            if n:
                self.dirty = True
                self.refresh()
            self.load_settings()
            self.set_hint.configure(
                text="Applied: Write radio to send them" if n else
                "Nothing changed")

        def default_settings(self):
            if self.records is None:
                return
            for f, var in zip(FIELDS, self.set_vars):
                var.set(f.text(default_record(f.rec)))
            self.set_hint.configure(
                text="The firmware defaults: Apply settings to keep them")

        def _build_log(self):
            self.status = tk.StringVar(value=BURN_MODE_HINT)
            ttk.Label(self.root, textvariable=self.status, padding=(6, 0),
                      wraplength=880).pack(fill="x")
            self.log = tk.Text(self.root, height=6, state="disabled",
                               font=("TkFixedFont", 9))
            self.log.pack(fill="both", padx=6, pady=6)

        # Table ---------------------------------------------------------

        def refresh(self):
            keep = self.selected
            self.tree.delete(*self.tree.get_children())
            page = self.page.get()
            if page == "All":
                slots = range(SLOTS)
            else:
                first = int(page) * PAGE_ROWS
                slots = range(first, min(first + PAGE_ROWS, SLOTS))
            for i in slots:
                mem = self.memories[i]
                tags = []
                if i % PAGE_ROWS == 0 and page == "All":
                    tags.append("pagestart")
                if mem is None:
                    values = ("M%03u" % (i + 1), i // PAGE_ROWS, "-", "", "",
                              "", "", "", "")
                    tags.append("empty")
                else:
                    if mem.problems():
                        tags.append("bad")
                    values = ("M%03u" % (i + 1), i // PAGE_ROWS,
                              mem.shown_name(), mem.mode_name(),
                              "%.5f" % (mem.rx / 1e6),
                              "%.5f" % (mem.tx / 1e6), mem.power_label(),
                              BANDWIDTHS[mem.bandwidth]
                              if mem.bandwidth < 2 else "?",
                              mem.details())
                self.tree.insert("", "end", iid=str(i), values=values,
                                 tags=tags)
            used = sum(m is not None for m in self.memories)
            self.count.configure(text="%u memories%s" % (
                used, ", not saved" if self.dirty else ""))
            if self.tree.exists(str(keep)):
                self.tree.selection_set(str(keep))
                self.tree.see(str(keep))

        def go_page(self, p):
            if p >= PAGES:
                return
            self.page.set(str(p))
            self.selected = p * PAGE_ROWS
            self.refresh()
            self.select(self.selected)

        def on_select(self, _event):
            sel = self.tree.selection()
            if sel:
                self.select(int(sel[0]))

        def select(self, i):
            self.selected = i
            mem = self.memories[i]
            self.form_title.set("M%03u, page %u%s" % (
                i + 1, i // PAGE_ROWS, "  (empty: Apply saves a new one)"
                if mem is None else ""))
            self.load_form(mem if mem is not None else Memory())
            if mem is None:
                self.v_name.set("")

        # Form ----------------------------------------------------------

        def load_form(self, mem):
            self.v_name.set(mem.name)
            self.v_mode.set(mem.mode_name())
            self.v_rx.set("%.5f" % (mem.rx / 1e6))
            self.v_tx.set("%.5f" % (mem.tx / 1e6))
            self.v_power.set(mem.power_label())
            self.v_bw.set(BANDWIDTHS[mem.bandwidth]
                          if mem.bandwidth < 2 else BANDWIDTHS[1])
            self.v_rxonly.set(mem.rx_only)
            self.mode_fields(mem)
            self.hint.configure(text="; ".join(mem.problems()))

        def mode_fields(self, mem=None):
            """The mode's own settings, from mem or left as they are."""
            mode = (MODES.index(self.v_mode.get())
                    if self.v_mode.get() in MODES else MODE_FM)
            tones = ["Off"] + [ctcss_label(t) for t in range(len(CTCSS))]
            nibbles = [str(n) for n in range(16)]
            show = mode in (MODE_FM, MODE_DMR, MODE_M17)
            for w in (self.l_a_rx, self.c_a_rx, self.l_a_tx, self.c_a_tx):
                if show:
                    w.grid()
                else:
                    w.grid_remove()
            if mode == MODE_DMR:
                self.l_ts.grid()
                self.c_ts.grid()
            else:
                self.l_ts.grid_remove()
                self.c_ts.grid_remove()

            if mode == MODE_FM:
                self.l_a_rx.configure(text="RX CTCSS")
                self.l_a_tx.configure(text="TX CTCSS")
                self.c_a_rx.configure(values=tones)
                self.c_a_tx.configure(values=tones)
                if mem is not None and mem.mode == MODE_FM:
                    self.v_a_rx.set("Off" if mem.rx_tone is None
                                    else ctcss_label(mem.rx_tone))
                    self.v_a_tx.set("Off" if mem.tx_tone is None
                                    else ctcss_label(mem.tx_tone))
                elif self.v_a_rx.get() not in tones:
                    self.v_a_rx.set("Off")
                    self.v_a_tx.set("Off")
            elif mode in (MODE_DMR, MODE_M17):
                what = "color code" if mode == MODE_DMR else "CAN"
                self.l_a_rx.configure(text="RX " + what)
                self.l_a_tx.configure(text="TX " + what)
                self.c_a_rx.configure(values=nibbles)
                self.c_a_tx.configure(values=nibbles)
                if mem is not None and mem.mode == mode:
                    rx, tx = mem.dmr_cc if mode == MODE_DMR else mem.m17_can
                    self.v_a_rx.set(str(rx))
                    self.v_a_tx.set(str(tx))
                    self.v_ts.set(str(mem.dmr_timeslot or 1))
                else:
                    default = "1" if mode == MODE_DMR else "0"
                    self.v_a_rx.set(default)
                    self.v_a_tx.set(default)
                    self.v_ts.set("1")

        def form_memory(self):
            """The memory picked with the form's values, or None and why."""
            base = self.memories[self.selected]
            mem = base.copy() if base is not None else Memory()
            try:
                rx = round(float(self.v_rx.get().replace(",", ".")) * 1e6)
                tx = round(float(self.v_tx.get().replace(",", ".")) * 1e6)
            except ValueError:
                return None, "The frequencies are numbers in MHz"
            name = self.v_name.get()
            try:
                name.encode("ascii")
            except UnicodeEncodeError:
                return None, "The radio shows plain ASCII names only"
            # A mode this tool does not know is kept as it is
            mode = (MODES.index(self.v_mode.get())
                    if self.v_mode.get() in MODES else mem.mode)
            mem.mode = mode
            mem.rx = rx
            mem.tx = tx
            mem.bandwidth = BANDWIDTHS.index(self.v_bw.get())
            mem.rx_only = self.v_rxonly.get()
            power = self.v_power.get().strip()
            powers = {v: k for k, v in POWERS.items()}
            if power in powers:
                mem.power = powers[power]
            elif power != mem.power_label():
                try:
                    mem.power = int(power.lower().replace("mw", "").strip())
                except ValueError:
                    return None, "Power: 1 W, 2.5 W, 5 W or a number of mW"
            if mode == MODE_FM:
                def tone(text):
                    if text == "Off":
                        return None
                    return [ctcss_label(t) for t in
                            range(len(CTCSS))].index(text)
                mem.rx_tone = tone(self.v_a_rx.get())
                mem.tx_tone = tone(self.v_a_tx.get())
            elif mode == MODE_DMR:
                mem.dmr_cc = (int(self.v_a_rx.get()), int(self.v_a_tx.get()))
                mem.dmr_timeslot = int(self.v_ts.get())
            elif mode == MODE_M17:
                mem.m17_can = (int(self.v_a_rx.get()),
                               int(self.v_a_tx.get()))
            mem.name = name if name.strip() else mem.auto_name()
            problems = mem.problems()
            if problems:
                return None, "; ".join(problems)
            return mem, ""

        def auto_name(self):
            mem, why = self.form_memory()
            if mem is None:
                self.hint.configure(text=why)
                return
            self.v_name.set(mem.auto_name())

        def set_memory(self, i, mem):
            self.memories[i] = mem
            self.dirty = True
            self.refresh()
            self.select(i)

        def apply(self):
            mem, why = self.form_memory()
            if mem is None:
                self.hint.configure(text=why)
                return
            hint = ""
            if len(mem.shown_name()) > NAME_SHOWN:
                hint = "The radio shows the first %u characters" % NAME_SHOWN
            self.set_memory(self.selected, mem)
            self.hint.configure(text=hint)

        def new_here(self):
            if self.memories[self.selected] is not None:
                if not messagebox.askyesno(
                        "C62 memories", "Replace M%03u with a new memory?"
                        % (self.selected + 1)):
                    return
            mem = Memory()
            mem.name = mem.auto_name()
            self.set_memory(self.selected, mem)

        def delete(self):
            if self.memories[self.selected] is not None:
                self.set_memory(self.selected, None)

        def copy(self):
            mem = self.memories[self.selected]
            if mem is not None:
                self.clipboard = mem.copy()
                self.hint.configure(text="M%03u copied: pick a place and "
                                    "Paste" % (self.selected + 1))

        def cut(self):
            self.copy()
            self.delete()

        def paste(self):
            if self.clipboard is None:
                return
            if self.memories[self.selected] is not None:
                if not messagebox.askyesno(
                        "C62 memories", "Overwrite M%03u?"
                        % (self.selected + 1)):
                    return
            self.set_memory(self.selected, self.clipboard.copy())

        # Files ---------------------------------------------------------

        def load_table(self, data, path=None):
            try:
                records, memories = parse_storage(data)
            except TableError as e:
                messagebox.showerror("C62 memories", str(e))
                return False
            self.records = records
            self.memories = memories
            self.path = path
            self.dirty = False
            self.refresh()
            self.select(self.selected)
            self.load_settings()
            return True

        def image(self):
            """What a save or a write sends: the whole storage area, or
            the memory table alone when there are no settings."""
            table = build_table(self.memories)
            if self.records is None:
                return TABLE_ADDR, table
            return STORAGE_ADDR, build_eeep(self.records) + table

        def open_file(self, path=None):
            if not self.discard_ok():
                return
            if path is None:
                path = filedialog.askopenfilename(
                    title="Open a storage area or a memory table",
                    filetypes=[("Storage or memories", "*.bin"),
                               ("All", "*")])
            if not path:
                return
            with open(path, "rb") as f:
                if self.load_table(f.read(), path):
                    self.say("Opened %s" % path)

        def save_file(self):
            path = filedialog.asksaveasfilename(
                title="Save the memories and settings",
                defaultextension=".bin",
                initialfile=os.path.basename(self.path or "storage.bin"),
                filetypes=[("Storage or memories", "*.bin")])
            if not path:
                return
            with open(path, "wb") as f:
                f.write(self.image()[1])
            self.path = path
            self.dirty = False
            self.refresh()
            self.say("Saved %s" % path)

        def discard_ok(self):
            return (not self.dirty) or messagebox.askyesno(
                "C62 memories", "The changes are not saved. Discard them?")

        def quit(self):
            if self.busy:
                return
            if self.discard_ok():
                self.root.destroy()

        # Radio ---------------------------------------------------------

        def pick_cskburn(self):
            path = filedialog.askopenfilename(title="cskburn")
            if path:
                self.cskburn.set(path)

        def tool(self):
            path = os.path.expanduser(self.cskburn.get().strip())
            if not path or not os.access(path, os.X_OK):
                messagebox.showerror(
                    "C62 memories", "Pick the cskburn program: "
                    "https://github.com/LISTENAI/cskburn/releases")
                return None
            save_config({"port": self.port.get(), "cskburn": path})
            return path

        def say(self, text):
            self.status.set(text)

        def append_log(self, text):
            self.log.configure(state="normal")
            self.log.insert("end", text)
            self.log.see("end")
            self.log.configure(state="disabled")

        def run(self, cmd, done):
            """Run cskburn in the background, its output in the log."""
            self.busy = True
            self.btn_read.state(["disabled"])
            self.btn_write.state(["disabled"])
            self.append_log("$ %s\n" % " ".join(cmd))

            def work():
                try:
                    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE,
                                            stderr=subprocess.STDOUT,
                                            text=True, errors="replace")
                    for line in proc.stdout:
                        self.root.after(0, self.append_log, line)
                    code = proc.wait()
                except OSError as e:
                    self.root.after(0, self.append_log, "%s\n" % e)
                    code = -1
                self.root.after(0, finish, code)

            def finish(code):
                self.busy = False
                self.btn_read.state(["!disabled"])
                self.btn_write.state(["!disabled"])
                done(code)

            threading.Thread(target=work, daemon=True).start()

        def read_radio(self):
            tool = self.tool()
            if tool is None or not self.discard_ok():
                return
            if not messagebox.askokcancel("Read radio", BURN_MODE_HINT):
                return
            tmp = tempfile.mkdtemp(prefix="c62mem")
            path = os.path.join(tmp, "storage.bin")
            self.say("Reading the settings and memories…")

            def done(code):
                if code != 0 or not os.path.exists(path):
                    self.say("Reading failed: is the radio in burn mode? "
                             + BURN_MODE_HINT)
                    return
                with open(path, "rb") as f:
                    data = f.read()
                os.makedirs(backup_dir(), exist_ok=True)
                stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
                backup = os.path.join(backup_dir(),
                                      "storage-%s.bin" % stamp)
                with open(backup, "wb") as f:
                    f.write(data)
                shutil.rmtree(tmp, ignore_errors=True)
                if self.load_table(data):
                    self.say("Read the settings and %u memories; a copy is "
                             "in %s"
                             % (sum(m is not None for m in self.memories),
                                backup))

            self.run(cskburn_read_cmd(tool, self.port.get(), path,
                                      STORAGE_ADDR, STORAGE_SIZE), done)

        def write_radio(self):
            tool = self.tool()
            if tool is None:
                return
            used = sum(m is not None for m in self.memories)
            try:
                addr, data = self.image()
            except TableError as e:
                messagebox.showerror("C62 memories", str(e))
                return
            what = ("the settings and these %u memories" if self.records
                    is not None else "these %u memories") % used
            if not messagebox.askokcancel(
                    "Write radio",
                    "Write %s to the radio, replacing what it holds? Only "
                    "0x%x to 0x%x (%u kB) is written.\n\n%s"
                    % (what, addr, addr + len(data), len(data) // 1024,
                       BURN_MODE_HINT)):
                return
            tmp = tempfile.mkdtemp(prefix="c62mem")
            path = os.path.join(tmp, "storage.bin")
            with open(path, "wb") as f:
                f.write(data)
            self.say("Writing %s…" % what)

            def done(code):
                shutil.rmtree(tmp, ignore_errors=True)
                if code != 0:
                    self.say("Writing failed: is the radio in burn mode? "
                             + BURN_MODE_HINT)
                    return
                self.dirty = False
                self.refresh()
                self.say("Written and verified: power the radio off and "
                         "on to use them")

            self.run(cskburn_write_cmd(tool, self.port.get(), path, addr),
                     done)

    root = tk.Tk()
    editor = Editor(root)
    if path:
        editor.open_file(path)
    root.mainloop()


def main():
    ap = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    ap.add_argument("file", nargs="?",
                    help="a storage area (32 kB) or a memory table (16 kB)")
    ap.add_argument("--list", action="store_true",
                    help="print the settings and memories of FILE, no "
                    "window")
    args = ap.parse_args()
    if args.list:
        if not args.file:
            ap.error("--list needs a FILE")
        try:
            list_table(args.file)
        except TableError as e:
            sys.exit(str(e))
        return
    run_gui(args.file)


if __name__ == "__main__":
    main()
