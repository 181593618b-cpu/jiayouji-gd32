#include "ext_flash_store.h"
#include "bsp_spi_flash.h"
#include "FreeRTOS.h"
#include "semphr.h"
#include <stddef.h>
#include <string.h>

#define EXT_FLASH_HISTORY_SECTOR_COUNT       4U
#define EXT_FLASH_HISTORY_AREA_SIZE          (EXT_FLASH_HISTORY_SECTOR_COUNT * SPI_FLASH_SECTOR_SIZE)

#define EXT_FLASH_RECORD_MAGIC               0x48535452U
#define EXT_FLASH_SLOT_STATUS_EMPTY          0xFFFFU
#define EXT_FLASH_SLOT_STATUS_WRITING        0xFFFEU
#define EXT_FLASH_SLOT_STATUS_VALID          0xFFFCU
#define EXT_FLASH_CRC32_INIT                 0xFFFFFFFFU
#define EXT_FLASH_CRC32_XOROUT               0xFFFFFFFFU
#define EXT_FLASH_CRC32_POLY                 0xEDB88320U

typedef struct {
    uint32_t magic;
    uint16_t length;
    uint16_t write_status;
    uint32_t record_id;
    uint32_t crc32;
    ExtFlashHistoryRecord_t record;
} ExtFlashRecordSlot_t;

static SemaphoreHandle_t s_store_mutex = NULL;
static uint8_t s_initialized = 0;
static uint32_t s_record_count = 0;
static uint32_t s_next_record_id = 0;
static uint32_t s_write_sector = 0;
static uint32_t s_write_slot = 0;
static uint32_t s_record_addr[EXT_FLASH_HISTORY_MAX_RECORDS];
static uint32_t s_record_id[EXT_FLASH_HISTORY_MAX_RECORDS];
static ExtFlashStoreStatus_t s_last_status = EXT_FLASH_STORE_OK;

static ExtFlashStoreStatus_t ExtFlashStore_Lock(void);
static void ExtFlashStore_Unlock(void);
static ExtFlashStoreStatus_t ExtFlashStore_EnsureInitUnlocked(void);
static ExtFlashStoreStatus_t ExtFlashStore_ScanUnlocked(void);
static ExtFlashStoreStatus_t ExtFlashStore_ReadSlot(uint32_t addr,
                                                    ExtFlashRecordSlot_t *slot);
static ExtFlashStoreStatus_t ExtFlashStore_ReadRecordUnlocked(uint32_t index,
                                                              ExtFlashHistoryRecord_t *record);
static ExtFlashStoreStatus_t ExtFlashStore_PrepareWriteSectorUnlocked(void);
static void ExtFlashStore_InsertCache(uint32_t record_id, uint32_t addr);
static void ExtFlashStore_RemoveSectorFromCache(uint32_t sector);
static uint8_t ExtFlashStore_SlotIsEmpty(const ExtFlashRecordSlot_t *slot);
static uint8_t ExtFlashStore_SlotIsValid(const ExtFlashRecordSlot_t *slot);
static uint32_t ExtFlashStore_SectorAddress(uint32_t sector);
static uint32_t ExtFlashStore_SlotAddress(uint32_t sector, uint32_t slot);
static uint32_t ExtFlashStore_RecordsPerSector(void);
static uint32_t ExtFlashStore_SectorFromAddress(uint32_t addr);
static uint32_t ExtFlashStore_CalcCRC32(const uint8_t *data, uint32_t len);
static void ExtFlashStore_SetLastStatus(ExtFlashStoreStatus_t status);

ExtFlashStoreStatus_t ExtFlashStore_Init(void)
{
    ExtFlashStoreStatus_t status;

    status = ExtFlashStore_Lock();
    if (status != EXT_FLASH_STORE_OK) {
        ExtFlashStore_SetLastStatus(status);
        return status;
    }

    status = ExtFlashStore_EnsureInitUnlocked();

    ExtFlashStore_Unlock();
    ExtFlashStore_SetLastStatus(status);
    return status;
}

