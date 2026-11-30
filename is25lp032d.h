/**
  ******************************************************************************
  * @file    is25lp032d.h
  * @brief   This file contains all the description of the IS25LP032D XSPI
  *          memory.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef IS25LP032D_H
#define IS25LP032D_H

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* Includes ------------------------------------------------------------------*/
#include "stm32_hal.h"

#if defined (USE_HAL_XSPI_REGISTER_CALLBACKS) && (USE_HAL_XSPI_REGISTER_CALLBACKS == 1)
#if defined (USE_HAL_XSPI_USER_DATA) && (USE_HAL_XSPI_USER_DATA == 1)
#define IS25LP032D_CALLBACKS 1
#endif /* USE_HAL_XSPI_USER_DATA */
#endif /* USE_HAL_XSPI_REGISTER_CALLBACKS */

#if defined (__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
#define IS25LP032D_ALIGNMENT_SIZE __SCB_DCACHE_LINE_SIZE
#else
#define IS25LP032D_ALIGNMENT_SIZE 4U
#endif /* __DCACHE_PRESENT */

typedef enum
{
  IS25LP032D_OK = 0,
  IS25LP032D_ERROR,
  IS25LP032D_BUSY
} is25lp032d_status_t;

typedef enum
{
  IS25LP032D_INIT_NONE = 0,
  IS25LP032D_INIT_OK
} is25lp032d_init_state_t;

typedef struct
{
  uint32_t flash_size;          /*!< Size of the flash                             */
  uint32_t erase_block_size;    /*!< Size of blocks for the erase operation        */
  uint32_t erase_block_number;  /*!< Number of blocks for the erase operation      */
  uint32_t erase_sector_size;   /*!< Size of sectors for the erase operation      */
  uint32_t erase_sector_number; /*!< Number of sectors for the erase operation    */
  uint32_t prog_page_size;      /*!< Size of pages for the program operation      */
  uint32_t prog_pages_number;   /*!< Number of pages for the program operation    */
} is25lp032d_info_t;

typedef enum
{
  IS25LP032D_ACCESS_NONE = 0,
  IS25LP032D_ACCESS_INDIRECT,
  IS25LP032D_ACCESS_MMP,
  IS25LP032D_ACCESS_POWER_DOWN /*!< Deep power-down: only release/reset are accepted */
} is25lp032d_access_t;

typedef enum
{
  IS25LP032D_SPI_MODE = 0, /*!< Single-line SPI commands                    */
  IS25LP032D_QUAD_IO_MODE, /*!< SPI instruction, quad address/data          */
  IS25LP032D_QPI_MODE      /*!< Four-line instruction/address/data phases   */
} is25lp032d_interface_t;

typedef enum
{
  IS25LP032D_STR_TRANSFER = 0,
  IS25LP032D_DTR_TRANSFER
} is25lp032d_transfer_rate_t;

typedef enum
{
  IS25LP032D_QE_DISABLE = 0U,
  IS25LP032D_QE_ENABLE
} is25lp032d_qe_state_t;

typedef enum
{
  IS25LP032D_ERASE_SECTOR = 0, /*!< 4 KiB sector erase                           */
  IS25LP032D_ERASE_BLOCK_32K,  /*!< 32 KiB block erase                           */
  IS25LP032D_ERASE_BLOCK_64K   /*!< 64 KiB block erase                           */
} is25lp032d_erase_t;

typedef enum
{
  IS25LP032D_BP_NONE = 0x00U,
  IS25LP032D_BP_1_BLOCK = 0x04U,
  IS25LP032D_BP_2_BLOCKS = 0x08U,
  IS25LP032D_BP_4_BLOCKS = 0x0CU,
  IS25LP032D_BP_8_BLOCKS = 0x10U,
  IS25LP032D_BP_16_BLOCKS = 0x14U,
  IS25LP032D_BP_32_BLOCKS = 0x18U,
  IS25LP032D_BP_ALL_BLOCKS = 0x1CU,
  IS25LP032D_BP_32_BOTTOM = 0x24U,
  IS25LP032D_BP_16_BOTTOM = 0x28U,
  IS25LP032D_BP_8_BOTTOM = 0x2CU,
  IS25LP032D_BP_4_BOTTOM = 0x30U,
  IS25LP032D_BP_2_BOTTOM = 0x34U,
  IS25LP032D_BP_1_BOTTOM = 0x38U,
  IS25LP032D_BP_NONE_BOTTOM = 0x3CU
} is25lp032d_bp_cfg_t;

