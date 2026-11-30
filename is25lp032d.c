/**
  ******************************************************************************
  * @file    is25lp032d.c
  * @brief   This file provides the IS25LP032D XSPI driver.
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

#include "is25lp032d.h"

#if defined (IS25LP032D_CALLBACKS) && (IS25LP032D_CALLBACKS == 1)
#if defined (USE_HAL_XSPI_DMA) && (USE_HAL_XSPI_DMA == 1)
/* Cache-aligned bounce buffer for asynchronous DMA transfers. */
static __ALIGNED(IS25LP032D_ALIGNMENT_SIZE) uint8_t is25lp032d_async_page_buffer[IS25LP032D_PAGE_SIZE];
#endif /* USE_HAL_XSPI_DMA */
#endif /* IS25LP032D_CALLBACKS */

static is25lp032d_status_t is25lp032d_send_command(is25lp032d_obj_t *pobj, uint32_t opcode,
                                                   hal_xspi_addr_mode_t addr_mode,
                                                   hal_xspi_regular_data_mode_t data_mode, uint32_t addr,
                                                   uint32_t dummy_cycles, uint32_t size_byte);
static is25lp032d_status_t is25lp032d_send_read_command(is25lp032d_obj_t *pobj, uint32_t addr, uint32_t size_byte);
static is25lp032d_status_t is25lp032d_write_enable(is25lp032d_obj_t *pobj);
static is25lp032d_status_t is25lp032d_wip_autopolling(is25lp032d_obj_t *pobj, uint32_t timeout);
static is25lp032d_status_t is25lp032d_wel_autopolling(is25lp032d_obj_t *pobj);
static is25lp032d_status_t is25lp032d_write_status_register(is25lp032d_obj_t *pobj, uint8_t value);
static is25lp032d_status_t is25lp032d_write_page(is25lp032d_obj_t *pobj, uint32_t addr, uint8_t *p_data,
                                                 uint32_t size_byte);
static is25lp032d_status_t is25lp032d_release_power_down(is25lp032d_obj_t *pobj);

/**
  * @brief  Initialize the hardware interface used by the driver.
  * @param  pio : Pointer to the I/O configuration.
  * @retval 0 on success, non-zero otherwise.
  */
__WEAK int32_t is25lp032d_io_init(is25lp032d_io_t *pio)
{
  (void)pio;
  return 1;
}

/**
  * @brief  Initialize the IS25LP032D driver instance.
  * @param  pobj   : Part object pointer.
  * @param  dev_id : Device identifier used by the I/O layer.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_init(is25lp032d_obj_t *pobj, uint32_t dev_id)
{
  if (pobj == NULL)
  {
    return IS25LP032D_ERROR;
  }

  if (pobj->is_initialized == IS25LP032D_INIT_OK)
  {
    /* Leave modes that block indirect commands before restoring SPI/STR. */
    if (pobj->access_mode == IS25LP032D_ACCESS_MMP)
    {
      if (is25lp032d_disable_memory_mapped(pobj) != IS25LP032D_OK)
      {
        return IS25LP032D_ERROR;
      }
    }
    else if (pobj->access_mode == IS25LP032D_ACCESS_POWER_DOWN)
    {
      if (is25lp032d_exit_power_down(pobj) != IS25LP032D_OK)
      {
        return IS25LP032D_ERROR;
      }
    }
    else if (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT)
    {
      return IS25LP032D_ERROR;
    }
    else
    {
      /* Indirect mode needs no transition. */
    }

    /* Reinitialize an active instance in the default SPI/STR configuration. */
    return is25lp032d_set_memconfig(pobj, IS25LP032D_SPI_MODE, IS25LP032D_STR_TRANSFER);
  }

  if (pobj->is_initialized != IS25LP032D_INIT_NONE)
  {
    return IS25LP032D_ERROR;
  }

  /* Start from the flash's default protocol for the initialization commands. */
  pobj->io.id = dev_id;
  /* Update the pobj values. */
  pobj->access_mode = IS25LP032D_ACCESS_INDIRECT;
  pobj->interface = IS25LP032D_SPI_MODE;
  pobj->transfer_rate = IS25LP032D_STR_TRANSFER;
#if defined (IS25LP032D_CALLBACKS) && (IS25LP032D_CALLBACKS == 1)
  pobj->async_context.async_state = IS25LP032D_ASYNC_OPERATION_NONE;
#endif /* IS25LP032D_CALLBACKS */
#if defined (IS25LP032D_CALLBACKS) && (IS25LP032D_CALLBACKS == 1)
#if defined (USE_HAL_XSPI_DMA) && (USE_HAL_XSPI_DMA == 1)
  pobj->async_context.async_write_phase = IS25LP032D_ASYNC_WRITE_IDLE;
  pobj->async_context.async_read_phase = IS25LP032D_ASYNC_READ_IDLE;
  pobj->async_context.status = IS25LP032D_OK;
  pobj->async_context.dma_buffer = is25lp032d_async_page_buffer;
  pobj->async_context.dma_buffer_size = IS25LP032D_PAGE_SIZE;
#endif /* USE_HAL_XSPI_DMA */
#endif /* IS25LP032D_CALLBACKS */

  if (is25lp032d_io_init(&pobj->io) != 0)
  {
    return IS25LP032D_ERROR;
  }

  if (pobj->io.phxspi == NULL)
  {
    return IS25LP032D_ERROR;
  }

  pobj->is_initialized = IS25LP032D_INIT_OK;
  /* Keep the initial SPI configuration consistent with the QE bit. */
  if (is25lp032d_configure_quad_enable(pobj, IS25LP032D_QE_DISABLE) != IS25LP032D_OK)
  {
    pobj->is_initialized = IS25LP032D_INIT_NONE;
    /* Update the pobj values. */
    pobj->access_mode = IS25LP032D_ACCESS_NONE;
    pobj->interface = IS25LP032D_SPI_MODE;
    pobj->transfer_rate = IS25LP032D_STR_TRANSFER;
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Deinitialize the IS25LP032D driver instance.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_deinit(is25lp032d_obj_t *pobj)
{
  if ((pobj == NULL) || (pobj->is_initialized != IS25LP032D_INIT_OK))
  {
    return IS25LP032D_ERROR;
  }

#if defined (IS25LP032D_CALLBACKS) && (IS25LP032D_CALLBACKS == 1)
  /* The XSPI is still used by the ongoing transfer */
  if (pobj->async_context.async_state != IS25LP032D_ASYNC_OPERATION_NONE)
  {
    return IS25LP032D_ERROR;
  }
#endif /* IS25LP032D_CALLBACKS */

  if (pobj->access_mode == IS25LP032D_ACCESS_MMP)
  {
    if (is25lp032d_disable_memory_mapped(pobj) != IS25LP032D_OK)
    {
      return IS25LP032D_ERROR;
    }
  }
  else if (pobj->access_mode == IS25LP032D_ACCESS_POWER_DOWN)
  {
    if (is25lp032d_exit_power_down(pobj) != IS25LP032D_OK)
    {
      return IS25LP032D_ERROR;
    }
  }
  else
  {
    /* Nothing to do. */
  }

  /* A reset during program/erase can corrupt data, so let the device finish first. */
  if (is25lp032d_wip_autopolling(pobj, IS25LP032D_CMD_TIMEOUT_VALUE) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  if (is25lp032d_reset(pobj) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  pobj->is_initialized = IS25LP032D_INIT_NONE;
  /* Update the pobj values. */
  pobj->access_mode = IS25LP032D_ACCESS_NONE;
  pobj->interface = IS25LP032D_SPI_MODE;
  pobj->transfer_rate = IS25LP032D_STR_TRANSFER;
  return IS25LP032D_OK;
}

/**
  * @brief  Configure the flash interface, transfer rate, and QE state.
  * @param  pobj      : Part object pointer.
  * @param  interface : Interface mode to configure; QE is enabled only for Quad I/O.
  * @param  rate      : Transfer rate to configure.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_set_memconfig(is25lp032d_obj_t *pobj, is25lp032d_interface_t interface,
                                             is25lp032d_transfer_rate_t rate)
{
  if ((pobj == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT))
  {
    return IS25LP032D_ERROR;
  }

  if (pobj->interface != interface)
  {
    /* Wait for the current operation before changing the interface. */
    if (is25lp032d_wip_autopolling(pobj, IS25LP032D_CMD_TIMEOUT_VALUE) != IS25LP032D_OK)
    {
      return IS25LP032D_ERROR;
    }
  }

  if ((pobj->interface == IS25LP032D_QPI_MODE) && (interface != IS25LP032D_QPI_MODE))
  {
    /* Software reset returns the flash from QPI to SPI. */
    if (is25lp032d_reset(pobj) != IS25LP032D_OK)
    {
      return IS25LP032D_ERROR;
    }
  }

  if (is25lp032d_configure_quad_enable(pobj, (interface == IS25LP032D_QUAD_IO_MODE)
                                       ? IS25LP032D_QE_ENABLE
                                       : IS25LP032D_QE_DISABLE) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  if ((interface == IS25LP032D_QPI_MODE) && (pobj->interface != IS25LP032D_QPI_MODE))
  {
    /* Enter QPI before sending subsequent commands on four lines. */
    if (is25lp032d_send_command(pobj, IS25LP032D_ENTER_QPI_CMD, HAL_XSPI_ADDR_NONE, HAL_XSPI_REGULAR_DATA_NONE, 0U, 0U,
                                1U) != IS25LP032D_OK)
    {
      return IS25LP032D_ERROR;
    }
  }

  /* Update the pobj values. */
  pobj->interface = interface;
  pobj->transfer_rate = rate;
  return IS25LP032D_OK;
}

/**
  * @brief  Set the non-volatile quad-enable bit.
  * @param  pobj   : Part object pointer.
  * @param  enable : Whether to enable or disable quad operation.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_configure_quad_enable(is25lp032d_obj_t *pobj, is25lp032d_qe_state_t enable)
{
  uint8_t status_register;
  uint8_t current_status_register;

  if (is25lp032d_read_status_register(pobj, &status_register) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Keep the original value to detect whether a write is needed. */
  current_status_register = status_register;
  /* Update only the QE bit for a supported request. */
  switch (enable)
  {
    case IS25LP032D_QE_ENABLE:
      status_register |= IS25LP032D_SR_QE;
      break;
    case IS25LP032D_QE_DISABLE:
      status_register &= (uint8_t)~IS25LP032D_SR_QE;
      break;
    default:
      return IS25LP032D_ERROR;
      break;
  }

  /* Avoid a status-register write when QE already has the requested state. */
  if (status_register == current_status_register)
  {
    return IS25LP032D_OK;
  }

  return is25lp032d_write_status_register(pobj, status_register);
}

/**
  * @brief  Get the current flash interface and transfer rate.
  * @param  pobj     : Part object pointer.
  * @param  p_memcfg : Pointer to the memory configuration output.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_get_memconfig(is25lp032d_obj_t *pobj, is25lp032d_memcfg_t *p_memcfg)
{
  if ((pobj == NULL) || (p_memcfg == NULL) || (pobj->is_initialized != IS25LP032D_INIT_OK))
  {
    return IS25LP032D_ERROR;
  }

  /* Copy the active interface configuration to the caller. */
  p_memcfg->interface = pobj->interface;
  p_memcfg->transfer_rate = pobj->transfer_rate;
  return IS25LP032D_OK;
}

