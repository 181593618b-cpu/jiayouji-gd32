#include "bsp_spi_flash.h"
#include "gd32f30x_spi.h"

#define W25Q_CMD_WRITE_ENABLE       0x06U
#define W25Q_CMD_READ_STATUS1       0x05U
#define W25Q_CMD_PAGE_PROGRAM       0x02U
#define W25Q_CMD_READ_DATA          0x03U
#define W25Q_CMD_SECTOR_ERASE       0x20U
#define W25Q_CMD_BLOCK_ERASE        0xD8U
#define W25Q_CMD_JEDEC_ID           0x9FU
#define W25Q_DUMMY_BYTE             0xFFU

#define W25Q_STATUS_BUSY            0x01U
#define W25Q_STATUS_WEL             0x02U
#define SPI_FLASH_TIMEOUT           1000000U

static void SPIFlash_CS_Low(void);
static void SPIFlash_CS_High(void);
static uint8_t SPIFlash_TransferByte(uint8_t data);
static uint8_t SPIFlash_ReadStatus1(void);
static SPIFlashStatus_t SPIFlash_SendAddress(uint32_t addr);

SPIFlashStatus_t SPIFlash_Init(void)
{
    spi_parameter_struct spi_init_struct;
    uint32_t jedec_id;

    rcu_periph_clock_enable(SPI_FLASH_RCU_GPIO);
    rcu_periph_clock_enable(RCU_AF);
    rcu_periph_clock_enable(SPI_FLASH_RCU_SPI);

    gpio_init(SPI_FLASH_GPIO_PORT,
              GPIO_MODE_OUT_PP,
              GPIO_OSPEED_50MHZ,
              SPI_FLASH_CS_PIN);
    SPIFlash_CS_High();

    gpio_init(SPI_FLASH_GPIO_PORT,
              GPIO_MODE_AF_PP,
              GPIO_OSPEED_50MHZ,
              SPI_FLASH_SCK_PIN | SPI_FLASH_MOSI_PIN);
    gpio_init(SPI_FLASH_GPIO_PORT,
              GPIO_MODE_IN_FLOATING,
              GPIO_OSPEED_50MHZ,
              SPI_FLASH_MISO_PIN);

    spi_i2s_deinit(SPI_FLASH_SPI);
    spi_struct_para_init(&spi_init_struct);
    spi_init_struct.device_mode = SPI_MASTER;
    spi_init_struct.trans_mode = SPI_TRANSMODE_FULLDUPLEX;
    spi_init_struct.frame_size = SPI_FRAMESIZE_8BIT;
    spi_init_struct.nss = SPI_NSS_SOFT;
    spi_init_struct.endian = SPI_ENDIAN_MSB;
    spi_init_struct.clock_polarity_phase = SPI_CK_PL_LOW_PH_1EDGE;
    spi_init_struct.prescale = SPI_PSC_8;
    spi_init(SPI_FLASH_SPI, &spi_init_struct);
    spi_enable(SPI_FLASH_SPI);

    jedec_id = SPIFlash_ReadID();
    if (jedec_id == 0x000000U || jedec_id == 0xFFFFFFU) {
        return SPI_FLASH_ERROR_OFFLINE;
    }

    return SPI_FLASH_OK;
}

uint32_t SPIFlash_ReadID(void)
{
    uint32_t id = 0;

    SPIFlash_CS_Low();
    SPIFlash_TransferByte(W25Q_CMD_JEDEC_ID);
    id |= ((uint32_t)SPIFlash_TransferByte(W25Q_DUMMY_BYTE)) << 16;
    id |= ((uint32_t)SPIFlash_TransferByte(W25Q_DUMMY_BYTE)) << 8;
    id |= SPIFlash_TransferByte(W25Q_DUMMY_BYTE);
    SPIFlash_CS_High();

    return id;
}

SPIFlashStatus_t SPIFlash_Read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    uint32_t i;

    if (buf == 0 && len > 0U) {
        return SPI_FLASH_ERROR_PARAM;
    }

    if (len == 0U) {
        return SPI_FLASH_OK;
    }

    if (SPIFlash_WaitBusy() != SPI_FLASH_OK) {
        return SPI_FLASH_ERROR_TIMEOUT;
    }

    SPIFlash_CS_Low();
    SPIFlash_TransferByte(W25Q_CMD_READ_DATA);
    SPIFlash_SendAddress(addr);

    for (i = 0; i < len; i++) {
        buf[i] = SPIFlash_TransferByte(W25Q_DUMMY_BYTE);
    }

    SPIFlash_CS_High();
    return SPI_FLASH_OK;
}