typedef struct
{
  uint32_t id;                  /*!< Instance ID                                   */
  hal_xspi_handle_t *phxspi;    /*!< Pointer to XSPI handle                        */
  uint32_t memory_base_address; /*!< XSPI base address in memory-mapped mode       */
} is25lp032d_io_t;

typedef struct
{
  is25lp032d_interface_t interface;
  is25lp032d_transfer_rate_t transfer_rate;
} is25lp032d_memcfg_t;

typedef struct is25lp032d_obj_s is25lp032d_obj_t;

#if defined (IS25LP032D_CALLBACKS) && (IS25LP032D_CALLBACKS == 1)
typedef void (*is25lp032d_callback_t)(is25lp032d_obj_t *pobj, void *arg);

/* Completion callback and its user argument */
typedef struct
{
  is25lp032d_callback_t callback; /*!< Callback function to register           */
  void *arg;                      /*!< Optional argument given to the callback */
} is25lp032d_callback_ctx_t;

typedef enum
{
  IS25LP032D_ASYNC_OPERATION_NONE = 0, /*!< No async operation ongoing */
  IS25LP032D_ASYNC_OPERATION_WRITE,    /*!< Async write ongoing        */
  IS25LP032D_ASYNC_OPERATION_READ      /*!< Async read ongoing         */
} is25lp032d_async_operation_t;

#if defined (USE_HAL_XSPI_DMA) && (USE_HAL_XSPI_DMA == 1)
typedef enum
{
  IS25LP032D_ASYNC_WRITE_IDLE = 0,    /*!< No ongoing write transfer                         */
  IS25LP032D_ASYNC_WRITE_CPY_PENDING, /*!< Copy user data to bounce buffer (thread mode)     */
  IS25LP032D_ASYNC_WRITE_WAIT_READY,  /*!< Wait for WIP to clear using status reads          */
  IS25LP032D_ASYNC_WRITE_ENABLE,      /*!< Write enable command is in progress                */
  IS25LP032D_ASYNC_WRITE_WAIT_WEL,    /*!< Wait for WEL to set using status reads             */
  IS25LP032D_ASYNC_WRITE_ONGOING,     /*!< Data transmission phase                            */
  IS25LP032D_ASYNC_WRITE_WAIT_PROGRAM /*!< Wait for page program WIP to clear                */
} is25lp032d_async_write_phase_t;

typedef enum
{
  IS25LP032D_ASYNC_READ_IDLE = 0,    /*!< No ongoing read transfer                           */
  IS25LP032D_ASYNC_READ_WAIT_READY,  /*!< Wait for WIP to clear using status reads           */
  IS25LP032D_ASYNC_READING,          /*!< Chunk reception running                            */
  IS25LP032D_ASYNC_READ_CPY_PENDING  /*!< Invalidate cache, copy bounce buffer (thread mode) */
} is25lp032d_async_read_phase_t;
#endif /* USE_HAL_XSPI_DMA */

typedef struct
{
  volatile is25lp032d_async_operation_t async_state;            /*!< Current asynchronous operation type    */
#if defined (USE_HAL_XSPI_DMA) && (USE_HAL_XSPI_DMA == 1)
  volatile is25lp032d_async_write_phase_t async_write_phase;    /*!< Async write state machine step         */
  volatile is25lp032d_async_read_phase_t  async_read_phase;     /*!< Async read state machine step          */
  is25lp032d_status_t                     status;               /*!< Result of the last async operation     */
  volatile uint32_t                       wait_start_tick;      /*!< Start tick of the current status wait  */
  uint32_t                                current_addr;         /*!< Current memory address in the transfer */
  uint32_t                                current_index;        /*!< Current index in the user buffer       */
  uint32_t                                total_size;           /*!< Total number of bytes to transfer      */
  uint32_t                                current_transfer_len; /*!< Size of the ongoing chunk              */
  uint8_t                                *transfer_buffer;      /*!< User data buffer (source/destination)  */
  uint8_t                                 is_direct;            /*!< Chunk uses the user buffer directly (aligned): no bounce buffer / no copy */
  uint8_t                                *dma_buffer;           /*!< Aligned bounce buffer                  */
  uint32_t                                dma_buffer_size;      /*!< Size of the bounce buffer (bytes)      */
#endif /* USE_HAL_XSPI_DMA */
} is25lp032d_async_transfer_context_t;
#endif /* IS25LP032D_CALLBACKS */