/**
  * @brief  Get the configured flash interface mode.
  * @param  pobj : Part object pointer.
  * @retval Current interface mode.
  */
is25lp032d_interface_t is25lp032d_get_interface_cfg(is25lp032d_obj_t *pobj)
{
  /* Return the interface currently used by the flash. */
  return pobj->interface;
}

/**
  * @brief  Get the configured flash transfer rate.
  * @param  pobj : Part object pointer.
  * @retval Current transfer rate.
  */
is25lp032d_transfer_rate_t is25lp032d_get_transfer_rate_cfg(is25lp032d_obj_t *pobj)
{
  /* Return the transfer rate currently used by the flash. */
  return pobj->transfer_rate;
}

/**
  * @brief  Get the flash geometry information.
  * @param  pobj    : Part object pointer.
  * @param  p_info  : Pointer to the flash information output.
  * @retval None.
  */
void is25lp032d_get_info(is25lp032d_obj_t *pobj, is25lp032d_info_t *p_info)
{
  if ((pobj != NULL) && (p_info != NULL))
  {
    /* Report the fixed geometry of this flash. */
    p_info->flash_size = IS25LP032D_FLASH_SIZE;
    p_info->erase_block_size = IS25LP032D_BLOCK_64K;
    p_info->erase_block_number = IS25LP032D_FLASH_SIZE / IS25LP032D_BLOCK_64K;
    p_info->erase_sector_size = IS25LP032D_SECTOR_4K;
    p_info->erase_sector_number = IS25LP032D_FLASH_SIZE / IS25LP032D_SECTOR_4K;
    p_info->prog_page_size = IS25LP032D_PAGE_SIZE;
    p_info->prog_pages_number = IS25LP032D_FLASH_SIZE / IS25LP032D_PAGE_SIZE;
  }
}