ExtFlashStoreStatus_t ExtFlashStore_SaveRecord(const ExtFlashHistoryRecord_t *record)
{
    ExtFlashRecordSlot_t slot_to_write;
    ExtFlashStoreStatus_t status;
    uint32_t addr;
    uint16_t valid_status = EXT_FLASH_SLOT_STATUS_VALID;

    if (record == NULL) {
        ExtFlashStore_SetLastStatus(EXT_FLASH_STORE_ERROR_PARAM);
        return EXT_FLASH_STORE_ERROR_PARAM;
    }

    status = ExtFlashStore_Lock();
    if (status != EXT_FLASH_STORE_OK) {
        ExtFlashStore_SetLastStatus(status);
        return status;
    }

    status = ExtFlashStore_EnsureInitUnlocked();
    if (status == EXT_FLASH_STORE_OK) {
        status = ExtFlashStore_PrepareWriteSectorUnlocked();
    }

    if (status == EXT_FLASH_STORE_OK) {
        addr = ExtFlashStore_SlotAddress(s_write_sector, s_write_slot);

        memset(&slot_to_write, 0xFF, sizeof(slot_to_write));
        slot_to_write.magic = EXT_FLASH_RECORD_MAGIC;
        slot_to_write.length = (uint16_t)sizeof(ExtFlashHistoryRecord_t);
        slot_to_write.write_status = EXT_FLASH_SLOT_STATUS_WRITING;
        slot_to_write.record_id = s_next_record_id;
        slot_to_write.record = *record;
        slot_to_write.record.record_id = s_next_record_id;
        slot_to_write.crc32 = ExtFlashStore_CalcCRC32((const uint8_t *)&slot_to_write.record,
                                                      sizeof(slot_to_write.record));

        if (SPIFlash_Write(addr,
                           (const uint8_t *)&slot_to_write,
                           sizeof(slot_to_write)) != SPI_FLASH_OK) {
            status = EXT_FLASH_STORE_ERROR_FLASH;
        } else if (SPIFlash_Write(addr + offsetof(ExtFlashRecordSlot_t, write_status),
                                  (const uint8_t *)&valid_status,
                                  sizeof(valid_status)) != SPI_FLASH_OK) {
            status = EXT_FLASH_STORE_ERROR_FLASH;
        } else {
            ExtFlashStore_InsertCache(s_next_record_id, addr);
            s_next_record_id++;
            s_write_slot++;
            status = EXT_FLASH_STORE_OK;
        }
    }

    ExtFlashStore_Unlock();
    ExtFlashStore_SetLastStatus(status);
    return status;
}

ExtFlashStoreStatus_t ExtFlashStore_ReadRecord(uint32_t index,
                                               ExtFlashHistoryRecord_t *record)
{
    ExtFlashStoreStatus_t status;

    if (record == NULL) {
        ExtFlashStore_SetLastStatus(EXT_FLASH_STORE_ERROR_PARAM);
        return EXT_FLASH_STORE_ERROR_PARAM;
    }

    status = ExtFlashStore_Lock();
    if (status != EXT_FLASH_STORE_OK) {
        ExtFlashStore_SetLastStatus(status);
        return status;
    }

    status = ExtFlashStore_EnsureInitUnlocked();
    if (status == EXT_FLASH_STORE_OK) {
        status = ExtFlashStore_ReadRecordUnlocked(index, record);
    }

    ExtFlashStore_Unlock();
    ExtFlashStore_SetLastStatus(status);
    return status;
}

ExtFlashStoreStatus_t ExtFlashStore_ReadRecordAtAddress(uint32_t addr,
                                                        ExtFlashHistoryRecord_t *record)
{
    ExtFlashRecordSlot_t slot;
    ExtFlashStoreStatus_t status;

    if (record == NULL) {
        ExtFlashStore_SetLastStatus(EXT_FLASH_STORE_ERROR_PARAM);
        return EXT_FLASH_STORE_ERROR_PARAM;
    }

    status = ExtFlashStore_Lock();
    if (status != EXT_FLASH_STORE_OK) {
        ExtFlashStore_SetLastStatus(status);
        return status;
    }

    status = ExtFlashStore_EnsureInitUnlocked();
    if (status == EXT_FLASH_STORE_OK) {
        if (addr + sizeof(ExtFlashRecordSlot_t) >
            EXT_FLASH_HISTORY_BASE_ADDR + EXT_FLASH_HISTORY_AREA_SIZE) {
            status = EXT_FLASH_STORE_ERROR_PARAM;
        } else {
            status = ExtFlashStore_ReadSlot(addr, &slot);
            if (status == EXT_FLASH_STORE_OK) {
                *record = slot.record;
            }
        }
    }

    ExtFlashStore_Unlock();
    ExtFlashStore_SetLastStatus(status);
    return status;
}

