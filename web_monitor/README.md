# MicroPEs live PWM monitor

The ESP8266 hosts the dashboard on its Wi-Fi network. The STM32 reads the FPGA over SPI and answers UART requests for PWM telemetry. The browser plots 60 seconds of controller duty, shows the sample age, and exports the plotted points as CSV. The page loads from ESP flash even if the STM32 is disconnected.

## Flash the ESP8266

1. In Arduino IDE, add `https://arduino.esp8266.com/stable/package_esp8266com_index.json` under **Preferences → Additional Boards Manager URLs**. Install **esp8266 by ESP8266 Community**, version **3.1.2**, in Boards Manager.
2. Open [`MaglevWeb.ino`](esp8266/MaglevWeb/MaglevWeb.ino). For a MikroE WiFi ESP Click marked ESP-WROOM-02, select **Generic ESP8266 Module**, **2 MB flash**, **DIO** flash mode, and **115200** upload speed. For another ESP8266 dev board, select its matching board profile and follow its upload procedure. Use the serial port for the ESP or its adapter. Upload speed is separate from the runtime UART rate.
3. For the MikroE WiFi ESP Click, remove it from the carrier while programming so the STM32 and programmer do not drive the same input. Power it at 3.3 V and connect a **3.3 V USB-to-UART adapter** with adapter TX to ESP RX, adapter RX to ESP TX, and grounds joined. Short **HD1 pins 5 and 6** (GPIO0 and GND) and reset or power-cycle the ESP to enter download mode. Upload the sketch, remove the short, then reset or power-cycle again to run the sketch. Disconnect the adapter before reconnecting the Click to the STM32.

The dashboard header is included with the sketch. After editing `web_monitor/dashboard.html`, run `node web_monitor/build_dashboard.mjs` from the repository root to regenerate it.

## Wire the boards

Power down before moving wires. Use **125000 baud, 8 data bits, no parity, 1 stop bit**. Keep serial debug output off the ESP UART.

| STM32 / supply | ESP8266 endpoint | Purpose |
|---|---|---|
| **PA9 / D1, USART1 TX** | **RX / RXD / GPIO3** | Measurements and PID replies |
| **PA10 / D0, USART1 RX** | **TX / TXD / GPIO1** | Telemetry queries and PID commands |
| Regulated **3.3 V** | **3V3 / VCC** | Power |
| **GND** | **GND** | Common logic reference |

For the MikroE Click, plug it into the carrier's mikroBUS socket if the carrier provides the power and UART connections. With power off, check continuity from PA9 to ESP RX and from ESP TX to PA10. The table uses the UART signal directions of the ESP module itself. For a separate module supply, use a regulated 3.3 V supply rated for at least 500 mA and join the grounds. Keep 5 V and the 12 V coil rail away from ESP power and UART pins.

Keep the existing ADC and PWM wiring and the three SPI connections below. Leave unused MCU–FPGA bridges open, particularly bridges involving PA9 or PA10.

| SPI signal | STM32 | FPGA silicon pad |
|---|---|---|
| Clock | PB3 | P21 |
| Chip select | PA11 | P20 |
| FPGA data to MCU | PB4 | P12 |

## Run it

1. Start with coil power disconnected and the working FPGA sensing bitstream loaded. Build and download [`mcu/finalprojectsp.emProject`](../mcu/finalprojectsp.emProject) in SEGGER. The [`maglev_web.emProject`](../mcu/maglev_web.emProject) project also builds the same [`main.c`](../mcu/src/main.c).
2. Join **`MicroPEs-Maglev`** using **`MicroPEs155`**. The network name and password are in `esp8266/MaglevWeb/web_server.cpp`.
3. Open **http://192.168.4.1/**. Compare the PWM count on the page with `fpga_word` in the debugger. If the dashboard reports a UART timeout, check that the updated STM32 application is running and verify TX, RX, and ground.

Opening **http://192.168.4.1/api/status** directly requests a fresh telemetry snapshot as JSON. For an offline preview, open the local `dashboard.html` with `?demo=1` appended to its URL. The page labels demo data as simulated.

## STM32 DMA

The full [finalprojectsp.emProject](../mcu/finalprojectsp.emProject) application builds [main.c](../mcu/src/main.c) with SPI and USART TX DMA. For the standalone polling bench program, open [maglev_spi_nov18.emProject](../mcu/maglev_spi_nov18.emProject) to build [main_nov18.c](../mcu/src/main_nov18.c).

