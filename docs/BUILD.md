# How to set up environment and build binary

## Prerequisites

- Install [VisualStudio Code](https://code.visualstudio.com/)
- Install [PlatformIO IDE for VSCode](https://platformio.org/install/ide?install=vscode)
- Install [Standard setup toolchain](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/index.html#get-started-get-prerequisites) for your platform


## Getting started

- Checkout or download sources 

- Open project by selecting the project folder

    ![Start](pio_start.png)

    ![Open](pio_open.png)

    This may take a while, because PlatformIO downloads all the required boards and tools for development.

- make your changes

- you can now compile and/or upload your code

If PlatformIO cannot start an upload automatically, put the ESP32 board into
download mode manually: hold **BOOT** (or **FLASH**), press and release
**RESET** (or **EN**), then release **BOOT**/**FLASH** before starting the
upload. Some boards reset automatically; the button names and availability
depend on the board.

    ![Compile](pio_compile.png)

- Build a specific target from the project directory with PlatformIO:

  ```
  pio run -e esp32
  pio run -e esp32-c3
  pio run -e esp32-s2
  pio run -e esp32-s3
  pio run -e esp32-c6
  ```

- The bin-files (bootloader.bin, firmware.bin, partitions.bin) are written to
  `.pio/build/<environment>/`.

## Important configuration

The project uses the target-specific `sdkconfig.*` files supplied in the
repository. They enable the required LWIP NAT options, including
`CONFIG_LWIP_IPV4_NAPT` and port mapping support. Building with plain ESP-IDF
without importing the matching project configuration can therefore fail with
`IP_NAPT must be defined`.

For normal builds, use PlatformIO so that the correct target, partition table,
components, and SDK configuration are selected automatically.
