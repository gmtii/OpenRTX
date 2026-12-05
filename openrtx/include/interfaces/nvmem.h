/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 * 
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NVMEM_H
#define NVMEM_H

#include <stdint.h>
#include "core/cps.h"
#include "core/settings.h"
#include "interfaces/platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Enumeration field for nonvolatile memory device type.
 */
enum nvmType {
    NVM_FLASH = 0, ///< FLASH type non volatile memory
    NVM_EEPROM,    ///< EEPROM type non volatile memory
    NVM_FILE,      ///< File type non volatile memory
    NVM_EEEPROM    ///< Emulated EEPROM type non volatile memory
};

/**
 * Enumeration field for nonvolatile memory properties.
 */
enum nvmProperties {
    NVM_WRITE = 0x100, ///< Device allows write access
    NVM_ERASE = 0x200, ///< Device memory needs to be erased before writing
};

/**
 * Nonvolatile memory device information block. The content of this data structure
 * is defined by the device driver and remains constant.
 */
struct nvmInfo {
    size_t write_size;    ///< Minimum write size (write unit)
    size_t erase_size;    ///< Minimum erase size (erase unit)
    size_t erase_cycles;  ///< Maximum allowed erase cycles of a block
    uint32_t device_info; ///< Device type and flags
};

struct nvmDevice;

/**
 * Nonvolatile memory device driver.
 */
struct nvmOps {
    /**
     * Read data from nonvolatile memory device.
     *
     * @param dev: pointer to NVM device descriptor.
     * @param address: start address of read, byte aligned.
     * @param data: destination buffer for data read.
     * @param len: number of bytes to read.
     * @return 0 on success, negative errno code on fail.
     */
    int (*read)(const struct nvmDevice *dev, uint32_t address, void *data,
                size_t len);

    /**
     * Write data to nonvolatile memory device. On flash memory devices the area
     * has to be erased before the write. This function pointer may be set to
     * NULL if the device does not support writing.
     *
     * @param dev: pointer to NVM device descriptor.
     * @param address: start address for the write, byte aligned.
     * @param data: data to write.
     * @param len: number of bytes to write.
     * @return 0 on success, negative errno code on fail.
     */
    int (*write)(const struct nvmDevice *dev, uint32_t address,
                 const void *data, size_t len);

    /**
     * Erase part or all of the nonvolatile memory.
     * Acceptable values of erase size and offset are subject to hardware-specific
     * multiples of page size and offset. If the device does not support erase
     * this function pointer is set to NULL.
     *
     * @param dev: pointer to NVM device descriptor.
     * @param address: start address for the erase, byte aligned.
     * @param size: size of the area to be erased.
     * @return 0 on success, negative errno code on fail.
     */
    int (*erase)(const struct nvmDevice *dev, uint32_t address, size_t size);

    /**
     * Sync device cache and state to its underlying hardware.
     * If the device does not support sync this function pointer is set to NULL.
     *
     * @param dev: pointer to NVM device descriptor.
     * @return 0 on success, negative errno code on fail.
     */
    int (*sync)(const struct nvmDevice *dev);
};

struct nvmDevice {
    const void *priv;           ///< Device driver private data
    const struct nvmOps *ops;   ///< Device operations
    const struct nvmInfo *info; ///< Device info
};

/**
 * Data structure representing a partition of a nonvolatile memory. The offset
 * of the partition is referred to the beginning of the memory area.
 */
struct nvmPartition {
    size_t offset; ///< Offset from the beginning of the NVM area
    size_t size;   ///< Size in bytes
};

/**
 * Nonvolatile memory descriptor. This data structure contains all the data
 * relative to an area of nonvolatile memory with a fixed size, managed by a
 * given device and with zero or more partition.
 */
struct nvmDescriptor {
    const char *name;                      ///< Name
    const struct nvmDevice *dev;           ///< Associated device driver
    const size_t baseAddr;                 ///< Base address of the area
    const size_t size;                     ///< Area size, in bytes
    const size_t nbPart;                   ///< Number of partitions
    const struct nvmPartition *partitions; ///< Partition table
};

/**
 * Nonvolatile memory device table.
 * This data structure carries information about the nonvolatile memory areas
 * available on the device.
 */
struct nvmTable {
    const struct nvmDescriptor *areas; ///< List of available NVM areas
    const size_t nbAreas;              ///< Number of NVM areas
};

extern const struct nvmTable nvmTab;

/**
 * Initialise NVM driver.
 */
void nvm_init();

/**
 * Terminate NVM driver.
 */
void nvm_terminate();

/**
 * Load calibration data from nonvolatile memory.
 *
 * @param buf: destination buffer for calibration data.
 */
void nvm_readCalibData(void *buf);

/**
 * Load all or some hardware information parameters from nonvolatile memory.
 *
 * @param info: destination data structure for hardware information data.
 */
void nvm_readHwInfo(hwInfo_t *info);