ExtFlashStoreStatus_t ExtFlashStore_FindLatestRecord(ExtFlashHistoryRecord_t *record)
{
    ExtFlashStoreStatus_t status;

    if (record == NULL) {
        ExtFlashStore_SetLastStatus(EXT_FLASH_STORE_ERROR_PARAM);
        return EXT_FLASH_STORE_ERROR_PARAM;
    }

    status = ExtFlashStore_Lock();
    if (status != EXT_FLASH_STORE_OK) {
        ExtFlashStore_SetLastStatus(status);
        return status;
    }

    status = ExtFlashStore_EnsureInitUnlocked();
    if (status == EXT_FLASH_STORE_OK) {
        if (s_record_count == 0U) {
            status = EXT_FLASH_STORE_ERROR_EMPTY;
        } else {
            status = ExtFlashStore_ReadRecordUnlocked(s_record_count - 1U, record);
        }
    }

    ExtFlashStore_Unlock();
    ExtFlashStore_SetLastStatus(status);
    return status;
}

ExtFlashStoreStatus_t ExtFlashStore_EraseHistory(void)
{
    ExtFlashStoreStatus_t status;
    uint32_t sector;

    status = ExtFlashStore_Lock();
    if (status != EXT_FLASH_STORE_OK) {
        ExtFlashStore_SetLastStatus(status);
        return status;
    }

    status = ExtFlashStore_EnsureInitUnlocked();
    if (status == EXT_FLASH_STORE_OK) {
        for (sector = 0; sector < EXT_FLASH_HISTORY_SECTOR_COUNT; sector++) {
            if (SPIFlash_EraseSector(ExtFlashStore_SectorAddress(sector)) != SPI_FLASH_OK) {
                status = EXT_FLASH_STORE_ERROR_FLASH;
                break;
            }
        }

        if (status == EXT_FLASH_STORE_OK) {
            s_record_count = 0U;
            s_next_record_id = 0U;
            s_write_sector = 0U;
            s_write_slot = 0U;
            memset(s_record_addr, 0, sizeof(s_record_addr));
            memset(s_record_id, 0, sizeof(s_record_id));
        }
    }

    ExtFlashStore_Unlock();
    ExtFlashStore_SetLastStatus(status);
    return status;
}

ExtFlashStoreStatus_t ExtFlashStore_GetLastStatus(void)
{
    return s_last_status;
}

uint32_t ExtFlashStore_GetRecordCount(void)
{
    return s_record_count;
}

uint8_t ExtFlashStore_IsFull(void)
{
    ExtFlashStoreStatus_t status;

    status = ExtFlashStore_Lock();
    if (status != EXT_FLASH_STORE_OK) {
        ExtFlashStore_SetLastStatus(status);
        return 0U;
    }

    status = ExtFlashStore_EnsureInitUnlocked();

    ExtFlashStore_Unlock();
    ExtFlashStore_SetLastStatus(status);
    return 0U;
}

static ExtFlashStoreStatus_t ExtFlashStore_Lock(void)
{
    if (s_store_mutex == NULL) {
        s_store_mutex = xSemaphoreCreateMutex();
        if (s_store_mutex == NULL) {
            return EXT_FLASH_STORE_ERROR_MUTEX;
        }
    }

    if (xSemaphoreTake(s_store_mutex, portMAX_DELAY) != pdTRUE) {
        return EXT_FLASH_STORE_ERROR_MUTEX;
    }

    return EXT_FLASH_STORE_OK;
}

static void ExtFlashStore_Unlock(void)
{
    if (s_store_mutex != NULL) {
        xSemaphoreGive(s_store_mutex);
    }
}

static ExtFlashStoreStatus_t ExtFlashStore_EnsureInitUnlocked(void)
{
    SPIFlashStatus_t flash_status;

    if (s_initialized != 0U) {
        return EXT_FLASH_STORE_OK;
    }

    if (sizeof(ExtFlashRecordSlot_t) > SPI_FLASH_SECTOR_SIZE ||
        ExtFlashStore_RecordsPerSector() == 0U) {
        return EXT_FLASH_STORE_ERROR_PARAM;
    }

    flash_status = SPIFlash_Init();
    if (flash_status != SPI_FLASH_OK) {
        return EXT_FLASH_STORE_ERROR_INIT;
    }

    s_initialized = 1U;
    return ExtFlashStore_ScanUnlocked();
}

