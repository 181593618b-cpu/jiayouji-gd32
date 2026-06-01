#ifndef __BSP_SPI_FLASH_H__
#define __BSP_SPI_FLASH_H__

#include <stdint.h>
#include "gd32f30x.h"

#define SPI_FLASH_SPI              SPI1
#define SPI_FLASH_RCU_SPI          RCU_SPI1
#define SPI_FLASH_RCU_GPIO         RCU_GPIOB
#define SPI_FLASH_GPIO_PORT        GPIOB

#define SPI_FLASH_CS_PIN           GPIO_PIN_12
#define SPI_FLASH_SCK_PIN          GPIO_PIN_13
#define SPI_FLASH_MISO_PIN         GPIO_PIN_14
#define SPI_FLASH_MOSI_PIN         GPIO_PIN_15

#define SPI_FLASH_PAGE_SIZE        256U
#define SPI_FLASH_SECTOR_SIZE      4096U
#define SPI_FLASH_BLOCK_SIZE       65536U

typedef enum {
    SPI_FLASH_OK = 0,
    SPI_FLASH_ERROR_PARAM,
    SPI_FLASH_ERROR_TIMEOUT,
    SPI_FLASH_ERROR_OFFLINE,
    SPI_FLASH_ERROR_PROGRAM,
    SPI_FLASH_ERROR_ERASE
} SPIFlashStatus_t;

SPIFlashStatus_t SPIFlash_Init(void);
uint32_t SPIFlash_ReadID(void);
SPIFlashStatus_t SPIFlash_Read(uint32_t addr, uint8_t *buf, uint32_t len);
SPIFlashStatus_t SPIFlash_Write(uint32_t addr, const uint8_t *buf, uint32_t len);
SPIFlashStatus_t SPIFlash_EraseSector(uint32_t addr);
SPIFlashStatus_t SPIFlash_EraseBlock(uint32_t addr);
SPIFlashStatus_t SPIFlash_WaitBusy(void);
SPIFlashStatus_t SPIFlash_WriteEnable(void);

#endif
