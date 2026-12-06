# SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
#
# SPDX-License-Identifier: GPL-3.0-or-later

#
# CMake configuration file for the Retevis C62 OpenRTX target
#
cmake_minimum_required(VERSION 3.20.0)

zephyr_compile_definitions(PSRAM_CHIP_SIZE=4) # 4MBytes PSRAM!

target_sources(app
  PRIVATE
    ${OPENRTX_ROOT}/platform/mcu/CSK6011B/drivers/delays.c

    ${OPENRTX_ROOT}/platform/drivers/GPIO/gpio_zephyr.c
    ${OPENRTX_ROOT}/platform/drivers/GPIO/gpio_bk4819.c
    ${OPENRTX_ROOT}/platform/drivers/SPI/spi_zephyr.c
    ${OPENRTX_ROOT}/platform/drivers/SPI/spi_zephyr_bus.c
    ${OPENRTX_ROOT}/platform/drivers/I2C/i2c_bitbang.c

    ${OPENRTX_ROOT}/platform/drivers/baseband/BK4819.c
    ${OPENRTX_ROOT}/platform/drivers/baseband/BK1080.c

    ${OPENRTX_ROOT}/platform/drivers/NVM/flash_zephyr.c
    ${OPENRTX_ROOT}/platform/drivers/NVM/eeep.c
    ${OPENRTX_ROOT}/platform/drivers/NVM/nvmem_C62.c
    ${OPENRTX_ROOT}/platform/drivers/NVM/cps_io_C62.c

    ${OPENRTX_ROOT}/platform/drivers/display/display_c62.c
    ${OPENRTX_ROOT}/platform/drivers/baseband/radio_C62.cpp
    ${OPENRTX_ROOT}/platform/drivers/keyboard/keyboard_c62.c
    ${OPENRTX_ROOT}/platform/drivers/audio/audio_c62.c
    ${OPENRTX_ROOT}/platform/drivers/audio/csk6_codec.c

    ${OPENRTX_ROOT}/platform/targets/c62/platform.c
    ${OPENRTX_ROOT}/platform/targets/c62/hwconfig.c
    ${OPENRTX_ROOT}/platform/targets/c62/dsp.c
    ${OPENRTX_ROOT}/platform/targets/c62/lsf.c
)

#
# Experimental RX options, set with e.g.
#   west build -b c62 -d build_c62 . -- -DC62_BASEBAND_DUMP_BAUD=2000000
# CMake caches them in the build directory: pass them again with a new value
# or use a fresh build directory to change them.
#
# C62_WIDE_RX: widest BK4819 RX channel filter in M17 mode (REG_43 0x7e28).
# C62_BASEBAND_DUMP: stream the raw 48 kHz RX audio over the console UART,
#   muting the log. See platform/drivers/audio/baseband_dump_c62.h and
#   scripts/c62_bbdump.py.
# C62_REG43_SWEEP: in M17 RX, cycle REG_43 through test values, each for
#   C62_REG43_SWEEP_MS. Use it with the dump to measure each setting.
#
option(C62_WIDE_RX "Widest BK4819 RX filter in M17 mode" ON)
option(C62_BASEBAND_DUMP "Stream raw RX baseband over UART" OFF)
# The C62 programming cables top out at 115200 baud (11.5 kB/s), far below
# the 96 kB/s of a 48 kHz s16 stream: use burst mode there. Streaming needs
# at least 1500000 baud for s16 or 921600 for 12-bit samples.
set(C62_BASEBAND_DUMP_BAUD 115200 CACHE STRING "Baseband dump baud rate")
set(C62_BASEBAND_DUMP_FORMAT 1 CACHE STRING
    "Baseband dump sample format: 1 = s16, 2 = 12-bit packed")
option(C62_BASEBAND_DUMP_BURST
       "Fill 1 MiB of PSRAM, send it, repeat (gapless at any baud rate)" ON)