static ExtFlashStoreStatus_t ExtFlashStore_ScanUnlocked(void)
{
    uint32_t sector;
    uint32_t slot;
    uint32_t max_record_id = 0U;
    uint32_t max_record_addr = EXT_FLASH_HISTORY_BASE_ADDR;
    uint8_t found_record = 0U;
    uint32_t records_per_sector = ExtFlashStore_RecordsPerSector();

    s_record_count = 0U;
    s_next_record_id = 0U;
    s_write_sector = 0U;
    s_write_slot = 0U;
    memset(s_record_addr, 0, sizeof(s_record_addr));
    memset(s_record_id, 0, sizeof(s_record_id));

    for (sector = 0; sector < EXT_FLASH_HISTORY_SECTOR_COUNT; sector++) {
        for (slot = 0; slot < records_per_sector; slot++) {
            ExtFlashRecordSlot_t record_slot;
            uint32_t addr = ExtFlashStore_SlotAddress(sector, slot);

            if (SPIFlash_Read(addr,
                              (uint8_t *)&record_slot,
                              sizeof(record_slot)) != SPI_FLASH_OK) {
                return EXT_FLASH_STORE_ERROR_FLASH;
            }

            if (ExtFlashStore_SlotIsEmpty(&record_slot) != 0U) {
                break;
            }

            if (ExtFlashStore_SlotIsValid(&record_slot) != 0U) {
                ExtFlashStore_InsertCache(record_slot.record_id, addr);

                if (found_record == 0U || record_slot.record_id > max_record_id) {
                    max_record_id = record_slot.record_id;
                    max_record_addr = addr;
                    found_record = 1U;
                }
            }
        }
    }

    if (found_record != 0U) {
        uint32_t latest_offset = max_record_addr - EXT_FLASH_HISTORY_BASE_ADDR;
        s_next_record_id = max_record_id + 1U;
        s_write_sector = latest_offset / SPI_FLASH_SECTOR_SIZE;
        s_write_slot = (latest_offset % SPI_FLASH_SECTOR_SIZE) / sizeof(ExtFlashRecordSlot_t);
        s_write_slot++;
        if (s_write_slot >= records_per_sector) {
            s_write_sector = (s_write_sector + 1U) % EXT_FLASH_HISTORY_SECTOR_COUNT;
            s_write_slot = 0U;
        }
    }

    return EXT_FLASH_STORE_OK;
}

static ExtFlashStoreStatus_t ExtFlashStore_ReadSlot(uint32_t addr,
                                                    ExtFlashRecordSlot_t *slot)
{
    if (SPIFlash_Read(addr, (uint8_t *)slot, sizeof(*slot)) != SPI_FLASH_OK) {
        return EXT_FLASH_STORE_ERROR_FLASH;
    }

    if (ExtFlashStore_SlotIsEmpty(slot) != 0U) {
        return EXT_FLASH_STORE_ERROR_EMPTY;
    }

    if (ExtFlashStore_SlotIsValid(slot) == 0U) {
        return EXT_FLASH_STORE_ERROR_FLASH;
    }

    return EXT_FLASH_STORE_OK;
}

static ExtFlashStoreStatus_t ExtFlashStore_ReadRecordUnlocked(uint32_t index,
                                                              ExtFlashHistoryRecord_t *record)
{
    ExtFlashRecordSlot_t slot;

    if (index >= s_record_count || index >= EXT_FLASH_HISTORY_MAX_RECORDS) {
        return EXT_FLASH_STORE_ERROR_EMPTY;
    }

    if (ExtFlashStore_ReadSlot(s_record_addr[index], &slot) != EXT_FLASH_STORE_OK) {
        return EXT_FLASH_STORE_ERROR_FLASH;
    }

    *record = slot.record;
    return EXT_FLASH_STORE_OK;
}

static ExtFlashStoreStatus_t ExtFlashStore_PrepareWriteSectorUnlocked(void)
{
    ExtFlashRecordSlot_t slot;

    if (s_write_slot >= ExtFlashStore_RecordsPerSector()) {
        s_write_sector = (s_write_sector + 1U) % EXT_FLASH_HISTORY_SECTOR_COUNT;
        s_write_slot = 0U;
    }

    if (SPIFlash_Read(ExtFlashStore_SlotAddress(s_write_sector, s_write_slot),
                      (uint8_t *)&slot,
                      sizeof(slot)) != SPI_FLASH_OK) {
        return EXT_FLASH_STORE_ERROR_FLASH;
    }

    if (ExtFlashStore_SlotIsEmpty(&slot) == 0U) {
        if (SPIFlash_EraseSector(ExtFlashStore_SectorAddress(s_write_sector)) != SPI_FLASH_OK) {
            return EXT_FLASH_STORE_ERROR_FLASH;
        }
        ExtFlashStore_RemoveSectorFromCache(s_write_sector);
    }

    return EXT_FLASH_STORE_OK;
}