/**
  * @brief  Read the flash identification bytes.
  * @param  pobj : Part object pointer.
  * @param  p_id : Pointer to the three-byte identification output.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_read_id(is25lp032d_obj_t *pobj, uint8_t *p_id)
{
  hal_xspi_regular_data_mode_t data_mode;

  if ((pobj == NULL)
      || (p_id == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT))
  {
    return IS25LP032D_ERROR;
  }

  /* The ID data phase uses four lines only in QPI mode. */
  if (pobj->interface == IS25LP032D_QPI_MODE)
  {
    data_mode = HAL_XSPI_REGULAR_DATA_4LINES;
  }
  else
  {
    data_mode = HAL_XSPI_REGULAR_DATA_1LINE;
  }

  /* Request the three JEDEC identification bytes in the selected data-line mode. */
  if (is25lp032d_send_command(pobj, IS25LP032D_READ_ID_CMD, HAL_XSPI_ADDR_NONE, data_mode, 0U, 0U, 3U) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Store the identification bytes returned by the flash. */
  if (HAL_XSPI_Receive(pobj->io.phxspi, p_id, IS25LP032D_CMD_TIMEOUT_VALUE) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Read the flash status register.
  * @param  pobj    : Part object pointer.
  * @param  p_value : Pointer to the status register output.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_read_status_register(is25lp032d_obj_t *pobj, uint8_t *p_value)
{
  hal_xspi_regular_data_mode_t data_mode;

  /* Read the register only for an initialized device in indirect mode. */
  if ((pobj == NULL)
      || (p_value == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT))
  {
    return IS25LP032D_ERROR;
  }

  /* Match the data width to the active interface. */
  if (pobj->interface == IS25LP032D_QPI_MODE)
  {
    data_mode = HAL_XSPI_REGULAR_DATA_4LINES;
  }
  else
  {
    data_mode = HAL_XSPI_REGULAR_DATA_1LINE;
  }

  /* Send the read command and receive the status byte. */
  if (is25lp032d_send_command(pobj, IS25LP032D_READ_STATUS_REG_CMD, HAL_XSPI_ADDR_NONE, data_mode, 0U, 0U, 1U) !=
      IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  if (HAL_XSPI_Receive(pobj->io.phxspi, p_value, IS25LP032D_CMD_TIMEOUT_VALUE) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Read the error bits left by the last program, erase or register write.
  * @param  pobj         : Part object pointer.
  * @param  p_error_code : Pointer to the first reported error code, prioritizing protection, program, then erase.
  * @note   Call it after a write or erase returned an error, or after a batch of operations. Clear
  *         the error bits explicitly with is25lp032d_clear_error_code().
  * @retval IS25LP032D_OK if the register was read, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_check_error_code(is25lp032d_obj_t *pobj, is25lp032d_error_code_t *p_error_code)
{
  hal_xspi_regular_data_mode_t data_mode;
  uint8_t ext_read_register;

  /* Require indirect access to read the extended error register. */
  if ((pobj == NULL)
      || (p_error_code == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT))
  {
    return IS25LP032D_ERROR;
  }

  /* Match the data width to the active interface. */
  if (pobj->interface == IS25LP032D_QPI_MODE)
  {
    data_mode = HAL_XSPI_REGULAR_DATA_4LINES;
  }
  else
  {
    data_mode = HAL_XSPI_REGULAR_DATA_1LINE;
  }

  /* Read the extended register before interpreting its error bits. */
  if (is25lp032d_send_command(pobj, IS25LP032D_READ_EXT_READ_REG_CMD, HAL_XSPI_ADDR_NONE, data_mode, 0U, 0U, 1U) !=
      IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  if (HAL_XSPI_Receive(pobj->io.phxspi, &ext_read_register, IS25LP032D_CMD_TIMEOUT_VALUE) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Report one error, prioritizing protection, program, then erase. */
  if ((ext_read_register & IS25LP032D_ERP_PROT_E) != 0U)
  {
    *p_error_code = IS25LP032D_ERROR_CODE_PROTECTION;
  }
  else if ((ext_read_register & IS25LP032D_ERP_P_ERR) != 0U)
  {
    *p_error_code = IS25LP032D_ERROR_CODE_PROGRAM;
  }
  else if ((ext_read_register & IS25LP032D_ERP_E_ERR) != 0U)
  {
    *p_error_code = IS25LP032D_ERROR_CODE_ERASE;
  }
  else
  {
    *p_error_code = IS25LP032D_ERROR_CODE_NONE;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Clear the extended read register error bits.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK if the register was cleared, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_clear_error_code(is25lp032d_obj_t *pobj)
{
  /* Clear error bits only while the initialized device accepts indirect commands. */
  if ((pobj == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT))
  {
    return IS25LP032D_ERROR;
  }

  /* Issue the command that clears the extended-register error bits. */
  if (is25lp032d_send_command(pobj, IS25LP032D_CLEAR_EXT_READ_REG_CMD, HAL_XSPI_ADDR_NONE, HAL_XSPI_REGULAR_DATA_NONE,
                              0U, 0U, 1U) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Get the flash busy status.
  * @param  pobj     : Part object pointer.
  * @param  p_status : Pointer to the flash status output.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_get_status(is25lp032d_obj_t *pobj, is25lp032d_status_t *p_status)
{
  uint8_t status_register;

  if (p_status == NULL)
  {
    return IS25LP032D_ERROR;
  }
  if (is25lp032d_read_status_register(pobj, &status_register) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* The WIP bit indicates whether the flash is still processing an operation. */
  *p_status = ((status_register & IS25LP032D_SR_WIP) != 0U) ? IS25LP032D_BUSY : IS25LP032D_OK;

  return IS25LP032D_OK;
}

/**
  * @brief  Configure the flash block protection bits.
  * @param  pobj   : Part object pointer.
  * @param  bp_cfg : Block protection configuration.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_set_block_protection_cfg(is25lp032d_obj_t *pobj, is25lp032d_bp_cfg_t bp_cfg)
{
  uint8_t status_register;
  uint8_t protection = (uint8_t)((uint8_t)bp_cfg & (uint8_t)IS25LP032D_SR_BP);

  if (pobj == NULL)
  {
    return IS25LP032D_ERROR;
  }

  if (is25lp032d_read_status_register(pobj, &status_register) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Preserve unrelated status bits; only the BP bits come from this enum. */
  status_register = (uint8_t)((status_register & (uint8_t)~IS25LP032D_SR_BP) | protection);
  if (is25lp032d_write_status_register(pobj, status_register) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Get the flash block protection configuration.
  * @param  pobj     : Part object pointer.
  * @param  p_bp_cfg : Pointer to the block protection output.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_get_block_protection_cfg(is25lp032d_obj_t *pobj, is25lp032d_bp_cfg_t *p_bp_cfg)
{
  uint8_t status_register;

  if (p_bp_cfg == NULL)
  {
    return IS25LP032D_ERROR;
  }

  if (is25lp032d_read_status_register(pobj, &status_register) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Extract only the BP fields; the remaining status bits are unrelated. */
  switch (status_register & IS25LP032D_SR_BP)
  {
    case IS25LP032D_BP_NONE:
      *p_bp_cfg = IS25LP032D_BP_NONE;
      break;
    case IS25LP032D_BP_1_BLOCK:
      *p_bp_cfg = IS25LP032D_BP_1_BLOCK;
      break;
    case IS25LP032D_BP_2_BLOCKS:
      *p_bp_cfg = IS25LP032D_BP_2_BLOCKS;
      break;
    case IS25LP032D_BP_4_BLOCKS:
      *p_bp_cfg = IS25LP032D_BP_4_BLOCKS;
      break;
    case IS25LP032D_BP_8_BLOCKS:
      *p_bp_cfg = IS25LP032D_BP_8_BLOCKS;
      break;
    case IS25LP032D_BP_16_BLOCKS:
      *p_bp_cfg = IS25LP032D_BP_16_BLOCKS;
      break;
    case IS25LP032D_BP_32_BLOCKS:
      *p_bp_cfg = IS25LP032D_BP_32_BLOCKS;
      break;
    case IS25LP032D_BP_ALL_BLOCKS:
      *p_bp_cfg = IS25LP032D_BP_ALL_BLOCKS;
      break;
    case IS25LP032D_BP_32_BOTTOM:
      *p_bp_cfg = IS25LP032D_BP_32_BOTTOM;
      break;
    case IS25LP032D_BP_16_BOTTOM:
      *p_bp_cfg = IS25LP032D_BP_16_BOTTOM;
      break;
    case IS25LP032D_BP_8_BOTTOM:
      *p_bp_cfg = IS25LP032D_BP_8_BOTTOM;
      break;
    case IS25LP032D_BP_4_BOTTOM:
      *p_bp_cfg = IS25LP032D_BP_4_BOTTOM;
      break;
    case IS25LP032D_BP_2_BOTTOM:
      *p_bp_cfg = IS25LP032D_BP_2_BOTTOM;
      break;
    case IS25LP032D_BP_1_BOTTOM:
      *p_bp_cfg = IS25LP032D_BP_1_BOTTOM;
      break;
    case IS25LP032D_BP_NONE_BOTTOM:
      *p_bp_cfg = IS25LP032D_BP_NONE_BOTTOM;
      break;
    default:
      return IS25LP032D_ERROR;
      break;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Erase a sector or block of the flash.
  * @param  pobj : Part object pointer.
  * @param  addr : Address within the erase unit.
  * @param  size : Erase unit type.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_erase(is25lp032d_obj_t *pobj, uint32_t addr, is25lp032d_erase_t size)
{
  uint32_t opcode = IS25LP032D_SECTOR_ERASE_CMD;
  uint32_t timeout = IS25LP032D_SECTOR_ERASE_TIMEOUT;
  hal_xspi_addr_mode_t addr_mode;

  if ((pobj == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT))
  {
    return IS25LP032D_ERROR;
  }

  /* The erase address must point to a byte inside the flash. */
  if ((addr > IS25LP032D_FLASH_SIZE) || (1U > (IS25LP032D_FLASH_SIZE - addr)))
  {
    return IS25LP032D_ERROR;
  }

  /* QPI commands use four address lines; other interfaces use one. */
  if (pobj->interface == IS25LP032D_QPI_MODE)
  {
    addr_mode = HAL_XSPI_ADDR_4LINES;
  }
  else
  {
    addr_mode = HAL_XSPI_ADDR_1LINE;
  }

  /* Pair each erase unit with its command and completion timeout. */
  switch (size)
  {
    case IS25LP032D_ERASE_SECTOR:
      opcode = IS25LP032D_SECTOR_ERASE_CMD;
      timeout = IS25LP032D_SECTOR_ERASE_TIMEOUT;
      break;
    case IS25LP032D_ERASE_BLOCK_32K:
      opcode = IS25LP032D_BLOCK_ERASE_32K_CMD;
      timeout = IS25LP032D_BLOCK_ERASE_TIMEOUT;
      break;
    case IS25LP032D_ERASE_BLOCK_64K:
      opcode = IS25LP032D_BLOCK_ERASE_64K_CMD;
      timeout = IS25LP032D_BLOCK_ERASE_TIMEOUT;
      break;
    default:
      return IS25LP032D_ERROR;
      break;
  }

  /* Check Flash busy state. */
  if (is25lp032d_wip_autopolling(pobj, IS25LP032D_CMD_TIMEOUT_VALUE) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Enable write operations. */
  if (is25lp032d_write_enable(pobj) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Send the sector or block erase command. */
  if (is25lp032d_send_command(pobj, opcode, addr_mode, HAL_XSPI_REGULAR_DATA_NONE, addr, 0U, 1U) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Wait for the erase operation to complete. */
  if (is25lp032d_wip_autopolling(pobj, timeout) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Erase all sectors intersecting the specified address range.
  * @param  pobj       : Part object pointer.
  * @param  erase_addr : Start address of the range to erase.
  * @param  size_byte  : Number of bytes in the range to erase.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_sectors_erase(is25lp032d_obj_t *pobj, uint32_t erase_addr, uint32_t size_byte)
{
  uint32_t addr;
  uint32_t end;

  if ((pobj == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT)
      || (size_byte == 0U))
  {
    return IS25LP032D_ERROR;
  }

  /* Reject ranges that extend beyond the flash capacity. */
  if ((erase_addr > IS25LP032D_FLASH_SIZE) || (size_byte > (IS25LP032D_FLASH_SIZE - erase_addr)))
  {
    return IS25LP032D_ERROR;
  }

  /* Include every sector touched by the request; end is exclusive. */
  addr = (erase_addr / IS25LP032D_SECTOR_4K) * IS25LP032D_SECTOR_4K;
  end = (((erase_addr + size_byte - 1U) / IS25LP032D_SECTOR_4K) + 1U) * IS25LP032D_SECTOR_4K;
  /* Prefer the largest erase unit aligned at the current address. */
  while (addr < end)
  {
    uint32_t remaining = end - addr;
    uint32_t step;
    is25lp032d_erase_t unit;

    if (((addr % IS25LP032D_BLOCK_64K) == 0U) && (remaining >= IS25LP032D_BLOCK_64K))
    {
      unit = IS25LP032D_ERASE_BLOCK_64K;
      step = IS25LP032D_BLOCK_64K;
    }
    else if (((addr % IS25LP032D_BLOCK_32K) == 0U) && (remaining >= IS25LP032D_BLOCK_32K))
    {
      unit = IS25LP032D_ERASE_BLOCK_32K;
      step = IS25LP032D_BLOCK_32K;
    }
    else
    {
      unit = IS25LP032D_ERASE_SECTOR;
      step = IS25LP032D_SECTOR_4K;
    }

    if (is25lp032d_erase(pobj, addr, unit) != IS25LP032D_OK)
    {
      return IS25LP032D_ERROR;
    }

    /* Continue after the erased unit. */
    addr += step;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Erase the entire flash memory.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_mass_erase(is25lp032d_obj_t *pobj)
{
  uint8_t status_register;

  if ((pobj == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT))
  {
    return IS25LP032D_ERROR;
  }

  /* Check Flash busy state. */
  if (is25lp032d_wip_autopolling(pobj, IS25LP032D_CMD_TIMEOUT_VALUE) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Bulk erase is not allowed while any block protection bit is set. */
  if (is25lp032d_read_status_register(pobj, &status_register) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  if ((status_register & IS25LP032D_SR_BP) != 0U)
  {
    /* Block protection bits are set, bulk erase is not allowed. */
    return IS25LP032D_ERROR;
  }

  /* Enable write operations. */
  if (is25lp032d_write_enable(pobj) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Send the bulk erase command. */
  if (is25lp032d_send_command(pobj, IS25LP032D_BULK_ERASE_CMD, HAL_XSPI_ADDR_NONE, HAL_XSPI_REGULAR_DATA_NONE, 0U, 0U,
                              1U) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Wait for the chip erase operation to complete. */
  if (is25lp032d_wip_autopolling(pobj, IS25LP032D_CHIP_ERASE_TIMEOUT) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

#if defined (IS25LP032D_CALLBACKS) && (IS25LP032D_CALLBACKS == 1)
/**
  * @brief  Get the current asynchronous operation type.
  * @param  pobj : Part object pointer.
  * @retval Asynchronous operation type.
  */
is25lp032d_async_operation_t is25lp032d_get_async_operation_type(is25lp032d_obj_t *pobj)
{
  return pobj->async_context.async_state;
}

#endif /* IS25LP032D_CALLBACKS */

/**
  * @brief  Read data from the flash.
  * @param  pobj      : Part object pointer.
  * @param  addr      : Start address to read from.
  * @param  p_data    : Pointer to the read data buffer.
  * @param  size_byte : Number of bytes to read.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_read(is25lp032d_obj_t *pobj, uint32_t addr, uint8_t *p_data, uint32_t size_byte)
{
  if ((pobj == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT)
      || (p_data == NULL)
      || (size_byte == 0U))
  {
    return IS25LP032D_ERROR;
  }

  /* Ensure the complete read range fits in the flash. */
  if ((addr > IS25LP032D_FLASH_SIZE) || (size_byte > (IS25LP032D_FLASH_SIZE - addr)))
  {
    return IS25LP032D_ERROR;
  }

  if (is25lp032d_send_read_command(pobj, addr, size_byte) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  if (HAL_XSPI_Receive(pobj->io.phxspi, p_data, IS25LP032D_CMD_TIMEOUT_VALUE) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Write data to the flash, splitting transfers at page boundaries.
  * @param  pobj      : Part object pointer.
  * @param  addr      : Start address to write to.
  * @param  p_data    : Pointer to the data buffer to write.
  * @param  size_byte : Number of bytes to write.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_write(is25lp032d_obj_t *pobj, uint32_t addr, uint8_t *p_data,
                                     uint32_t size_byte)
{
  uint32_t write_addr = addr;
  uint32_t write_index = 0U;

  if ((pobj == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT)
      || ((size_byte != 0U) && (p_data == NULL)))
  {
    return IS25LP032D_ERROR;
  }

  if ((addr > IS25LP032D_FLASH_SIZE) || (size_byte > (IS25LP032D_FLASH_SIZE - addr)))
  {
    return IS25LP032D_ERROR;
  }

  /* Split writes so each page-program command stays within one page. */
  while (write_index < size_byte)
  {
    /* Limit this chunk to the space remaining in the current page. */
    uint32_t page_bytes = IS25LP032D_PAGE_SIZE - (write_addr % IS25LP032D_PAGE_SIZE);
    uint32_t remaining = size_byte - write_index;
    if (page_bytes > remaining)
    {
      page_bytes = remaining;
    }

    if (is25lp032d_write_page(pobj, write_addr, &p_data[write_index], page_bytes) != IS25LP032D_OK)
    {
      return IS25LP032D_ERROR;
    }

    /* Advance both cursors to the next unprogrammed byte. */
    write_addr += page_bytes;
    write_index += page_bytes;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Enable memory-mapped access to the flash.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_enable_memory_mapped(is25lp032d_obj_t *pobj)
{
  hal_xspi_memory_mapped_config_t mapped_config;

  if ((pobj == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT))
  {
    return IS25LP032D_ERROR;
  }

  /* Wait until the flash is ready to accept the memory-mapped read command. */
  if (is25lp032d_wip_autopolling(pobj, IS25LP032D_CMD_TIMEOUT_VALUE) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Configure the read command used for memory-mapped accesses. */
  if (is25lp032d_send_read_command(pobj, 0U, 1U) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  mapped_config.timeout_activation = HAL_XSPI_TIMEOUT_DISABLE;
  mapped_config.timeout_period_cycle = 0x20U;
  if (HAL_XSPI_StartMemoryMappedMode(pobj->io.phxspi, &mapped_config) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Update the pobj values. */
  pobj->access_mode = IS25LP032D_ACCESS_MMP;

  return IS25LP032D_OK;
}

/**
  * @brief  Disable memory-mapped access to the flash.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_disable_memory_mapped(is25lp032d_obj_t *pobj)
{
  if ((pobj == NULL) || (pobj->access_mode != IS25LP032D_ACCESS_MMP))
  {
    return IS25LP032D_ERROR;
  }

  /* Complete outstanding accesses before stopping memory-mapped mode. */
  __DMB();
  if (HAL_XSPI_StopMemoryMappedMode(pobj->io.phxspi) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Update the pobj values. */
  pobj->access_mode = IS25LP032D_ACCESS_INDIRECT;

  return IS25LP032D_OK;
}

/**
  * @brief  Get the flash memory-mapped base address.
  * @param  pobj : Part object pointer.
  * @retval Memory-mapped base address.
  */
uint32_t is25lp032d_get_memory_mapped_base_address(is25lp032d_obj_t *pobj)
{
  return pobj->io.memory_base_address;
}

/**
  * @brief  Reset the flash and restore the default interface configuration.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_reset(is25lp032d_obj_t *pobj)
{
  if ((pobj == NULL) || (pobj->io.phxspi == NULL))
  {
    return IS25LP032D_ERROR;
  }

  if (pobj->access_mode == IS25LP032D_ACCESS_MMP)
  {
    /* Stop memory-mapped mode before issuing reset commands. */
    if (is25lp032d_disable_memory_mapped(pobj) != IS25LP032D_OK)
    {
      return IS25LP032D_ERROR;
    }
  }
  else if (pobj->access_mode == IS25LP032D_ACCESS_POWER_DOWN)
  {
    /* A powered-down device only accepts the release command. */
    if (is25lp032d_release_power_down(pobj) != IS25LP032D_OK)
    {
      return IS25LP032D_ERROR;
    }
  }
  else
  {
    /* Nothing to do. */
  }

  /* Arm the software reset sequence. */
  if (is25lp032d_send_command(pobj, IS25LP032D_RESET_ENABLE_CMD, HAL_XSPI_ADDR_NONE, HAL_XSPI_REGULAR_DATA_NONE, 0U,
                              0U, 1U) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Reset the flash and return its protocol to SPI. */
  if (is25lp032d_send_command(pobj, IS25LP032D_RESET_MEMORY_CMD, HAL_XSPI_ADDR_NONE, HAL_XSPI_REGULAR_DATA_NONE, 0U,
                              0U, 1U) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Update the pobj values. */
  pobj->interface = IS25LP032D_SPI_MODE;
  pobj->transfer_rate = IS25LP032D_STR_TRANSFER;
  pobj->access_mode = IS25LP032D_ACCESS_INDIRECT;
  /* Allow the flash to complete its reset recovery time. */
  HAL_Delay(IS25LP032D_RESET_MAX_TIME);

  return IS25LP032D_OK;
}

/**
  * @brief  Put the flash into power-down mode.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_enter_power_down(is25lp032d_obj_t *pobj)
{
  if ((pobj == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT))
  {
    return IS25LP032D_ERROR;
  }

  /* Finish any active operation before entering power-down. */
  if (is25lp032d_wip_autopolling(pobj, IS25LP032D_CMD_TIMEOUT_VALUE) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  if (is25lp032d_send_command(pobj, IS25LP032D_ENTER_POWER_DOWN_CMD, HAL_XSPI_ADDR_NONE, HAL_XSPI_REGULAR_DATA_NONE,
                              0U, 0U, 1U) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Wait for tDP before the device stops accepting commands. */
  HAL_Delay(1U);

  /* Update the pobj values. */
  pobj->access_mode = IS25LP032D_ACCESS_POWER_DOWN;

  return IS25LP032D_OK;
}

/**
  * @brief  Exit flash power-down mode.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_exit_power_down(is25lp032d_obj_t *pobj)
{
  if ((pobj == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_POWER_DOWN))
  {
    return IS25LP032D_ERROR;
  }

  if (is25lp032d_release_power_down(pobj) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Update the pobj values. */
  pobj->access_mode = IS25LP032D_ACCESS_INDIRECT;

  return IS25LP032D_OK;
}

/**
  * @brief  Send a regular command to the flash.
  * @param  pobj         : Part object pointer.
  * @param  opcode       : Command opcode.
  * @param  addr_mode    : Address phase line mode.
  * @param  data_mode    : Data phase line mode.
  * @param  addr         : Address to send with the command.
  * @param  dummy_cycles : Number of dummy cycles.
  * @param  size_byte    : Number of data bytes in the command.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
static is25lp032d_status_t is25lp032d_send_command(is25lp032d_obj_t *pobj, uint32_t opcode,
                                                   hal_xspi_addr_mode_t addr_mode,
                                                   hal_xspi_regular_data_mode_t data_mode, uint32_t addr,
                                                   uint32_t dummy_cycles, uint32_t size_byte)
{
  hal_xspi_regular_cmd_t command;

  command.operation_type = HAL_XSPI_OPERATION_COMMON_CFG;
  command.io_select = HAL_XSPI_IO_3_0;
  command.instruction = opcode;
  command.instruction_mode =
    (pobj->interface == IS25LP032D_QPI_MODE) ? HAL_XSPI_INSTRUCTION_4LINES : HAL_XSPI_INSTRUCTION_1LINE;
  command.instruction_width = HAL_XSPI_INSTRUCTION_8BIT;
  command.instruction_dtr_mode_status = HAL_XSPI_INSTRUCTION_DTR_DISABLED;
  command.addr = addr;
  command.addr_mode = addr_mode;
  command.addr_width = HAL_XSPI_ADDR_24BIT;
  command.addr_dtr_mode_status = HAL_XSPI_ADDR_DTR_DISABLED;
  command.alternate_bytes = 0U;
  command.alternate_bytes_mode = HAL_XSPI_ALTERNATE_BYTES_NONE;
  command.alternate_bytes_width = HAL_XSPI_ALTERNATE_BYTES_8BIT;
  command.alternate_bytes_dtr_mode_status = HAL_XSPI_ALTERNATE_BYTES_DTR_DISABLED;
  command.data_mode = data_mode;
  command.data_dtr_mode_status = HAL_XSPI_DATA_DTR_DISABLED;
  command.dummy_cycle = dummy_cycles;
  command.dqs_mode_status = HAL_XSPI_DQS_DISABLED;
  command.size_byte = size_byte;

  if (HAL_XSPI_SendRegularCmd(pobj->io.phxspi, &command, IS25LP032D_CMD_TIMEOUT_VALUE) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Configure and send a flash read command.
  * @param  pobj      : Part object pointer.
  * @param  addr      : Start address to read from.
  * @param  size_byte : Number of bytes to read.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
static is25lp032d_status_t is25lp032d_send_read_command(is25lp032d_obj_t *pobj, uint32_t addr, uint32_t size_byte)
{
  hal_xspi_regular_cmd_t command;

  command.operation_type = HAL_XSPI_OPERATION_COMMON_CFG;
  command.io_select = HAL_XSPI_IO_3_0;
  command.instruction_width = HAL_XSPI_INSTRUCTION_8BIT;
  command.instruction_dtr_mode_status = HAL_XSPI_INSTRUCTION_DTR_DISABLED;
  command.addr = addr;
  command.addr_width = HAL_XSPI_ADDR_24BIT;
  command.addr_dtr_mode_status = (pobj->transfer_rate == IS25LP032D_DTR_TRANSFER) ? HAL_XSPI_ADDR_DTR_ENABLED
                                 : HAL_XSPI_ADDR_DTR_DISABLED;
  command.alternate_bytes = 0U;
  command.alternate_bytes_mode = HAL_XSPI_ALTERNATE_BYTES_NONE;
  command.alternate_bytes_width = HAL_XSPI_ALTERNATE_BYTES_8BIT;
  command.alternate_bytes_dtr_mode_status = HAL_XSPI_ALTERNATE_BYTES_DTR_DISABLED;
  command.data_dtr_mode_status = (pobj->transfer_rate == IS25LP032D_DTR_TRANSFER) ? HAL_XSPI_DATA_DTR_ENABLED
                                 : HAL_XSPI_DATA_DTR_DISABLED;
  command.dqs_mode_status = HAL_XSPI_DQS_DISABLED;
  command.size_byte = size_byte;

  /* Select the read opcode and bus widths for the interface and transfer rate. */
  switch (pobj->interface)
  {
    case IS25LP032D_QPI_MODE:
      command.instruction = (pobj->transfer_rate == IS25LP032D_DTR_TRANSFER) ? IS25LP032D_FAST_READ_DTR_CMD
                            : IS25LP032D_FAST_READ_CMD;
      command.instruction_mode = HAL_XSPI_INSTRUCTION_4LINES;
      command.addr_mode = HAL_XSPI_ADDR_4LINES;
      command.data_mode = HAL_XSPI_REGULAR_DATA_4LINES;
      command.dummy_cycle = IS25LP032D_QPI_READ_DUMMY_CYCLES;
      break;
    case IS25LP032D_QUAD_IO_MODE:
      command.instruction = (pobj->transfer_rate == IS25LP032D_DTR_TRANSFER)
                            ? IS25LP032D_FAST_READ_QUAD_IO_DTR_CMD
                            : IS25LP032D_FAST_READ_QUAD_IO_CMD;
      command.instruction_mode = HAL_XSPI_INSTRUCTION_1LINE;
      command.addr_mode = HAL_XSPI_ADDR_4LINES;
      command.data_mode = HAL_XSPI_REGULAR_DATA_4LINES;
      /* Drive the mode byte explicitly so floating lines cannot enable AX read mode. */
      command.alternate_bytes = IS25LP032D_QUAD_IO_MODE_BYTE;
      command.alternate_bytes_mode = HAL_XSPI_ALTERNATE_BYTES_4LINES;
      command.alternate_bytes_dtr_mode_status = (pobj->transfer_rate == IS25LP032D_DTR_TRANSFER)
                                                ? HAL_XSPI_ALTERNATE_BYTES_DTR_ENABLED
                                                : HAL_XSPI_ALTERNATE_BYTES_DTR_DISABLED;
      command.dummy_cycle = (pobj->transfer_rate == IS25LP032D_DTR_TRANSFER) ? IS25LP032D_QUAD_IO_DTR_DUMMY_CYCLES
                            : IS25LP032D_QUAD_IO_STR_DUMMY_CYCLES;
      break;
    case IS25LP032D_SPI_MODE:
      command.instruction = (pobj->transfer_rate == IS25LP032D_DTR_TRANSFER) ? IS25LP032D_FAST_READ_DTR_CMD
                            : IS25LP032D_FAST_READ_CMD;
      command.instruction_mode = HAL_XSPI_INSTRUCTION_1LINE;
      command.addr_mode = HAL_XSPI_ADDR_1LINE;
      command.data_mode = HAL_XSPI_REGULAR_DATA_1LINE;
      command.dummy_cycle = (pobj->transfer_rate == IS25LP032D_DTR_TRANSFER)
                            ? IS25LP032D_SPI_READ_DTR_DUMMY_CYCLES
                            : IS25LP032D_SPI_READ_DUMMY_CYCLES;
      break;
    default:
      return IS25LP032D_ERROR;
      break;
  }

  if (HAL_XSPI_SendRegularCmd(pobj->io.phxspi, &command, IS25LP032D_CMD_TIMEOUT_VALUE) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Enable flash write operations and confirm the write-enable latch.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
static is25lp032d_status_t is25lp032d_write_enable(is25lp032d_obj_t *pobj)
{
  if (is25lp032d_send_command(pobj, IS25LP032D_WRITE_ENABLE_CMD, HAL_XSPI_ADDR_NONE, HAL_XSPI_REGULAR_DATA_NONE, 0U,
                              0U, 1U) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  if (is25lp032d_wel_autopolling(pobj) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Poll the flash until the write-in-progress bit is cleared.
  * @param  pobj    : Part object pointer.
  * @param  timeout : Maximum polling time.
  * @retval IS25LP032D_OK when the flash is ready, IS25LP032D_ERROR otherwise.
  */
static is25lp032d_status_t is25lp032d_wip_autopolling(is25lp032d_obj_t *pobj, uint32_t timeout)
{
  hal_xspi_auto_polling_config_t polling_config;
  hal_xspi_regular_data_mode_t data_mode;

  /* Read the status register using the active command width. */
  if (pobj->interface == IS25LP032D_QPI_MODE)
  {
    data_mode = HAL_XSPI_REGULAR_DATA_4LINES;
  }
  else
  {
    data_mode = HAL_XSPI_REGULAR_DATA_1LINE;
  }

  if (is25lp032d_send_command(pobj, IS25LP032D_READ_STATUS_REG_CMD, HAL_XSPI_ADDR_NONE, data_mode, 0U, 0U, 1U) !=
      IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Match WIP against zero to detect when the flash is ready. */
  polling_config.match_value = 0U;
  polling_config.match_mask = IS25LP032D_SR_WIP;
  polling_config.match_mode = HAL_XSPI_MATCH_MODE_AND;
  polling_config.interval_cycle = IS25LP032D_AUTOPOLLING_INTERVAL_TIME;
  polling_config.automatic_stop_status = HAL_XSPI_AUTOMATIC_STOP_ENABLED;
  /* Start auto-polling until the write-in-progress bit clears. */
  if (HAL_XSPI_ExecRegularAutoPoll(pobj->io.phxspi, &polling_config, timeout) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Poll the flash until the write-enable latch is set.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK when the latch is set, IS25LP032D_ERROR otherwise.
  */
static is25lp032d_status_t is25lp032d_wel_autopolling(is25lp032d_obj_t *pobj)
{
  hal_xspi_auto_polling_config_t polling_config;
  hal_xspi_regular_data_mode_t data_mode;

  /* Read the status register using the active command width. */
  if (pobj->interface == IS25LP032D_QPI_MODE)
  {
    data_mode = HAL_XSPI_REGULAR_DATA_4LINES;
  }
  else
  {
    data_mode = HAL_XSPI_REGULAR_DATA_1LINE;
  }

  if (is25lp032d_send_command(pobj, IS25LP032D_READ_STATUS_REG_CMD, HAL_XSPI_ADDR_NONE, data_mode, 0U, 0U, 1U) !=
      IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Match WEL against one to confirm write enable has taken effect. */
  polling_config.match_value = IS25LP032D_SR_WEL;
  polling_config.match_mask = IS25LP032D_SR_WEL;
  polling_config.match_mode = HAL_XSPI_MATCH_MODE_AND;
  polling_config.interval_cycle = IS25LP032D_AUTOPOLLING_INTERVAL_TIME;
  polling_config.automatic_stop_status = HAL_XSPI_AUTOMATIC_STOP_ENABLED;
  /* Start auto-polling for the write-enable latch. */
  if (HAL_XSPI_ExecRegularAutoPoll(pobj->io.phxspi, &polling_config, IS25LP032D_CMD_TIMEOUT_VALUE) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Write the supported configuration bits to the status register.
  * @param  pobj  : Part object pointer.
  * @param  value : Status register value to write.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
static is25lp032d_status_t is25lp032d_write_status_register(is25lp032d_obj_t *pobj, uint8_t value)
{
  hal_xspi_regular_data_mode_t data_mode;
  uint8_t status_register;
  uint8_t status_mask = (uint8_t)(IS25LP032D_SR_BP | IS25LP032D_SR_QE);
  uint8_t masked_value = (uint8_t)(value & status_mask);

  if ((pobj == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT))
  {
    return IS25LP032D_ERROR;
  }

  if (pobj->interface == IS25LP032D_QPI_MODE)
  {
    data_mode = HAL_XSPI_REGULAR_DATA_4LINES;
  }
  else
  {
    data_mode = HAL_XSPI_REGULAR_DATA_1LINE;
  }
  /* Check Flash busy state. */
  if (is25lp032d_wip_autopolling(pobj, IS25LP032D_CMD_TIMEOUT_VALUE) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  if (is25lp032d_read_status_register(pobj, &status_register) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  if ((status_register & IS25LP032D_SR_SRWD) != 0U)
  {
    /* Status-register write protection is enabled. */
    return IS25LP032D_ERROR;
  }

  /* Enable write operations. */
  if (is25lp032d_write_enable(pobj) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Send the status register write command. */
  if (is25lp032d_send_command(pobj, IS25LP032D_WRITE_STATUS_REG_CMD, HAL_XSPI_ADDR_NONE, data_mode, 0U, 0U, 1U) !=
      IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Transmit the new status register value. */
  if (HAL_XSPI_Transmit(pobj->io.phxspi, &masked_value, IS25LP032D_CMD_TIMEOUT_VALUE) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Wait for the status register write to complete. */
  if (is25lp032d_wip_autopolling(pobj, IS25LP032D_WRITE_REG_TIMEOUT) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Program one page-sized portion of flash data.
  * @param  pobj      : Part object pointer.
  * @param  addr      : Start address to program.
  * @param  p_data    : Pointer to the data buffer.
  * @param  size_byte : Number of bytes to program.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
static is25lp032d_status_t is25lp032d_write_page(is25lp032d_obj_t *pobj, uint32_t addr, uint8_t *p_data,
                                                 uint32_t size_byte)
{
  hal_xspi_addr_mode_t addr_mode = HAL_XSPI_ADDR_1LINE;
  hal_xspi_regular_data_mode_t data_mode = HAL_XSPI_REGULAR_DATA_1LINE;
  uint32_t opcode = IS25LP032D_PAGE_PROG_CMD;

  if (pobj->interface == IS25LP032D_QPI_MODE)
  {
    addr_mode = HAL_XSPI_ADDR_4LINES;
    data_mode = HAL_XSPI_REGULAR_DATA_4LINES;
  }
  else if (pobj->interface == IS25LP032D_QUAD_IO_MODE)
  {
    /* Quad input page program sends the address on a single line. */
    data_mode = HAL_XSPI_REGULAR_DATA_4LINES;
    opcode = IS25LP032D_QUAD_PAGE_PROG_CMD;
  }
  else
  {
    /* Keep the default single-line mode. */
  }

  /* Check Flash busy state. */
  if (is25lp032d_wip_autopolling(pobj, IS25LP032D_CMD_TIMEOUT_VALUE) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Enable write operations. */
  if (is25lp032d_write_enable(pobj) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Send the page program command. */
  if (is25lp032d_send_command(pobj, opcode, addr_mode, data_mode, addr, 0U, size_byte) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Transmit the page data. */
  if (HAL_XSPI_Transmit(pobj->io.phxspi, p_data, IS25LP032D_CMD_TIMEOUT_VALUE) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Wait for page programming to complete. */
  if (is25lp032d_wip_autopolling(pobj, IS25LP032D_CMD_TIMEOUT_VALUE) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Send the release deep power-down command and wait for tRES1.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
static is25lp032d_status_t is25lp032d_release_power_down(is25lp032d_obj_t *pobj)
{
  if (is25lp032d_send_command(pobj, IS25LP032D_EXIT_POWER_DOWN_CMD, HAL_XSPI_ADDR_NONE, HAL_XSPI_REGULAR_DATA_NONE, 0U,
                              0U, 1U) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  /* Wait for tRES1 before issuing another command. */
  HAL_Delay(1U);
  return IS25LP032D_OK;
}

#if defined (IS25LP032D_CALLBACKS) && (IS25LP032D_CALLBACKS == 1)
#if defined (USE_HAL_XSPI_DMA) && (USE_HAL_XSPI_DMA == 1)

/* Asynchronous DMA transfers ------------------------------------------------*/

static void is25lp032d_write_enable_cb(hal_xspi_handle_t *hxspi);
static void is25lp032d_wr_cplt_cb(hal_xspi_handle_t *hxspi);
static void is25lp032d_rx_cplt_cb(hal_xspi_handle_t *hxspi);
static is25lp032d_status_t is25lp032d_async_rx_setup(is25lp032d_obj_t *pobj);
static void is25lp032d_async_tx_setup(is25lp032d_obj_t *pobj);


/**
  * @brief  End the ongoing async operation and notify the registered callback.
  * @param  pobj   : Part object pointer.
  * @param  status : Result of the operation, readable through is25lp032d_exec_data_handler().
  */
static void is25lp032d_async_complete(is25lp032d_obj_t *pobj, is25lp032d_status_t status)
{
  /* Copied first: the callback is allowed to start a new transfer. */
  is25lp032d_callback_ctx_t cb_ctx = (pobj->async_context.async_state == IS25LP032D_ASYNC_OPERATION_WRITE)
                                     ? pobj->wr_cb_ctx
                                     : pobj->rd_cb_ctx;

  /* Clear async state and preserve the result for the thread-mode handler. */
  pobj->async_context.async_state = IS25LP032D_ASYNC_OPERATION_NONE;
  pobj->async_context.async_write_phase = IS25LP032D_ASYNC_WRITE_IDLE;
  pobj->async_context.async_read_phase = IS25LP032D_ASYNC_READ_IDLE;
  pobj->async_context.status = status;

  if (cb_ctx.callback != NULL)
  {
    cb_ctx.callback(pobj, cb_ctx.arg);
  }
}

/**
  * @brief  Send the write enable command in interrupt mode.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
static is25lp032d_status_t is25lp032d_write_enable_it(is25lp032d_obj_t *pobj)
{
  hal_xspi_regular_cmd_t command;

  /* Build a WREN command using the instruction width of the active interface. */
  command.operation_type = HAL_XSPI_OPERATION_COMMON_CFG;
  command.io_select = HAL_XSPI_IO_3_0;
  command.instruction = IS25LP032D_WRITE_ENABLE_CMD;
  command.instruction_mode =
    (pobj->interface == IS25LP032D_QPI_MODE) ? HAL_XSPI_INSTRUCTION_4LINES : HAL_XSPI_INSTRUCTION_1LINE;
  command.instruction_width = HAL_XSPI_INSTRUCTION_8BIT;
  command.instruction_dtr_mode_status = HAL_XSPI_INSTRUCTION_DTR_DISABLED;
  command.addr = 0U;
  command.addr_mode = HAL_XSPI_ADDR_NONE;
  command.addr_width = HAL_XSPI_ADDR_24BIT;
  command.addr_dtr_mode_status = HAL_XSPI_ADDR_DTR_DISABLED;
  command.alternate_bytes = 0U;
  command.alternate_bytes_mode = HAL_XSPI_ALTERNATE_BYTES_NONE;
  command.alternate_bytes_width = HAL_XSPI_ALTERNATE_BYTES_8BIT;
  command.alternate_bytes_dtr_mode_status = HAL_XSPI_ALTERNATE_BYTES_DTR_DISABLED;
  command.data_mode = HAL_XSPI_REGULAR_DATA_NONE;
  command.data_dtr_mode_status = HAL_XSPI_DATA_DTR_DISABLED;
  command.dummy_cycle = 0U;
  command.dqs_mode_status = HAL_XSPI_DQS_DISABLED;
  command.size_byte = 1U;

  /* Register the callback that handles WREN completion. */
  if (HAL_XSPI_RegisterCmdCpltCallback(pobj->io.phxspi, is25lp032d_write_enable_cb) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  if (HAL_XSPI_SendRegularCmd_IT(pobj->io.phxspi, &command) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Register a user-provided aligned buffer used for asynchronous DMA transfers.
  * @param  pobj   : Part object pointer.
  * @param  buffer : Buffer aligned on IS25LP032D_ALIGNMENT_SIZE, or NULL to restore the internal buffer.
  * @param  size   : Buffer size in bytes, at least IS25LP032D_PAGE_SIZE. It is rounded down to a multiple of
  *                  IS25LP032D_ALIGNMENT_SIZE so cache maintenance never touches the neighbouring data.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_set_dma_buffer(is25lp032d_obj_t *pobj, uint8_t *buffer, uint32_t size)
{
  /* Do not replace the buffer while an asynchronous transfer is active. */
  if (pobj == NULL)
  {
    return IS25LP032D_ERROR;
  }

  if (pobj->async_context.async_state != IS25LP032D_ASYNC_OPERATION_NONE)
  {
    return IS25LP032D_ERROR;
  }

  if (buffer == NULL)
  {
    /* Restore the built-in page-sized bounce buffer. */
    pobj->async_context.dma_buffer = is25lp032d_async_page_buffer;
    pobj->async_context.dma_buffer_size = IS25LP032D_PAGE_SIZE;
    return IS25LP032D_OK;
  }

  /* A page program chunk must fit in the buffer. */
  if ((((uintptr_t)buffer % IS25LP032D_ALIGNMENT_SIZE) != 0U) || (size < IS25LP032D_PAGE_SIZE))
  {
    return IS25LP032D_ERROR;
  }

  /* Keep the usable size aligned for DMA and cache maintenance. */
  pobj->async_context.dma_buffer = buffer;
  pobj->async_context.dma_buffer_size = size - (size % IS25LP032D_ALIGNMENT_SIZE);
  return IS25LP032D_OK;
}

/**
  * @brief  Register the read complete callback.
  * @param  pobj  : Part object pointer.
  * @param  cb    : Callback called when a read started by is25lp032d_read_dma_async() completes.
  * @param  p_arg : Optional argument given to the callback.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_register_read_cplt_callback(is25lp032d_obj_t *pobj, is25lp032d_callback_t cb,
                                                           void *p_arg)
{
  if ((pobj == NULL) || (cb == NULL))
  {
    return IS25LP032D_ERROR;
  }

  pobj->rd_cb_ctx.callback = cb;
  pobj->rd_cb_ctx.arg = p_arg;
  return IS25LP032D_OK;
}

/**
  * @brief  Register the write complete callback.
  * @param  pobj  : Part object pointer.
  * @param  cb    : Callback called when a write started by is25lp032d_write_dma_async() completes.
  * @param  p_arg : Optional argument given to the callback.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_register_write_cplt_callback(is25lp032d_obj_t *pobj, is25lp032d_callback_t cb,
                                                            void *p_arg)
{
  if ((pobj == NULL) || (cb == NULL))
  {
    return IS25LP032D_ERROR;
  }

  pobj->wr_cb_ctx.callback = cb;
  pobj->wr_cb_ctx.arg = p_arg;
  return IS25LP032D_OK;
}

/**
  * @brief  Get the current step of the asynchronous write state machine.
  * @param  pobj : Part object pointer.
  * @retval Asynchronous write phase.
  */
is25lp032d_async_write_phase_t is25lp032d_get_async_write_phase(is25lp032d_obj_t *pobj)
{
  return pobj->async_context.async_write_phase;
}

/**
  * @brief  Get the current step of the asynchronous read state machine.
  * @param  pobj : Part object pointer.
  * @retval Asynchronous read phase.
  */
is25lp032d_async_read_phase_t is25lp032d_get_async_read_phase(is25lp032d_obj_t *pobj)
{
  return pobj->async_context.async_read_phase;
}

/**
  * @brief  Read data from the flash in DMA mode.
  * @param  pobj      : Part object pointer.
  * @param  addr      : Start address to read from.
  * @param  p_data    : Pointer to the read data buffer.
  * @param  size_byte : Number of bytes to read.
  * @note   A buffer aligned on IS25LP032D_ALIGNMENT_SIZE is received directly, except a tail smaller than
  *         IS25LP032D_ALIGNMENT_SIZE. Any other buffer goes through the bounce buffer.
  * @note   In DTR mode, addr and size_byte must both be even.
  * @note   is25lp032d_exec_data_handler() must be called from thread mode until the read callback is called.
  * @retval IS25LP032D_OK if the transfer started, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_read_dma_async(is25lp032d_obj_t *pobj, uint32_t addr, uint8_t *p_data,
                                              uint32_t size_byte)
{
  if ((pobj == NULL)
      || (p_data == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT))
  {
    return IS25LP032D_ERROR;
  }

  /* Ensure the complete read range fits in the flash. */
  if ((addr > IS25LP032D_FLASH_SIZE) || (size_byte > (IS25LP032D_FLASH_SIZE - addr)))
  {
    return IS25LP032D_ERROR;
  }

  /* DTR mode transfers data by pairs. */
  if ((pobj->transfer_rate == IS25LP032D_DTR_TRANSFER) && (((size_byte & 1U) != 0U) || ((addr & 1U) != 0U)))
  {
    return IS25LP032D_ERROR;
  }

  if (size_byte == 0U)
  {
    /* No DMA operation is needed for an empty read. */
    return IS25LP032D_OK;
  }

  if (pobj->async_context.async_state != IS25LP032D_ASYNC_OPERATION_NONE)
  {
    return IS25LP032D_ERROR;
  }

  /* Initialize the context consumed by the DMA callbacks and handler. */
  pobj->async_context.current_addr = addr;
  pobj->async_context.transfer_buffer = p_data;
  pobj->async_context.current_index = 0U;
  pobj->async_context.total_size = size_byte;
  pobj->async_context.current_transfer_len = 0U;
  pobj->async_context.status = IS25LP032D_OK;
  pobj->async_context.wait_start_tick = HAL_GetTick();
  pobj->async_context.async_write_phase = IS25LP032D_ASYNC_WRITE_IDLE;
  pobj->async_context.async_read_phase = IS25LP032D_ASYNC_READ_WAIT_READY;
  pobj->async_context.async_state = IS25LP032D_ASYNC_OPERATION_READ;
  /* Make the part object available to the XSPI completion callbacks. */
  HAL_XSPI_SetUserData(pobj->io.phxspi, pobj);

  if (is25lp032d_async_rx_setup(pobj) != IS25LP032D_OK)
  {
    pobj->async_context.async_state = IS25LP032D_ASYNC_OPERATION_NONE;
    pobj->async_context.async_write_phase = IS25LP032D_ASYNC_WRITE_IDLE;
    pobj->async_context.async_read_phase = IS25LP032D_ASYNC_READ_IDLE;
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Set up and start the next read chunk.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK if the chunk started or the read completed, IS25LP032D_ERROR otherwise.
  */
static is25lp032d_status_t is25lp032d_async_rx_setup(is25lp032d_obj_t *pobj)
{
  uint32_t remaining = pobj->async_context.total_size - pobj->async_context.current_index;
  uint8_t *p_user;
  uint8_t *buffer;
  uint32_t chunk;

  if (remaining == 0U)
  {
    is25lp032d_async_complete(pobj, IS25LP032D_OK);
    return IS25LP032D_OK;
  }

  p_user = &pobj->async_context.transfer_buffer[pobj->async_context.current_index];
  if ((((uintptr_t)p_user % IS25LP032D_ALIGNMENT_SIZE) == 0U) && (remaining >= IS25LP032D_ALIGNMENT_SIZE))
  {
    /* Use the user buffer only for complete aligned cache lines. */
    buffer = p_user;
    chunk = remaining - (remaining % IS25LP032D_ALIGNMENT_SIZE);
    pobj->async_context.is_direct = 1U;
  }
  else
  {
    /* Bounce unaligned data and short tails to keep cache maintenance in bounds. */
    buffer = pobj->async_context.dma_buffer;
    chunk = (remaining > pobj->async_context.dma_buffer_size) ? pobj->async_context.dma_buffer_size : remaining;
    pobj->async_context.is_direct = 0U;
  }
  pobj->async_context.current_transfer_len = chunk;

#if defined (__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
  /* Write back dirty lines so they cannot be evicted over the received data. */
  SCB_CleanDCache_by_Addr(buffer, (int32_t)chunk);
#endif /* __DCACHE_PRESENT */

  if (HAL_XSPI_RegisterRxCpltCallback(pobj->io.phxspi, is25lp032d_rx_cplt_cb) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  if (is25lp032d_send_read_command(pobj, pobj->async_context.current_addr, chunk) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  if (HAL_XSPI_Receive_DMA(pobj->io.phxspi, buffer) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Read a flash status bit and return BUSY until it matches or times out.
  * @param  pobj  : Part object pointer.
  * @param  mask  : Status bit mask to compare.
  * @param  value : Expected masked status value.
  * @retval IS25LP032D_OK on match, IS25LP032D_BUSY while waiting, IS25LP032D_ERROR on failure or timeout.
  */
static is25lp032d_status_t is25lp032d_async_wait_status(is25lp032d_obj_t *pobj, uint8_t mask, uint8_t value)
{
  uint8_t status_register;

  if (is25lp032d_read_status_register(pobj, &status_register) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

  if ((status_register & mask) == value)
  {
    return IS25LP032D_OK;
  }

  if ((HAL_GetTick() - pobj->async_context.wait_start_tick) >= IS25LP032D_CMD_TIMEOUT_VALUE)
  {
    /* timeout error */
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_BUSY;
}

/**
  * @brief  Receive chunk complete callback: the cache maintenance and copy are deferred to thread mode.
  * @param  hxspi : XSPI handle.
  */
static void is25lp032d_rx_cplt_cb(hal_xspi_handle_t *hxspi)
{
  is25lp032d_obj_t *pobj = (is25lp032d_obj_t *)HAL_XSPI_GetUserData(hxspi);

  if (pobj->async_context.async_read_phase == IS25LP032D_ASYNC_READING)
  {
    pobj->async_context.async_read_phase = IS25LP032D_ASYNC_READ_CPY_PENDING;
  }
}

/**
  * @brief  Write data to the flash in DMA mode, splitting transfers at page boundaries.
  * @param  pobj      : Part object pointer.
  * @param  addr      : Start address to write to.
  * @param  p_data    : Pointer to the data buffer to write.
  * @param  size_byte : Number of bytes to write.
  * @note   A page chunk whose source is aligned on IS25LP032D_ALIGNMENT_SIZE is sent directly, any other chunk
  *         goes through the bounce buffer.
  * @note   is25lp032d_exec_data_handler() must be called from thread mode until the write callback is called.
  * @retval IS25LP032D_OK if the transfer started, IS25LP032D_ERROR otherwise.
  */
is25lp032d_status_t is25lp032d_write_dma_async(is25lp032d_obj_t *pobj, uint32_t addr, uint8_t *p_data,
                                               uint32_t size_byte)
{
  if ((pobj == NULL)
      || (p_data == NULL)
      || (pobj->is_initialized != IS25LP032D_INIT_OK)
      || (pobj->access_mode != IS25LP032D_ACCESS_INDIRECT))
  {
    return IS25LP032D_ERROR;
  }

  if ((addr > IS25LP032D_FLASH_SIZE) || (size_byte > (IS25LP032D_FLASH_SIZE - addr)))
  {
    return IS25LP032D_ERROR;
  }

  if (size_byte == 0U)
  {
    return IS25LP032D_OK;
  }

  if (pobj->async_context.async_state != IS25LP032D_ASYNC_OPERATION_NONE)
  {
    return IS25LP032D_ERROR;
  }

  pobj->async_context.current_addr = addr;
  pobj->async_context.transfer_buffer = p_data;
  pobj->async_context.current_index = 0U;
  pobj->async_context.total_size = size_byte;
  pobj->async_context.current_transfer_len = 0U;
  pobj->async_context.status = IS25LP032D_OK;
  pobj->async_context.async_read_phase = IS25LP032D_ASYNC_READ_IDLE;
  pobj->async_context.async_write_phase = IS25LP032D_ASYNC_WRITE_IDLE;
  pobj->async_context.async_state = IS25LP032D_ASYNC_OPERATION_WRITE;
  HAL_XSPI_SetUserData(pobj->io.phxspi, pobj);

  /* The copy and the write sequence start from is25lp032d_exec_data_handler(). */
  is25lp032d_async_tx_setup(pobj);
  return IS25LP032D_OK;
}

/**
  * @brief  Prepare the next page program chunk.
  * @param  pobj : Part object pointer.
  */
static void is25lp032d_async_tx_setup(is25lp032d_obj_t *pobj)
{
  uint32_t remaining = pobj->async_context.total_size - pobj->async_context.current_index;
  /* A page program command must not cross a page boundary. */
  uint32_t page_room = IS25LP032D_PAGE_SIZE - (pobj->async_context.current_addr % IS25LP032D_PAGE_SIZE);
  uint8_t *p_user = &pobj->async_context.transfer_buffer[pobj->async_context.current_index];

  pobj->async_context.current_transfer_len = (remaining < page_room) ? remaining : page_room;
  /* Aligned source chunks can be sent directly; other chunks use the bounce buffer. */
  pobj->async_context.is_direct = (((uintptr_t)p_user % IS25LP032D_ALIGNMENT_SIZE) == 0U) ? 1U : 0U;
  pobj->async_context.async_write_phase = IS25LP032D_ASYNC_WRITE_CPY_PENDING;
}

/**
  * @brief  Send the page program command and start the data DMA of the current chunk.
  * @param  pobj : Part object pointer.
  * @retval IS25LP032D_OK on success, IS25LP032D_ERROR otherwise.
  */
static is25lp032d_status_t is25lp032d_async_write(is25lp032d_obj_t *pobj)
{
  hal_xspi_addr_mode_t addr_mode = HAL_XSPI_ADDR_1LINE;
  hal_xspi_regular_data_mode_t data_mode = HAL_XSPI_REGULAR_DATA_1LINE;
  uint32_t opcode = IS25LP032D_PAGE_PROG_CMD;
  uint8_t *buffer;

  if (pobj->interface == IS25LP032D_QPI_MODE)
  {
    addr_mode = HAL_XSPI_ADDR_4LINES;
    data_mode = HAL_XSPI_REGULAR_DATA_4LINES;
  }
  else if (pobj->interface == IS25LP032D_QUAD_IO_MODE)
  {
    /* Quad input page program sends the address on a single line. */
    data_mode = HAL_XSPI_REGULAR_DATA_4LINES;
    opcode = IS25LP032D_QUAD_PAGE_PROG_CMD;
  }
  else
  {
    /* Keep the default single-line mode. */
  }

  if (pobj->async_context.is_direct != 0U)
  {
    buffer = &pobj->async_context.transfer_buffer[pobj->async_context.current_index];
  }
  else
  {
    /* The bounce buffer holds the copied chunk when the source is not DMA-aligned. */
    buffer = pobj->async_context.dma_buffer;
  }

  if (HAL_XSPI_RegisterTxCpltCallback(pobj->io.phxspi, is25lp032d_wr_cplt_cb) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  if (is25lp032d_send_command(pobj, opcode, addr_mode, data_mode, pobj->async_context.current_addr, 0U,
                              pobj->async_context.current_transfer_len) != IS25LP032D_OK)
  {
    return IS25LP032D_ERROR;
  }

#if defined (__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
  /* The DMA reads the memory, not the cache. */
  SCB_CleanDCache_by_Addr(buffer, (int32_t)pobj->async_context.current_transfer_len);
#endif /* __DCACHE_PRESENT */

  if (HAL_XSPI_Transmit_DMA(pobj->io.phxspi, buffer) != HAL_OK)
  {
    return IS25LP032D_ERROR;
  }

  return IS25LP032D_OK;
}

/**
  * @brief  Command complete callback: the write enable command was sent.
  * @param  hxspi : XSPI handle.
  */
static void is25lp032d_write_enable_cb(hal_xspi_handle_t *hxspi)
{
  is25lp032d_obj_t *pobj = (is25lp032d_obj_t *)HAL_XSPI_GetUserData(hxspi);

  if (pobj->async_context.async_write_phase == IS25LP032D_ASYNC_WRITE_ENABLE)
  {
    pobj->async_context.async_write_phase = IS25LP032D_ASYNC_WRITE_WAIT_WEL;
  }
}

/**
  * @brief  Transmit complete callback: prepare the next chunk or wait for the last program to end.
  * @param  hxspi : XSPI handle.
  */
static void is25lp032d_wr_cplt_cb(hal_xspi_handle_t *hxspi)
{
  is25lp032d_obj_t *pobj = (is25lp032d_obj_t *)HAL_XSPI_GetUserData(hxspi);

  if (pobj->async_context.async_write_phase == IS25LP032D_ASYNC_WRITE_ONGOING)
  {
    pobj->async_context.current_addr += pobj->async_context.current_transfer_len;
    pobj->async_context.current_index += pobj->async_context.current_transfer_len;

    if (pobj->async_context.current_index >= pobj->async_context.total_size)
    {
      pobj->async_context.async_write_phase = IS25LP032D_ASYNC_WRITE_WAIT_PROGRAM;
      pobj->async_context.wait_start_tick = HAL_GetTick();
    }
    else
    {
      is25lp032d_async_tx_setup(pobj);
    }
  }
}

/**
  * @brief  Thread-mode handler of the asynchronous DMA state machines.
  *         It copies through the bounce buffer, maintains the cache and starts the next steps,
  *         which must not be done in interrupt context.
  * @param  pobj : Part object pointer.
  * @note   Call it periodically (e.g. in the application main loop) until the completion callback is called.
  * @retval IS25LP032D_BUSY while a transfer is ongoing, otherwise the result of the last transfer:
  *         IS25LP032D_OK or IS25LP032D_ERROR.
  */
is25lp032d_status_t is25lp032d_exec_data_handler(is25lp032d_obj_t *pobj)
{
  is25lp032d_async_transfer_context_t *p_ctx;
  is25lp032d_status_t wait_status;

  if (pobj == NULL)
  {
    return IS25LP032D_ERROR;
  }

  p_ctx = &pobj->async_context;

  if (p_ctx->async_state == IS25LP032D_ASYNC_OPERATION_WRITE)
  {
    switch (p_ctx->async_write_phase)
    {
      case IS25LP032D_ASYNC_WRITE_CPY_PENDING:
        /* Prepare the next page chunk when the user buffer cannot be used directly. */
        if (p_ctx->is_direct == 0U)
        {
          /* The bounce buffer is written back to memory by is25lp032d_async_write(). */
          for (uint32_t i = 0U; i < p_ctx->current_transfer_len; i++)
          {
            p_ctx->dma_buffer[i] = p_ctx->transfer_buffer[p_ctx->current_index + i];
          }
        }

        p_ctx->async_write_phase = IS25LP032D_ASYNC_WRITE_WAIT_READY;
        p_ctx->wait_start_tick = HAL_GetTick();
        break;
      case IS25LP032D_ASYNC_WRITE_WAIT_READY:
        /* Do not send WREN until any previous flash operation is complete. */
        wait_status = is25lp032d_async_wait_status(pobj, IS25LP032D_SR_WIP, 0U);
        if (wait_status == IS25LP032D_OK)
        {
          p_ctx->async_write_phase = IS25LP032D_ASYNC_WRITE_ENABLE;
          p_ctx->wait_start_tick = HAL_GetTick();
          if (is25lp032d_write_enable_it(pobj) != IS25LP032D_OK)
          {
            is25lp032d_async_complete(pobj, IS25LP032D_ERROR);
          }
        }
        else if (wait_status == IS25LP032D_ERROR)
        {
          is25lp032d_async_complete(pobj, IS25LP032D_ERROR);
        }
        else
        {
          /* Continue waiting for the flash to become ready. */
        }
        break;
      case IS25LP032D_ASYNC_WRITE_ENABLE:
        /* Wait for the WREN command callback to move the operation to WAIT_WEL. */
        if ((HAL_GetTick() - p_ctx->wait_start_tick) >= IS25LP032D_CMD_TIMEOUT_VALUE)
        {
          is25lp032d_async_complete(pobj, IS25LP032D_ERROR);
        }
        break;
      case IS25LP032D_ASYNC_WRITE_WAIT_WEL:
        /* Confirm the flash latched WREN before starting the page-program transfer. */
        wait_status = is25lp032d_async_wait_status(pobj, IS25LP032D_SR_WEL, IS25LP032D_SR_WEL);
        if (wait_status == IS25LP032D_OK)
        {
          p_ctx->async_write_phase = IS25LP032D_ASYNC_WRITE_ONGOING;
          if (is25lp032d_async_write(pobj) != IS25LP032D_OK)
          {
            is25lp032d_async_complete(pobj, IS25LP032D_ERROR);
          }
        }
        else if (wait_status == IS25LP032D_ERROR)
        {
          is25lp032d_async_complete(pobj, IS25LP032D_ERROR);
        }
        else
        {
          /* Continue waiting for the write-enable latch. */
        }
        break;
      case IS25LP032D_ASYNC_WRITE_WAIT_PROGRAM:
        /* Complete the transfer once the page program clears WIP. */
        wait_status = is25lp032d_async_wait_status(pobj, IS25LP032D_SR_WIP, 0U);
        if (wait_status == IS25LP032D_OK)
        {
          is25lp032d_async_complete(pobj, IS25LP032D_OK);
        }
        else if (wait_status == IS25LP032D_ERROR)
        {
          is25lp032d_async_complete(pobj, IS25LP032D_ERROR);
        }
        else
        {
          /* Continue waiting for the page program to finish. */
        }
        break;
      default:
        break;
    }
  }
  else if (p_ctx->async_state == IS25LP032D_ASYNC_OPERATION_READ)
  {
    if (p_ctx->async_read_phase == IS25LP032D_ASYNC_READ_WAIT_READY)
    {
      /* Start the next read chunk only after the flash is idle. */
      wait_status = is25lp032d_async_wait_status(pobj, IS25LP032D_SR_WIP, 0U);
      if (wait_status == IS25LP032D_OK)
      {
        p_ctx->async_read_phase = IS25LP032D_ASYNC_READING;
        if (is25lp032d_async_rx_setup(pobj) != IS25LP032D_OK)
        {
          is25lp032d_async_complete(pobj, IS25LP032D_ERROR);
        }
      }
      else if (wait_status == IS25LP032D_ERROR)
      {
        is25lp032d_async_complete(pobj, IS25LP032D_ERROR);
      }
      else
      {
        /* Continue waiting for the flash to become ready. */
      }
    }
    else if (p_ctx->async_read_phase == IS25LP032D_ASYNC_READ_CPY_PENDING)
    {
      /* Finish cache maintenance and any bounce-buffer copy in thread mode. */
      uint8_t *p_user = &p_ctx->transfer_buffer[p_ctx->current_index];
      uint8_t *buffer = (p_ctx->is_direct != 0U) ? p_user : p_ctx->dma_buffer;

#if defined (__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
      /* Drop the stale lines, the DMA wrote the memory behind the cache. */
      SCB_CleanInvalidateDCache_by_Addr(buffer, (int32_t)p_ctx->current_transfer_len);
#endif /* __DCACHE_PRESENT */

      if (p_ctx->is_direct == 0U)
      {
        for (uint32_t i = 0U; i < p_ctx->current_transfer_len; i++)
        {
          p_user[i] = buffer[i];
        }
      }

      p_ctx->current_addr += p_ctx->current_transfer_len;
      p_ctx->current_index += p_ctx->current_transfer_len;
      p_ctx->async_read_phase = IS25LP032D_ASYNC_READING;
      if (is25lp032d_async_rx_setup(pobj) != IS25LP032D_OK)
      {
        is25lp032d_async_complete(pobj, IS25LP032D_ERROR);
      }
    }
    else
    {
      /* Nothing pending. */
    }
  }
  else
  {
    /* Nothing pending. */
  }

  /* Keep polling while active; once complete, return the stored result. */
  return (p_ctx->async_state == IS25LP032D_ASYNC_OPERATION_NONE) ? p_ctx->status : IS25LP032D_BUSY;
}

#endif /* USE_HAL_XSPI_DMA */
#endif /* IS25LP032D_CALLBACKS */
