# __IS25LP032D Part Drivers__

![tag](https://img.shields.io/badge/tag-v2.0.0-brightgreen.svg)
[![release note](https://img.shields.io/badge/release_note-view_html-gold.svg)](https://htmlpreview.github.io/?https://github.com/STMicroelectronics/stm32-is25lp032d-part-drivers/blob/main/Release_Notes.html)

## Overview

The IS25LP032D part driver provides APIs to control the IS25LP032D serial NOR flash memory through the STM32 XSPI HAL.

## Description

### Part IS25LP032D features are controlled through the XSPI HAL API.

The driver supports SPI, Quad I/O, and QPI interfaces, STR and DTR read modes, indirect read/write and erase operations, and memory-mapped reads.

### Peripherals initialization

The IS25LP032D part driver assumes that the application initializes all required peripherals (XSPI, DMA when used, clocks, and GPIO) before initializing the driver. GPIO and peripheral initialization may be provided by STM32CubeMX-generated code or by the application.

## How to use it?

The application provides an `is25lp032d_obj_t` object and assigns the XSPI handle and memory-mapped base address through `is25lp032d_io_init()`. The driver provides a weak implementation that returns an error; the application or generated code must provide the strong implementation.

For example:

```c
#define MX_IS25LP032D_0  0U

int32_t is25lp032d_io_init(is25lp032d_io_t *pio)
{
  if (pio == NULL)
  {
    return -1;
  }

  switch (pio->id)
  {
    case MX_IS25LP032D_0:
      pio->phxspi = MX_IS25LP032D_0_XSPI_GETHANDLE();
      pio->memory_base_address = MX_IS25LP032D_0_MEMORY_MAPPED_BASE;
      break;
    default:
      return -1;
  }

  return (pio->phxspi != NULL) ? 0 : -1;
}
```

Replace the example instance ID and macros with the XSPI handle getter and memory-mapped base address used by the application.
`is25lp032d_init()` calls `is25lp032d_io_init()` internally, so initialize the MCU peripherals first. The part object must be zero-initialized before its first initialization:

```c
static is25lp032d_obj_t FlashObj;

is25lp032d_init(&FlashObj, MX_IS25LP032D_0);
```

After successful initialization, the driver starts in SPI STR mode. Use `is25lp032d_set_memconfig()` to select SPI, Quad I/O, or QPI and the STR or DTR read rate.

## __Asynchronous read and write__

The IS25LP032D part driver provides asynchronous DMA read and write operations. These APIs are enabled when `USE_HAL_XSPI_REGISTER_CALLBACKS`, `USE_HAL_XSPI_USER_DATA`, and `USE_HAL_XSPI_DMA` are all set to `1`.

Register the corresponding completion callback with `is25lp032d_register_read_cplt_callback()` or `is25lp032d_register_write_cplt_callback()`, then start the operation with `is25lp032d_read_dma_async()` or `is25lp032d_write_dma_async()`. Call `is25lp032d_exec_data_handler()` periodically from thread mode until the operation completes. The registered callback is called at completion; the handler returns `IS25LP032D_BUSY` while the operation is active and then returns its result.

The driver handles page-bounded writes and uses an aligned bounce buffer when DMA alignment requires it. The transfer phases can be monitored with `is25lp032d_get_async_read_phase()` and `is25lp032d_get_async_write_phase()`.

## __WP# hardware write protection__

The datasheet's WP# pin protects status-register bits in conjunction with SRWD:

SRWD | WP# level | Status register
-----|-----------|----------------
0 | Low or high | Writable
1 | Low | Protected
1 | High | Writable

The part driver does not configure, drive, or monitor WP#, and it does not provide an API to set or clear SRWD. The application and board design are responsible for the WP# pin. WP# is also used as IO2 in Quad I/O and QPI modes, so it is not available as a separate write-protect signal in those modes.

The driver checks SRWD before writing the status register and returns `IS25LP032D_ERROR` whenever SRWD is set, even if WP# is high. Consequently, block-protection and Quad Enable status-register updates cannot be performed through the driver while SRWD is set.