option(C62_REG43_SWEEP "Cycle REG_43 test values in M17 RX" OFF)
# C62_TETRA: TETRA TMO receive mode ("T" under key 5), downlink and uplink,
#   decoded with libtetra, which west fetches to modules/lib/libtetra.
option(C62_TETRA "TETRA receive mode" ON)
# C62_TETRA_IF_DC_FILTER: keep the BK4819 RX IF DC filter on in T mode (the
#   flat audio mode bypasses it). OFF to compare.
option(C62_TETRA_IF_DC_FILTER "BK4819 RX IF DC filter in TETRA mode" ON)
# C62_TETRA_SPEECH: play clear TETRA speech with OpenACELP, which west
#   fetches to modules/lib/openacelp.
option(C62_TETRA_SPEECH "TETRA speech with OpenACELP" ON)
set(C62_REG43_SWEEP_MS 1400 CACHE STRING "REG_43 sweep dwell time, ms")
# C62_DMR: DMR receive mode ("DMR" under key 5, after T), demodulated and
#   decoded in software: colour code, talkgroup, IDs, talker alias.
option(C62_DMR "DMR receive mode" ON)
# C62_NXDN: NXDN48 receive mode ("NXDN" under key 5, after DMR): IDs, RAN,
#   cipher, speech through the DMR vocoder. Needs C62_DMR.
option(C62_NXDN "NXDN48 receive mode" ON)
# C62_DMR_VOICE: DMR speech with mbelib (AMBE+2). mbelib is not fetched by
#   default: the AMBE+2 algorithm is covered by patents in some countries.
#   scripts/c62/fetch_mbelib.sh puts it in modules/lib/mbelib. AUTO (default):
#   on when it is there.
set(C62_DMR_VOICE AUTO CACHE STRING
    "DMR speech with mbelib: AUTO (if fetched), ON, OFF")
# C62_DMR_ENC: AMBE+2 encoder for DMR transmission, OpenDMR. Not fetched by
#   default either (same patents): scripts/c62/fetch_opendmr.sh puts it in
#   modules/lib/opendmr, and build.sh patches it. Needs the DMR voice, whose
#   mbelib it uses. AUTO (default): on when it is there.
set(C62_DMR_ENC AUTO CACHE STRING
    "DMR AMBE+2 encoder with OpenDMR: AUTO (if fetched), ON, OFF")
# C62_DAC_ECHO: capture the DSP's echo reference of the DAC, which shows
#   when the transmitter's samples really leave it (DMR transmission
#   timing). For experiments only: with it no mode receives.
option(C62_DAC_ECHO "Capture the DAC echo reference (no reception)" OFF)
# C62_AM: AM receive mode ("AM" under key 5, after DMR), with the BK4819 AM
#   detector, and VHF reception down to 108 MHz for the air band.
option(C62_AM "AM receive mode and air band" ON)
# C62_ACARS: ACARS receive mode ("ACARS" under key 5, after AM): the AM
#   detector's audio, 2400 bit/s MSK decoded in software.
option(C62_ACARS "ACARS receive mode" ON)
# C62_AIS: AIS receive mode ("AIS" under key 5, after ACARS): the FM
#   discriminator on the wide TETRA path, 9600 bit/s GMSK decoded in
#   software.
option(C62_AIS "AIS receive mode" ON)
# C62_SPECTRUM: spectrum view (MONI + 0 on the VFO screen), RSSI swept
#   across a range; PTT tunes the VFO to the marker.
option(C62_SPECTRUM "Spectrum view" ON)
# C62_RICH_UI: main screen with a mode badge, the receiver state, call
#   cards and a segmented S-meter (CONFIG_UI_RICH_MAIN).
option(C62_RICH_UI "Rich main screen" ON)
# C62_QTH_GRID: own Maidenhead locator (4 or 6 characters), the centre of
#   the AIS, DMR and TETRA position radar and the origin of the distances
#   shown. Only the default: Settings > Radio > Locator changes it, and it
#   is kept. Empty: no locator until one is set there.
set(C62_QTH_GRID "IL18ul" CACHE STRING "Own Maidenhead locator")