struct is25lp032d_obj_s
{
  is25lp032d_init_state_t is_initialized;
  is25lp032d_access_t access_mode;
  is25lp032d_io_t io;
  is25lp032d_interface_t interface;
  is25lp032d_transfer_rate_t transfer_rate;
#if defined (IS25LP032D_CALLBACKS) && (IS25LP032D_CALLBACKS == 1)
  is25lp032d_async_transfer_context_t async_context;   /*!< Async operation state                  */
#if defined (USE_HAL_XSPI_DMA) && (USE_HAL_XSPI_DMA == 1)
  is25lp032d_callback_ctx_t rd_cb_ctx;                 /*!< Read complete: callback data            */
  is25lp032d_callback_ctx_t wr_cb_ctx;                 /*!< Write complete: callback data           */
#endif /* USE_HAL_XSPI_DMA */
#endif /* IS25LP032D_CALLBACKS */
};

/* IS25LP032D geometry */
#define IS25LP032D_FLASH_SIZE (uint32_t)(4U * 1024U * 1024U)
#define IS25LP032D_BLOCK_64K (uint32_t)(64U * 1024U)
#define IS25LP032D_BLOCK_32K (uint32_t)(32U * 1024U)
#define IS25LP032D_SECTOR_4K (uint32_t)(4U * 1024U)
#define IS25LP032D_PAGE_SIZE (uint32_t)256U
#define IS25LP032D_ADDRESS_SIZE 3U
#define IS25LP032D_MANUFACTURER_ID 0x9DU
#define IS25LP032D_DEVICE_ID 0x15U
#define IS25LP032D_LP_MEMORY_TYPE 0x60U
#define IS25LP032D_JEDEC_CAPACITY 0x16U

#if !defined(IS25LP032D_CMD_TIMEOUT_VALUE)
#define IS25LP032D_CMD_TIMEOUT_VALUE 5000U
#endif /* !defined(IS25LP032D_CMD_TIMEOUT_VALUE) */
#define IS25LP032D_CHIP_ERASE_TIMEOUT 60000U   /* 24 s max */
#define IS25LP032D_SECTOR_ERASE_TIMEOUT 500U    /* 300 ms max */
#define IS25LP032D_BLOCK_ERASE_TIMEOUT 1500U   /* 1 s max (64 KB) */
#define IS25LP032D_WRITE_REG_TIMEOUT 40U
#define IS25LP032D_RESET_MAX_TIME 1U            /* ms, tSRST is 35 us */
#define IS25LP032D_AUTOPOLLING_INTERVAL_TIME 0x10U
#define IS25LP032D_SPI_READ_DUMMY_CYCLES 8U
#define IS25LP032D_SPI_READ_DTR_DUMMY_CYCLES 8U
#define IS25LP032D_QPI_READ_DUMMY_CYCLES 6U
/* Quad I/O reads: default 6 cycles include the mode byte (2 clocks STR, 1 clock DTR) */
#define IS25LP032D_QUAD_IO_STR_DUMMY_CYCLES 4U
#define IS25LP032D_QUAD_IO_DTR_DUMMY_CYCLES 5U
#define IS25LP032D_QUAD_IO_MODE_BYTE 0x00U /* Must not be 0xAx, which would enable AX read mode */