SPIFlashStatus_t SPIFlash_Write(uint32_t addr, const uint8_t *buf, uint32_t len)
{
    uint32_t current_addr = addr;
    uint32_t bytes_left = len;
    uint32_t buf_offset = 0;

    if (buf == 0 && len > 0U) {
        return SPI_FLASH_ERROR_PARAM;
    }

    while (bytes_left > 0U) {
        uint32_t page_offset = current_addr % SPI_FLASH_PAGE_SIZE;
        uint32_t page_space = SPI_FLASH_PAGE_SIZE - page_offset;
        uint32_t write_len = (bytes_left < page_space) ? bytes_left : page_space;
        uint32_t i;

        if (SPIFlash_WriteEnable() != SPI_FLASH_OK) {
            return SPI_FLASH_ERROR_PROGRAM;
        }

        SPIFlash_CS_Low();
        SPIFlash_TransferByte(W25Q_CMD_PAGE_PROGRAM);
        SPIFlash_SendAddress(current_addr);

        for (i = 0; i < write_len; i++) {
            SPIFlash_TransferByte(buf[buf_offset + i]);
        }

        SPIFlash_CS_High();

        if (SPIFlash_WaitBusy() != SPI_FLASH_OK) {
            return SPI_FLASH_ERROR_TIMEOUT;
        }

        current_addr += write_len;
        buf_offset += write_len;
        bytes_left -= write_len;
    }

    return SPI_FLASH_OK;
}

SPIFlashStatus_t SPIFlash_EraseSector(uint32_t addr)
{
    if (SPIFlash_WriteEnable() != SPI_FLASH_OK) {
        return SPI_FLASH_ERROR_ERASE;
    }

    SPIFlash_CS_Low();
    SPIFlash_TransferByte(W25Q_CMD_SECTOR_ERASE);
    SPIFlash_SendAddress(addr);
    SPIFlash_CS_High();

    return SPIFlash_WaitBusy();
}

SPIFlashStatus_t SPIFlash_EraseBlock(uint32_t addr)
{
    if (SPIFlash_WriteEnable() != SPI_FLASH_OK) {
        return SPI_FLASH_ERROR_ERASE;
    }

    SPIFlash_CS_Low();
    SPIFlash_TransferByte(W25Q_CMD_BLOCK_ERASE);
    SPIFlash_SendAddress(addr);
    SPIFlash_CS_High();

    return SPIFlash_WaitBusy();
}

SPIFlashStatus_t SPIFlash_WaitBusy(void)
{
    uint32_t timeout = SPI_FLASH_TIMEOUT;

    while ((SPIFlash_ReadStatus1() & W25Q_STATUS_BUSY) != 0U) {
        if (timeout-- == 0U) {
            return SPI_FLASH_ERROR_TIMEOUT;
        }
    }

    return SPI_FLASH_OK;
}

SPIFlashStatus_t SPIFlash_WriteEnable(void)
{
    uint32_t timeout = SPI_FLASH_TIMEOUT;

    SPIFlash_CS_Low();
    SPIFlash_TransferByte(W25Q_CMD_WRITE_ENABLE);
    SPIFlash_CS_High();

    while ((SPIFlash_ReadStatus1() & W25Q_STATUS_WEL) == 0U) {
        if (timeout-- == 0U) {
            return SPI_FLASH_ERROR_TIMEOUT;
        }
    }

    return SPI_FLASH_OK;
}

static void SPIFlash_CS_Low(void)
{
    gpio_bit_reset(SPI_FLASH_GPIO_PORT, SPI_FLASH_CS_PIN);
}

static void SPIFlash_CS_High(void)
{
    gpio_bit_set(SPI_FLASH_GPIO_PORT, SPI_FLASH_CS_PIN);
}

static uint8_t SPIFlash_TransferByte(uint8_t data)
{
    uint32_t timeout = SPI_FLASH_TIMEOUT;

    while (RESET == spi_i2s_flag_get(SPI_FLASH_SPI, SPI_FLAG_TBE)) {
        if (timeout-- == 0U) {
            return 0xFFU;
        }
    }

    spi_i2s_data_transmit(SPI_FLASH_SPI, data);

    timeout = SPI_FLASH_TIMEOUT;
    while (RESET == spi_i2s_flag_get(SPI_FLASH_SPI, SPI_FLAG_RBNE)) {
        if (timeout-- == 0U) {
            return 0xFFU;
        }
    }

    return (uint8_t)spi_i2s_data_receive(SPI_FLASH_SPI);
}

static uint8_t SPIFlash_ReadStatus1(void)
{
    uint8_t status;

    SPIFlash_CS_Low();
    SPIFlash_TransferByte(W25Q_CMD_READ_STATUS1);
    status = SPIFlash_TransferByte(W25Q_DUMMY_BYTE);
    SPIFlash_CS_High();

    return status;
}

static SPIFlashStatus_t SPIFlash_SendAddress(uint32_t addr)
{
    SPIFlash_TransferByte((uint8_t)((addr >> 16) & 0xFFU));
    SPIFlash_TransferByte((uint8_t)((addr >> 8) & 0xFFU));
    SPIFlash_TransferByte((uint8_t)(addr & 0xFFU));
    return SPI_FLASH_OK;
}
