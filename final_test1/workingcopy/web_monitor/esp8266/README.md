# Legacy ESP8266 WiFi ESP Click setup

This is the previous ESP8266 setup, retained for reference. For the current USB-C ESP32 board, use [the main README](../../README.md). The Nucleo flashing bridge and its former COM3 connection apply only to this legacy procedure.

### WiFi ESP Click on the E155 v4 carrier

With the updated `PA12` chip-select wiring, the Click can stay in the mikroBUS socket for flashing and normal operation. Set **J2 to pins 1–2** (center to `+3.3V`) to pull the Click's reset high. Keep the `PA12` side of J2 open so SPI does not pulse the Click's reset. The socket provides UART, 3.3 V and ground. [E155 carrier schematic](https://hmc-e155.github.io/assets/doc/E155%20Development%20Board%20Schematic.pdf) · [WiFi ESP Click schematic](https://download.mikroe.com/documents/add-on-boards/click/wifi-esp/wifi-esp-click-schematic-v100.pdf)

For an off-socket setup, use these four connections.

| E155 carrier J6 | Click pin |
|---|---|
| 22 (`PA9`, STM32 TX) | `RX` |
| 21 (`PA10`, STM32 RX) | `TX` |
| 4 (regulated 3.3 V) | `3V3` |
| 2 or 5 (ground) | `GND` |

Verify 3.3 V at J6 before connecting the Click. The carrier's 3.3 V regulator is fed from `VIN`. [E155 carrier power guide](https://hmc-e155.github.io/tutorials/tutorial-posts/dev-board-assembly/#powering-the-board)

### Direct wiring on a breadboard

Power the Nucleo-L432KC from USB and the WiFi ESP Click from a separate regulated 3.3 V supply rated for at least 500 mA. Wire with power off. Share ground between the boards and the supply. Use the labels on the two boards.

| From | To |
|---|---|
| Nucleo `D1` (`PA9`, TX) | Click `RX` |
| Nucleo `D0` (`PA10`, RX) | Click `TX` |
| Nucleo `GND` and supply negative | Click `GND` via the breadboard ground rail |
| Regulated 3.3 V supply positive | Click `3.3V` |

The Click supplies pull-ups for `EN` and `RST`. Use `P0` and `RST` for manual flashing as described below. [Nucleo-32 user manual](https://www.st.com/resource/en/user_manual/dm00231744-stm32-nucleo32-boards-mb1180-stmicroelectronics.pdf) · [WiFi ESP Click schematic](https://download.mikroe.com/documents/add-on-boards/click/wifi-esp/wifi-esp-click-schematic-v100.pdf)

To flash the Click, disconnect it from the STM32 and connect a 3.3 V USB-to-UART adapter to the Click's `TX`, `RX`, and `GND`. Cross TX and RX, leave the adapter's power pin open, and power the Click from a regulated 3.3 V source with a shared ground. Jumper `P0` to the adjacent `GND` and momentarily pull the Click's `RST` to ground, then release `RST`. Upload in Arduino IDE using **Generic ESP8266 Module**, 2 MB flash, DIO, and 115200 upload speed. After upload, remove the `P0` jumper and reset the Click again. [ESP8266 boot modes](https://docs.espressif.com/projects/esptool/en/latest/esp8266/advanced-topics/boot-mode-selection.html)

### Flash through the Nucleo USB port

With coil power disconnected, open [esp8266_flash_bridge.emProject](mcu/esp8266_flash_bridge.emProject) in SEGGER Embedded Studio. Build and download the bridge to the STM32 and leave it running. The bridge passes bytes in both directions between the onboard virtual COM port (USART2) and the Click (USART1) at 115200 baud, 8N1. The onboard COM port uses the default Nucleo solder bridges SB2 and SB3. [STM32 Nucleo-32 user manual](https://www.st.com/resource/en/user_manual/dm00231744-stm32-nucleo32-boards-mb1180-stmicroelectronics.pdf)

The Click can stay in the mikroBUS socket while the bridge is running. The bridge leaves `PA11` undriven and the Click pulls `EN` high. Set J2 to pins 1–2 (center pin to the end labeled `+3.3V`) and verify 3.3 V at the Click. The socket supplies UART and ground. If you use carrier `VIN` for socket power while the Nucleo is powered from USB, leave J4 (`MCU_+5V`) open. [E155 carrier schematic](https://hmc-e155.github.io/assets/doc/E155%20Development%20Board%20Schematic.pdf)

Ground `P0`, pulse the Click's `RST` low, and upload `MaglevWeb.ino` with the same Arduino settings above. In Arduino IDE, select the Nucleo's COM port and choose **no dtr** for the reset method if available. Close any serial monitor before uploading. [ESP8266 Arduino IDE options](https://arduino-esp8266.readthedocs.io/en/latest/ideoptions.html#reset-method)

Select **Generic ESP8266 Module** in Arduino IDE and use the Nucleo's USB connection. Open SEGGER's **Debug Terminal** while running the bridge's **Debug** configuration to see a startup message and byte counts for both UART directions. It reports UART errors and dropped bytes during gaps in traffic. The Nucleo COM port carries the raw upload data.

If the upload stops at `Connecting...`, open SW7 switches **1, 2, and 5** during flashing. These switches connect the FPGA to the Click's UART and enable lines through the carrier. If the error persists, select the **Boot Log** configuration of the same SEGGER project, download it, and let it run. Open the Nucleo COM port in Arduino Serial Monitor at **115200** and send `?`. The STM32 returns a confirmation. With the monitor still open, ground `P0` and briefly ground and release the Click's `RST`. The bridge reads the ESP8266 ROM log at 74880 baud and forwards it at 115200. [ESP8266 boot log](https://docs.espressif.com/projects/esptool/en/latest/esp8266/advanced-topics/boot-mode-selection.html#boot-log)

An ESP log starting with `boot mode:(1,` confirms UART download mode. A log starting with `boot mode:(3,` means the ESP booted from flash, so check that `P0` is near 0 V when releasing `RST`. If the STM32 confirmation is visible and the ESP prints nothing, check `RST`, `EN`, 3.3 V, and the Click TX connection to STM32 `PA10`. To upload after testing, load the bridge's **Release** or **Debug** configuration again, close Serial Monitor, and reset the Click with `P0` still grounded.

After upload, remove the `P0` jumper and reset the Click. Reflash [finalprojectsp.emProject](mcu/finalprojectsp.emProject) onto the STM32 with the new `PA12` chip-select wiring in place to restore FPGA reads and the 125000-baud web UART.

For FPGA readings in SEGGER's **Debug Terminal**, build and run **Debug** in `finalprojectsp.emProject`. It prints FPGA position, target, PWM duty, and SPI diagnostics over RTT about four times a second. The ESP8266 bridge's **Boot Log** configuration displays the decoded ESP boot text in SEGGER's **Debug Terminal** and also forwards the original boot text to the Nucleo COM port at **115200**.