static void ExtFlashStore_InsertCache(uint32_t record_id, uint32_t addr)
{
    uint32_t pos = 0U;
    uint32_t count;

    if (s_record_count >= EXT_FLASH_HISTORY_MAX_RECORDS &&
        record_id <= s_record_id[0]) {
        return;
    }

    if (s_record_count >= EXT_FLASH_HISTORY_MAX_RECORDS) {
        for (count = 1U; count < s_record_count; count++) {
            s_record_id[count - 1U] = s_record_id[count];
            s_record_addr[count - 1U] = s_record_addr[count];
        }
        s_record_count--;
    }

    while (pos < s_record_count && s_record_id[pos] < record_id) {
        pos++;
    }

    for (count = s_record_count; count > pos; count--) {
        s_record_id[count] = s_record_id[count - 1U];
        s_record_addr[count] = s_record_addr[count - 1U];
    }

    s_record_id[pos] = record_id;
    s_record_addr[pos] = addr;
    s_record_count++;
}

static void ExtFlashStore_RemoveSectorFromCache(uint32_t sector)
{
    uint32_t i = 0U;

    while (i < s_record_count) {
        if (ExtFlashStore_SectorFromAddress(s_record_addr[i]) == sector) {
            uint32_t j;
            for (j = i + 1U; j < s_record_count; j++) {
                s_record_id[j - 1U] = s_record_id[j];
                s_record_addr[j - 1U] = s_record_addr[j];
            }
            s_record_count--;
        } else {
            i++;
        }
    }
}

static uint8_t ExtFlashStore_SlotIsEmpty(const ExtFlashRecordSlot_t *slot)
{
    return (slot->magic == 0xFFFFFFFFU) ? 1U : 0U;
}

static uint8_t ExtFlashStore_SlotIsValid(const ExtFlashRecordSlot_t *slot)
{
    uint32_t crc;

    if (slot->magic != EXT_FLASH_RECORD_MAGIC) {
        return 0U;
    }

    if (slot->write_status != EXT_FLASH_SLOT_STATUS_VALID) {
        return 0U;
    }

    if (slot->length != sizeof(ExtFlashHistoryRecord_t)) {
        return 0U;
    }

    if (slot->record_id != slot->record.record_id) {
        return 0U;
    }

    crc = ExtFlashStore_CalcCRC32((const uint8_t *)&slot->record,
                                  sizeof(slot->record));
    return (crc == slot->crc32) ? 1U : 0U;
}

static uint32_t ExtFlashStore_SectorAddress(uint32_t sector)
{
    return EXT_FLASH_HISTORY_BASE_ADDR + sector * SPI_FLASH_SECTOR_SIZE;
}

static uint32_t ExtFlashStore_SlotAddress(uint32_t sector, uint32_t slot)
{
    return ExtFlashStore_SectorAddress(sector) + slot * sizeof(ExtFlashRecordSlot_t);
}

static uint32_t ExtFlashStore_RecordsPerSector(void)
{
    return SPI_FLASH_SECTOR_SIZE / sizeof(ExtFlashRecordSlot_t);
}

static uint32_t ExtFlashStore_SectorFromAddress(uint32_t addr)
{
    return (addr - EXT_FLASH_HISTORY_BASE_ADDR) / SPI_FLASH_SECTOR_SIZE;
}

static uint32_t ExtFlashStore_CalcCRC32(const uint8_t *data, uint32_t len)
{
    uint32_t crc = EXT_FLASH_CRC32_INIT;
    uint32_t i;

    while (len-- > 0U) {
        crc ^= *data++;
        for (i = 0U; i < 8U; i++) {
            if ((crc & 1U) != 0U) {
                crc = (crc >> 1) ^ EXT_FLASH_CRC32_POLY;
            } else {
                crc >>= 1;
            }
        }
    }

    return crc ^ EXT_FLASH_CRC32_XOROUT;
}

static void ExtFlashStore_SetLastStatus(ExtFlashStoreStatus_t status)
{
    s_last_status = status;
}