/* Commands */
#define IS25LP032D_READ_CMD 0x03U
#define IS25LP032D_FAST_READ_CMD 0x0BU
#define IS25LP032D_FAST_READ_DTR_CMD 0x0DU
#define IS25LP032D_FAST_READ_QUAD_IO_CMD 0xEBU
#define IS25LP032D_FAST_READ_QUAD_IO_DTR_CMD 0xEDU
#define IS25LP032D_PAGE_PROG_CMD 0x02U
#define IS25LP032D_QUAD_PAGE_PROG_CMD 0x32U
#define IS25LP032D_SECTOR_ERASE_CMD 0x20U
#define IS25LP032D_BLOCK_ERASE_32K_CMD 0x52U
#define IS25LP032D_BLOCK_ERASE_64K_CMD 0xD8U
#define IS25LP032D_BULK_ERASE_CMD 0xC7U
#define IS25LP032D_WRITE_ENABLE_CMD 0x06U
#define IS25LP032D_WRITE_DISABLE_CMD 0x04U
#define IS25LP032D_READ_STATUS_REG_CMD 0x05U
#define IS25LP032D_WRITE_STATUS_REG_CMD 0x01U
#define IS25LP032D_READ_ID_CMD 0x9FU
#define IS25LP032D_READ_EXT_READ_REG_CMD 0x81U
#define IS25LP032D_CLEAR_EXT_READ_REG_CMD 0x82U
#define IS25LP032D_ENTER_QPI_CMD 0x35U
#define IS25LP032D_EXIT_QPI_CMD 0xF5U
#define IS25LP032D_RESET_ENABLE_CMD 0x66U
#define IS25LP032D_RESET_MEMORY_CMD 0x99U
#define IS25LP032D_ENTER_POWER_DOWN_CMD 0xB9U
#define IS25LP032D_EXIT_POWER_DOWN_CMD 0xABU

/* Status register bits */
#define IS25LP032D_SR_WIP 0x01U
#define IS25LP032D_SR_WEL 0x02U
#define IS25LP032D_SR_BP 0x3CU
#define IS25LP032D_SR_QE 0x40U
#define IS25LP032D_SR_SRWD 0x80U

/* Extended read register error bits */
#define IS25LP032D_ERP_PROT_E 0x02U
#define IS25LP032D_ERP_P_ERR 0x04U
#define IS25LP032D_ERP_E_ERR 0x08U
#define IS25LP032D_ERP_ERRORS (IS25LP032D_ERP_PROT_E | IS25LP032D_ERP_P_ERR | IS25LP032D_ERP_E_ERR)

/* Bit mask values; check_error_code reports only one error, prioritizing protection, program, then erase. */
typedef enum
{
  IS25LP032D_ERROR_CODE_NONE = 0x00U,
  IS25LP032D_ERROR_CODE_PROTECTION = IS25LP032D_ERP_PROT_E, /*!< Access to a protected or locked area   */
  IS25LP032D_ERROR_CODE_PROGRAM = IS25LP032D_ERP_P_ERR,     /*!< Program or non-volatile register write failed */
  IS25LP032D_ERROR_CODE_ERASE = IS25LP032D_ERP_E_ERR       /*!< Erase failed                            */
} is25lp032d_error_code_t;

/* Memory initialization and configuration */
int32_t is25lp032d_io_init(is25lp032d_io_t *pio);
is25lp032d_status_t is25lp032d_init(is25lp032d_obj_t *pobj, uint32_t dev_id);
is25lp032d_status_t is25lp032d_deinit(is25lp032d_obj_t *pobj);
/* QE is enabled for QUAD_IO_MODE and disabled for SPI_MODE or QPI_MODE. */
is25lp032d_status_t is25lp032d_set_memconfig(is25lp032d_obj_t *pobj, is25lp032d_interface_t interface,
                                             is25lp032d_transfer_rate_t rate);
/* Set the non-volatile quad-enable bit independently of the interface mode. */
is25lp032d_status_t is25lp032d_configure_quad_enable(is25lp032d_obj_t *pobj, is25lp032d_qe_state_t enable);
is25lp032d_status_t is25lp032d_get_memconfig(is25lp032d_obj_t *pobj, is25lp032d_memcfg_t *p_memcfg);
is25lp032d_interface_t is25lp032d_get_interface_cfg(is25lp032d_obj_t *pobj);
is25lp032d_transfer_rate_t is25lp032d_get_transfer_rate_cfg(is25lp032d_obj_t *pobj);