/**
 * Read from storage the channel data corresponding to the VFO channel A.
 *
 * @param channel: pointer to the channel_t data structure to be populated.
 * @return 0 on success, -1 on failure
 */
int nvm_readVfoChannelData(channel_t *channel);

/**
 * Read OpenRTX settings from storage.
 *
 * @param settings: pointer to the settings_t data structure to be populated.
 * @return 0 on success, -1 on failure
 */
int nvm_readSettings(settings_t *settings);

/**
 * Write OpenRTX settings to storage.
 *
 * @param settings: pointer to the settings_t data structure to be written.
 * @return 0 on success, -1 on failure
 */
int nvm_writeSettings(const settings_t *settings);

/**
 * Write OpenRTX settings and VFO channel configuration to storage.
 *
 * @param settings: pointer to the settings_t data structure to be written.
 * @param vfo: pointer to the VFO data structure to be written.
 * @return 0 on success, -1 on failure
 */
int nvm_writeSettingsAndVfo(const settings_t *settings, const channel_t *vfo);

#ifdef CONFIG_DMR_TX
/**
 * Read the DMR transmission settings from storage.
 *
 * @param settings: pointer to the dmrSettings_t data structure to be
 * populated.
 * @return 0 on success, -1 on failure (none stored, or not valid).
 */
int nvm_readDmrSettings(dmrSettings_t *settings);

/**
 * Write the DMR transmission settings to storage, if they changed.
 *
 * @param settings: pointer to the dmrSettings_t data structure to be
 * written.
 * @return 0 on success, -1 on failure
 */
int nvm_writeDmrSettings(const dmrSettings_t *settings);
#endif

#ifdef CONFIG_TETRA_AFC
/**
 * Read the TETRA frequency correction learned, kept apart from the settings
 * so that their layout stays.
 *
 * @param hz: the correction, Hz.
 * @return 0 on success, -1 if none is stored.
 */
int nvm_readTetraAfc(int16_t *hz);

/**
 * Write the TETRA frequency correction learned, if it changed.
 *
 * @param hz: the correction, Hz.
 * @return 0 on success, -1 on failure.
 */
int nvm_writeTetraAfc(int16_t hz);
#endif

#ifdef CONFIG_BOOT_PIN
/**
 * Read the code asked at power on, kept apart from the settings so that
 * their layout stays.
 *
 * @param pin: the code, 0-9999, or BOOT_PIN_OFF.
 * @return 0 on success, -1 if none is stored.
 */
int nvm_readBootPin(uint16_t *pin);

/**
 * Write the code asked at power on, if it changed.
 *
 * @param pin: the code, 0-9999, or BOOT_PIN_OFF.
 * @return 0 on success, -1 on failure.
 */
int nvm_writeBootPin(uint16_t pin);

/**
 * Erase everything OpenRTX keeps: settings, codes and memories. Nothing
 * is written to the storage after it, so that a reset starts from the
 * defaults.
 *
 * @return 0 on success, -1 on failure.
 */
int nvm_eraseStorage(void);
#endif

#ifdef CONFIG_QTH_GRID
/**
 * Read the own Maidenhead locator, kept apart from the settings so that
 * their layout stays.
 *
 * @param grid: 8 characters: the locator, 4 or 6 of them, or "" for none.
 * @return 0 on success, -1 if none is stored.
 */
int nvm_readQthGrid(char *grid);

/**
 * Write the own Maidenhead locator, if it changed.
 *
 * @param grid: 8 characters: the locator, 4 or 6 of them, or "" for none.
 * @return 0 on success, -1 on failure.
 */
int nvm_writeQthGrid(const char *grid);
#endif

#ifdef CONFIG_DISPLAY_THEME
/**
 * Read the backlight level of the night screen theme, kept apart from the
 * settings so that their layout stays.
 *
 * @param level: the level, 5 to 100.
 * @return 0 on success, -1 if none is stored.
 */
int nvm_readNightBrightness(uint8_t *level);

/**
 * Write the backlight level of the night screen theme, if it changed.
 *
 * @param level: the level, 5 to 100.
 * @return 0 on success, -1 on failure.
 */
int nvm_writeNightBrightness(uint8_t level);
#endif

#ifdef CONFIG_TETRA
/**
 * Read the TETRA group filter and group priority
 * (tetraStatus_setGroupFilter(), tetraStatus_setGroupPriority()), kept
 * apart from the settings so that their layout stays.
 *
 * @param filter: 16 characters: the prefixes, "" for none.
 * @param prio: 16 characters: the prefixes, "" for none.
 * @return 0 on success, -1 if none is stored.
 */
int nvm_readTetraFilter(char *filter, char *prio);

/**
 * Write the TETRA group filter and group priority, if they changed.
 *
 * @param filter: 16 characters: the prefixes, "" for none.
 * @param prio: 16 characters: the prefixes, "" for none.
 * @return 0 on success, -1 on failure.
 */
int nvm_writeTetraFilter(const char *filter, const char *prio);
#endif

#ifdef __cplusplus
}
#endif

#endif /* NVMEM_H */