if(C62_WIDE_RX)
  target_compile_definitions(app PRIVATE C62_WIDE_RX)
endif()
if(C62_DAC_ECHO)
  target_compile_definitions(app PRIVATE C62_DAC_ECHO)
endif()
if(C62_REG43_SWEEP)
  target_compile_definitions(app PRIVATE C62_REG43_SWEEP
                             C62_REG43_SWEEP_MS=${C62_REG43_SWEEP_MS})
endif()
if(C62_BASEBAND_DUMP)
  target_sources(app PRIVATE
    ${OPENRTX_ROOT}/platform/drivers/audio/baseband_dump_c62.c)
  target_compile_definitions(app PRIVATE C62_BASEBAND_DUMP
    C62_BASEBAND_DUMP_BAUD=${C62_BASEBAND_DUMP_BAUD}
    C62_BASEBAND_DUMP_FORMAT=${C62_BASEBAND_DUMP_FORMAT})
  if(C62_BASEBAND_DUMP_BURST)
    target_compile_definitions(app PRIVATE C62_BASEBAND_DUMP_BURST=1)
  else()
    target_compile_definitions(app PRIVATE C62_BASEBAND_DUMP_BURST=0)
  endif()
endif()
if(C62_TETRA)
  set(C62_LIBTETRA ${WEST_TOPDIR}/modules/lib/libtetra)
  if(NOT EXISTS ${C62_LIBTETRA}/CMakeLists.txt)
    message(FATAL_ERROR "libtetra not found in ${C62_LIBTETRA}: run "
                        "'west update --group-filter +csk6', or build with "
                        "-DC62_TETRA=OFF")
  endif()
  # Receive only, in the clear: the TEA and identity decryption code is not
  # built. The TMO uplink decoder is, for listening to a cell's uplink.
  set(TETRA_ENABLE_CRYPTO OFF)
  set(TETRA_UPLINK_DECODE ON)
  add_subdirectory(${C62_LIBTETRA} ${CMAKE_BINARY_DIR}/libtetra)
  # Build it with the Zephyr compiler flags (CPU, FPU, ABI). Copied, not
  # linked: libtetra exports its target for install, and zephyr_interface
  # is in no export set.
  foreach(prop COMPILE_OPTIONS COMPILE_DEFINITIONS INCLUDE_DIRECTORIES)
    set_property(TARGET tetra APPEND PROPERTY ${prop}
                 $<TARGET_PROPERTY:zephyr_interface,INTERFACE_${prop}>)
  endforeach()
  target_include_directories(tetra SYSTEM PRIVATE
    $<TARGET_PROPERTY:zephyr_interface,INTERFACE_SYSTEM_INCLUDE_DIRECTORIES>)
  target_link_libraries(app PRIVATE tetra)
  target_sources(app PRIVATE
    ${OPENRTX_ROOT}/openrtx/src/protocols/TETRA/TetraBurst.c
    ${OPENRTX_ROOT}/openrtx/src/protocols/TETRA/TetraDemod.c
    ${OPENRTX_ROOT}/openrtx/src/protocols/TETRA/TetraCell.c
    ${OPENRTX_ROOT}/openrtx/src/protocols/TETRA/TetraHeard.c
    ${OPENRTX_ROOT}/openrtx/src/protocols/TETRA/TetraScan.c
    ${OPENRTX_ROOT}/openrtx/src/protocols/TETRA/TetraRoam.c
    ${OPENRTX_ROOT}/openrtx/src/protocols/TETRA/TetraSds.c
    ${OPENRTX_ROOT}/openrtx/src/protocols/TETRA/TetraStatus.c
    ${OPENRTX_ROOT}/openrtx/src/rtx/OpMode_TETRA.cpp)
  target_compile_definitions(app PRIVATE CONFIG_TETRA)
  if(C62_TETRA_IF_DC_FILTER)
    target_compile_definitions(app PRIVATE C62_TETRA_IF_DC_FILTER)
  endif()

  if(C62_TETRA_SPEECH)
    set(C62_OPENACELP ${WEST_TOPDIR}/modules/lib/openacelp)
    if(NOT EXISTS ${C62_OPENACELP}/src/oa_tables_tetra.c)
      message(FATAL_ERROR "OpenACELP not found in ${C62_OPENACELP}: run "
                          "'west update --group-filter +csk6', or build with "
                          "-DC62_TETRA_SPEECH=OFF")
    endif()
    target_sources(app PRIVATE
      ${C62_OPENACELP}/src/oa_dsp.c
      ${C62_OPENACELP}/src/oa_bits.c
      ${C62_OPENACELP}/src/oa_dec.c
      ${C62_OPENACELP}/src/oa_tables_tetra.c)
    target_include_directories(app PRIVATE
      ${C62_OPENACELP}/include ${C62_OPENACELP}/src)
    target_compile_definitions(app PRIVATE CONFIG_TETRA_SPEECH)
  endif()
  target_sources(app PRIVATE
    ${OPENRTX_ROOT}/openrtx/src/protocols/TETRA/TetraSpeech.c
    ${OPENRTX_ROOT}/openrtx/src/protocols/TETRA/TetraTones.c)