/* Memory information and status */
void is25lp032d_get_info(is25lp032d_obj_t *pobj, is25lp032d_info_t *p_info);
is25lp032d_status_t is25lp032d_read_id(is25lp032d_obj_t *pobj, uint8_t *p_id);
is25lp032d_status_t is25lp032d_get_status(is25lp032d_obj_t *pobj, is25lp032d_status_t *p_status);
is25lp032d_status_t is25lp032d_read_status_register(is25lp032d_obj_t *pobj, uint8_t *p_value);
is25lp032d_status_t is25lp032d_check_error_code(is25lp032d_obj_t *pobj, is25lp032d_error_code_t *p_error_code);
is25lp032d_status_t is25lp032d_clear_error_code(is25lp032d_obj_t *pobj);
is25lp032d_status_t is25lp032d_set_block_protection_cfg(is25lp032d_obj_t *pobj, is25lp032d_bp_cfg_t bp_cfg);
is25lp032d_status_t is25lp032d_get_block_protection_cfg(is25lp032d_obj_t *pobj, is25lp032d_bp_cfg_t *p_bp_cfg);

/* Memory erase */
is25lp032d_status_t is25lp032d_erase(is25lp032d_obj_t *pobj, uint32_t addr, is25lp032d_erase_t size);
is25lp032d_status_t is25lp032d_sectors_erase(is25lp032d_obj_t *pobj, uint32_t erase_addr, uint32_t size_byte);
is25lp032d_status_t is25lp032d_mass_erase(is25lp032d_obj_t *pobj);

/* Read/write array commands use 24-bit addresses */
is25lp032d_status_t is25lp032d_read(is25lp032d_obj_t *pobj, uint32_t addr, uint8_t *p_data, uint32_t size_byte);
is25lp032d_status_t is25lp032d_write(is25lp032d_obj_t *pobj, uint32_t addr, uint8_t *p_data,
                                     uint32_t size_byte);

#if defined (IS25LP032D_CALLBACKS) && (IS25LP032D_CALLBACKS == 1)
#if defined (USE_HAL_XSPI_DMA) && (USE_HAL_XSPI_DMA == 1)
/* Asynchronous DMA transfers: call is25lp032d_exec_data_handler() periodically from thread mode */
is25lp032d_status_t is25lp032d_read_dma_async(is25lp032d_obj_t *pobj, uint32_t addr, uint8_t *p_data,
                                              uint32_t size_byte);
is25lp032d_status_t is25lp032d_write_dma_async(is25lp032d_obj_t *pobj, uint32_t addr, uint8_t *p_data,
                                               uint32_t size_byte);
is25lp032d_status_t is25lp032d_set_dma_buffer(is25lp032d_obj_t *pobj, uint8_t *buffer, uint32_t size);
is25lp032d_status_t is25lp032d_exec_data_handler(is25lp032d_obj_t *pobj);
is25lp032d_status_t is25lp032d_register_read_cplt_callback(is25lp032d_obj_t *pobj, is25lp032d_callback_t cb,
                                                           void *p_arg);
is25lp032d_status_t is25lp032d_register_write_cplt_callback(is25lp032d_obj_t *pobj, is25lp032d_callback_t cb,
                                                            void *p_arg);
is25lp032d_async_write_phase_t is25lp032d_get_async_write_phase(is25lp032d_obj_t *pobj);
is25lp032d_async_read_phase_t is25lp032d_get_async_read_phase(is25lp032d_obj_t *pobj);
#endif /* USE_HAL_XSPI_DMA */
#endif /* IS25LP032D_CALLBACKS */

/* Memory-mapped read control */
is25lp032d_status_t is25lp032d_enable_memory_mapped(is25lp032d_obj_t *pobj);
is25lp032d_status_t is25lp032d_disable_memory_mapped(is25lp032d_obj_t *pobj);
uint32_t is25lp032d_get_memory_mapped_base_address(is25lp032d_obj_t *pobj);

/* Memory reset and power-down control */
is25lp032d_status_t is25lp032d_reset(is25lp032d_obj_t *pobj);
is25lp032d_status_t is25lp032d_enter_power_down(is25lp032d_obj_t *pobj);
is25lp032d_status_t is25lp032d_exit_power_down(is25lp032d_obj_t *pobj);

#if defined (IS25LP032D_CALLBACKS) && (IS25LP032D_CALLBACKS == 1)
is25lp032d_async_operation_t is25lp032d_get_async_operation_type(is25lp032d_obj_t *pobj);
#endif /* IS25LP032D_CALLBACKS */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* IS25LP032D_H */