The STM32 samples at 40 Hz over 125 kHz, mode-0 SPI. DMA1 channel 3 sends a zero halfword to generate the 16 clocks. Channel 2 copies the response into RAM. The STM32 releases PA11 once both channels complete and SPI finishes. DMA1 channel 4 sends the UART reply to the ESP8266, while a USART1 interrupt receives short requests. The browser asks for a new sample 100 ms after the previous response.

For Watch or JS Scope, `fpga_word` is the last received word, `fpga_average` averages the last ten accepted duty counts, and `read_count` counts completed reads. The high byte should be zero. Words with a nonzero high byte increment `rejected_count` and invalidate the display until a valid word arrives. A timeout increments `spi_failures`. Set `PRINT_TO_SEGGER` to 1 in `main.c` for optional RTT output.

For the bench check, verify that each PA11 low pulse encloses 16 clocks and that `spi_failures` and `rejected_count` stay at zero. Compare the displayed duty with a scope on FPGA PWM pad **48** for the current bitstream.

## What the FPGA exports

[top.sv](../fpga/pwm_sweeper/top.sv) passes the PID's 8-bit PWM duty to the 16-bit SPI transmitter. The duty percentage is 100 × duty / 256, based on the PWM counter. The displayed Kp, Ki, and Kd are the integer defaults in [pipelined_pid_controller.sv](../fpga/pwm_sweeper/pipelined_pid_controller.sv). The link provides no live gain readback or write channel.

The [proposal's](../docs/proposal.md) position graph, commanded gap changes, coil current, controller faults, and gain tuning need additional FPGA or sensor interfaces. The position estimate and swept setpoint remain inside the FPGA. PWM duty alone cannot identify either value or measured coil current. The dashboard reports SPI and UART errors separately from controller faults.

## HTTP and UART

| Browser request | Example UART message | Response |
|---|---|---|
| `GET /` | — | Dashboard HTML from ESP flash |
| `GET /api/status` | `@M1 42 GET\n` | PWM telemetry and source gain defaults as JSON |
| `POST /api/pid` | None | HTTP 403, FPGA gains are fixed in RTL |

The STM32 echoes the request ID and returns one JSON line with schema `pwm-duty-v1`. The ESP waits up to 180 ms and accepts replies with the current ID. Flash the matching versions of both firmwares so the dashboard reads the correct schema.

## Verification

STM32 Debug and Release builds passed in SEGGER Embedded Studio 8.30a. The ARM simulator checks exercise SPI DMA and USART TX DMA using simulated registers. The Node tests check the displayed gain defaults against the FPGA source and verify parsing and plotting. The ESP8266 toolchain and board are needed to verify the Arduino target build and physical link.

```powershell
node web_monitor/build_dashboard.mjs --check
node web_monitor/test_dashboard.mjs
$ses = 'C:/Program Files/SEGGER/SEGGER Embedded Studio 8.30a/bin'
& "$ses/emBuild.exe" -config Debug mcu/finalprojectsp.emProject
& "$ses/emBuild.exe" -config Release mcu/finalprojectsp.emProject
& "$ses/emBuild.exe" -config Debug mcu/maglev_web_tests.emProject
& "$ses/emSim.exe" mcu/Output/Debug/Exe/maglev_web_tests.elf -end maglev_tests_pass -max 20000000
& "$ses/emBuild.exe" -config Debug mcu/maglev_spi_nov18.emProject
& "$ses/emBuild.exe" -config 'Debug DMA' mcu/maglev_web_tests.emProject
& "$ses/emSim.exe" 'mcu/Output/Debug DMA/Exe/maglev_web_tests.elf' -end maglev_tests_pass -max 20000000
```

Hardware references include the [E155 Lab 6 board information](https://hmc-e155.github.io/lab/lab6/), [E155 v4 carrier schematic](https://hmc-e155.github.io/assets/doc/E155%20Development%20Board%20Schematic.pdf), [MikroE WiFi ESP Click schematic](https://download.mikroe.com/documents/add-on-boards/click/wifi-esp/wifi-esp-click-schematic-v100.pdf), and [ESP8266 Arduino board guide](https://arduino-esp8266.readthedocs.io/en/3.1.2/boards.html).