endif()

if(C62_DMR)
  set(C62_DMR_SRC ${OPENRTX_ROOT}/openrtx/src/protocols/DMR)
  target_sources(app PRIVATE
    ${C62_DMR_SRC}/dmr_demod.c
    ${C62_DMR_SRC}/dmr_proto.c
    ${C62_DMR_SRC}/dmr_fec.c
    ${C62_DMR_SRC}/dmr_data.c
    ${C62_DMR_SRC}/dmr_lrrp.c
    ${C62_DMR_SRC}/dmr_track.c
    ${C62_DMR_SRC}/dmr_site.c
    ${C62_DMR_SRC}/dmr_trellis.c
    ${C62_DMR_SRC}/dmr_voice.c
    ${C62_DMR_SRC}/DmrSpeech.c
    ${OPENRTX_ROOT}/openrtx/src/rtx/OpMode_DMR_RX.cpp)
  # The DMR decoder includes its headers by bare name
  target_include_directories(app PRIVATE
    ${OPENRTX_ROOT}/openrtx/include/protocols/DMR)
  # The C62 discriminator has the normal polarity (+3 = positive deviation),
  # as in M17. The demodulator still flips by itself if it is wrong.
  target_compile_definitions(app PRIVATE CONFIG_DMR_RX
                             DMR_DEFAULT_POLARITY=1.0f)

  set(C62_MBELIB ${WEST_TOPDIR}/modules/lib/mbelib)
  if(C62_DMR_VOICE STREQUAL "AUTO")
    if(EXISTS ${C62_MBELIB}/mbelib.c)
      set(c62_dmr_voice ON)
    else()
      set(c62_dmr_voice OFF)
    endif()
  else()
    set(c62_dmr_voice ${C62_DMR_VOICE})
  endif()
  if(c62_dmr_voice)
    if(NOT EXISTS ${C62_MBELIB}/mbelib.c)
      message(FATAL_ERROR "C62_DMR_VOICE needs mbelib in ${C62_MBELIB}: run "
                          "scripts/c62/fetch_mbelib.sh")
    endif()
    set(C62_MBELIB_SRCS
      ${C62_MBELIB}/mbelib.c
      ${C62_MBELIB}/ambe3600x2450.c
      ${C62_MBELIB}/ecc.c)
    # A library of its own, so its options apply (source properties set here
    # would not reach the app target, created in another directory). Built
    # with the Zephyr compiler flags (CPU, FPU, ABI), then: no warnings
    # (upstream desktop code), -O2, single precision float literals for the
    # M33's single precision FPU (double literals are emulated in software),
    # and the fast cosf()/rand() of mbe_fastmath.h. Without these the vocoder
    # is several times slower than real time.
    add_library(mbelib STATIC ${C62_MBELIB_SRCS})
    target_link_libraries(mbelib PRIVATE zephyr_interface)
    target_include_directories(mbelib PUBLIC ${C62_MBELIB})
    target_compile_options(mbelib PRIVATE -w -O2 -fsingle-precision-constant
      -include ${C62_DMR_SRC}/mbe_fastmath.h)
    target_link_libraries(app PRIVATE mbelib)
    target_compile_definitions(app PRIVATE DMR_VOICE_ENABLED)
  endif()

  # AUTO: with OpenDMR there, and the DMR voice it needs
  set(C62_OPENDMR ${WEST_TOPDIR}/modules/lib/opendmr)
  if(C62_DMR_ENC STREQUAL "AUTO")
    if(c62_dmr_voice AND EXISTS ${C62_OPENDMR}/encoder/mbeenc.cpp)
      set(c62_dmr_enc ON)
    else()
      set(c62_dmr_enc OFF)
    endif()
  else()
    set(c62_dmr_enc ${C62_DMR_ENC})
  endif()
  if(c62_dmr_enc AND NOT c62_dmr_voice)
    message(FATAL_ERROR "C62_DMR_ENC needs the DMR voice (C62_DMR_VOICE)")
  endif()
  if(c62_dmr_enc)
    if(NOT EXISTS ${C62_OPENDMR}/encoder/mbeenc.cpp)
      message(FATAL_ERROR "C62_DMR_ENC needs OpenDMR in ${C62_OPENDMR}: run "
                          "scripts/c62/fetch_opendmr.sh")
    endif()
    # OpenDMR's encoder against the mbelib above, whose decoder state its
    # quantisation predicts from; its analysis state in SRAM
    # (opendmr/imbe_vocoder_c62.cpp in place of its imbe_vocoder.cc). The
    # basic operators are inline after build.sh's patch: no basicop2.cc.
    # An object library: nothing references its thread, which a static one
    # would leave out.
    set(c62_opendmr_enc ${C62_OPENDMR}/encoder)
    add_library(opendmr_enc OBJECT
      ${c62_opendmr_enc}/aux_sub.cc
      ${c62_opendmr_enc}/ch_encode.cc
      ${c62_opendmr_enc}/dc_rmv.cc
      ${c62_opendmr_enc}/dsp_sub.cc
      ${c62_opendmr_enc}/encode.cc
      ${c62_opendmr_enc}/imbe_vocoder_impl.cc
      ${c62_opendmr_enc}/math_sub.cc
      ${c62_opendmr_enc}/pe_lpf.cc
      ${c62_opendmr_enc}/pitch_est.cc
      ${c62_opendmr_enc}/pitch_ref.cc
      ${c62_opendmr_enc}/qnt_sub.cc
      ${c62_opendmr_enc}/rand_gen.cc
      ${c62_opendmr_enc}/sa_encode.cc
      ${c62_opendmr_enc}/tbls.cc
      ${c62_opendmr_enc}/v_uv_det.cc
      ${c62_opendmr_enc}/cgolay24128.cpp
      ${c62_opendmr_enc}/mbeenc.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/opendmr/imbe_vocoder_c62.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/opendmr/dmr_tx_enc.cpp)
    target_link_libraries(opendmr_enc PRIVATE zephyr_interface)
    # opendmr/mbelib.h (extern "C") ahead of mbelib's own; OpenRTX's headers
    # for the microphone stream, hwconfig.h for its gain
    target_include_directories(opendmr_enc BEFORE PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/opendmr ${c62_opendmr_enc} ${C62_MBELIB}
      ${OPENRTX_ROOT}/openrtx/include ${OPENRTX_ROOT}/platform
      ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_options(opendmr_enc PRIVATE -w -O2
      -fsingle-precision-constant -fno-math-errno)
    # M_PI: strict C++14 hides it in newlib's math.h
    target_compile_definitions(opendmr_enc PRIVATE
      M_PI=3.14159265358979323846 PLATFORM_C62)
    target_link_libraries(app PRIVATE opendmr_enc)
    # DMR transmission: its settings, and the PTT in the DMR mode
    target_sources(app PRIVATE ${C62_DMR_SRC}/dmr_tx.c)
    target_compile_definitions(app PRIVATE CONFIG_DMR_TX)
  else()
    set(c62_dmr_enc OFF)
  endif()
  set(c62_dmr_status "ON (voice ${c62_dmr_voice}, encoder ${c62_dmr_enc})")

  # NXDN48: its own demodulator and decoder, the DMR speech thread
  if(C62_NXDN)
    target_sources(app PRIVATE
      ${OPENRTX_ROOT}/openrtx/src/protocols/NXDN/nxdn_rx.c
      ${OPENRTX_ROOT}/openrtx/src/rtx/OpMode_NXDN.cpp)
    target_compile_definitions(app PRIVATE CONFIG_NXDN)
  endif()
else()
  set(c62_dmr_status OFF)
endif()

if(C62_AM)
  target_compile_definitions(app PRIVATE CONFIG_AM)
endif()

if(C62_ACARS)
  target_sources(app PRIVATE
    ${OPENRTX_ROOT}/openrtx/src/protocols/ACARS/Acars.c
    ${OPENRTX_ROOT}/openrtx/src/rtx/OpMode_ACARS.cpp)
  target_compile_definitions(app PRIVATE CONFIG_ACARS)
endif()

# C62_FM_BROADCAST: broadcast FM radio on the BK1080 (MONI + # on the VFO
#   or memory screen); its audio goes to the speaker amplifier directly.
option(C62_FM_BROADCAST "Broadcast FM radio" ON)
if(C62_FM_BROADCAST)
  target_compile_definitions(app PRIVATE CONFIG_FM_BROADCAST)
endif()

if(C62_AIS)
  target_sources(app PRIVATE
    ${OPENRTX_ROOT}/openrtx/src/protocols/AIS/Ais.c
    ${OPENRTX_ROOT}/openrtx/src/rtx/OpMode_AIS.cpp)
  target_compile_definitions(app PRIVATE CONFIG_AIS)
endif()

if(C62_SPECTRUM)
  target_compile_definitions(app PRIVATE CONFIG_SPECTRUM)
endif()

# Channel memories saved from the radio (cps_io_C62.c): P2 on the VFO
# screen saves the VFO. MONI + * turns the flashlight on and off.
target_compile_definitions(app PRIVATE CONFIG_UI_SAVE_CHANNEL
                                       CONFIG_UI_FLASHLIGHT)

# The locator, set in the menu: the build's one is its default
target_compile_definitions(app PRIVATE CONFIG_QTH_GRID="${C62_QTH_GRID}")

if(C62_RICH_UI)
  # Also the frequency step on macro keys 7 and 8, in place of the
  # brightness, which the settings menu still sets
  target_compile_definitions(app PRIVATE CONFIG_UI_RICH_MAIN
                                         CONFIG_UI_MACRO_STEP)
endif()

# Codec2-mod (split-no-doubles), the M17 speech codec: no allocations of
# its own, the encoder or decoder state is allocated by the codec thread
set(C62_CODEC2_MOD ${WEST_TOPDIR}/modules/lib/codec2-mod)
if(NOT EXISTS ${C62_CODEC2_MOD}/src/codec2_mod.c)
  message(FATAL_ERROR "Codec2-mod not found in ${C62_CODEC2_MOD}: run "
                      "'west update --group-filter +csk6'")
endif()
file(GLOB C62_CODEC2_MOD_SRC ${C62_CODEC2_MOD}/src/*.c)
target_sources(app PRIVATE ${C62_CODEC2_MOD_SRC})
target_include_directories(app PRIVATE ${C62_CODEC2_MOD}/inc)
target_compile_definitions(app PRIVATE CONFIG_CODEC2_MOD)

message(STATUS "C62: wide RX ${C62_WIDE_RX}, TETRA ${C62_TETRA} "
               "(speech ${C62_TETRA_SPEECH}), DMR ${c62_dmr_status}, "
               "AM ${C62_AM}, ACARS ${C62_ACARS}, AIS ${C62_AIS}, FM radio ${C62_FM_BROADCAST}, spectrum ${C62_SPECTRUM}, rich UI ${C62_RICH_UI}, "
               "QTH ${C62_QTH_GRID}, "
               "REG_43 sweep ${C62_REG43_SWEEP}, "
               "baseband dump ${C62_BASEBAND_DUMP} "
               "(${C62_BASEBAND_DUMP_BAUD} baud, format "
               "${C62_BASEBAND_DUMP_FORMAT}, burst ${C62_BASEBAND_DUMP_BURST})")

add_subdirectory(services)
zephyr_library_link_libraries(lsf_client)
zephyr_linker_sources(DATA_SECTIONS lsf_service.ld)

target_include_directories(app
  PRIVATE
    ${OPENRTX_ROOT}/platform/targets/c62
)

target_compile_definitions(app PRIVATE PLATFORM_C62)

#
# DSP firmware, flashed separately at 0x100000 (dsp_firmware partition). The
# firmware does not boot without it, and it must match the audio code, so the
# build pins one image by hash: by default it is downloaded from OpenRTX's
# lsf-zephyr-sdk, or C62_DSP_FIRMWARE (CMake or environment variable) gives a
# local copy for offline builds. Either way it ends up next to zephyr.bin.
#
set(C62_DSP_FIRMWARE_URL
    "https://raw.githubusercontent.com/OpenRTX/lsf-zephyr-sdk/2ac605527dcde3e90c814bb4175546cc7fbd36da/resources/dsp_firmware.bin")
set(C62_DSP_FIRMWARE_SHA256
    "9579b617f048c646465118f6d0b9e1b765b4d7d811ff9c8649c5754fe45a8903")
set(C62_DSP_FIRMWARE_OUT ${CMAKE_BINARY_DIR}/zephyr/dsp_firmware.bin)

if(NOT DEFINED C62_DSP_FIRMWARE AND DEFINED ENV{C62_DSP_FIRMWARE})
  set(C62_DSP_FIRMWARE $ENV{C62_DSP_FIRMWARE})
endif()

# A relative path is from the OpenRTX root. Check the hash here, as a
# mismatch in file(DOWNLOAD) stops with CMake's own error.
if(C62_DSP_FIRMWARE)
  get_filename_component(c62_dsp_local "${C62_DSP_FIRMWARE}" ABSOLUTE
                         BASE_DIR "${OPENRTX_ROOT}")
  if(EXISTS "${c62_dsp_local}")
    file(SHA256 "${c62_dsp_local}" c62_dsp_local_sha256)
  endif()
  if(NOT "${c62_dsp_local_sha256}" STREQUAL "${C62_DSP_FIRMWARE_SHA256}")
    message(FATAL_ERROR "C62_DSP_FIRMWARE ${c62_dsp_local} is missing or is "
                        "not the pinned DSP firmware (sha256 "
                        "${C62_DSP_FIRMWARE_SHA256}).")
  endif()
  configure_file("${c62_dsp_local}" "${C62_DSP_FIRMWARE_OUT}" COPYONLY)
else()
  # Skipped when the file is already there with the expected hash
  file(DOWNLOAD "${C62_DSP_FIRMWARE_URL}" "${C62_DSP_FIRMWARE_OUT}"
       EXPECTED_HASH SHA256=${C62_DSP_FIRMWARE_SHA256}
       TLS_VERIFY ON
       STATUS c62_dsp_status)
  list(GET c62_dsp_status 0 c62_dsp_error)
  if(c62_dsp_error)
    list(GET c62_dsp_status 1 c62_dsp_message)
    message(FATAL_ERROR "Could not get the C62 DSP firmware from "
                        "${C62_DSP_FIRMWARE_URL} (${c62_dsp_message}). Set "
                        "C62_DSP_FIRMWARE to a local copy with sha256 "
                        "${C62_DSP_FIRMWARE_SHA256}.")
  endif()
endif()

message(STATUS "C62 DSP firmware: ${C62_DSP_FIRMWARE_OUT}, flash at 0x100000")
