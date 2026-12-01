# Final Test 1 · Web-controlled levitation target

This folder contains the FPGA, STM32, and ESP8266 sources for a separate build. The FPGA uses the updated ADC sample pulse, position converter, and PID controller. The PID gains are `KP=2000`, `KI=100`, and `KD=14000`, with the derivative computed from position error. The automatic sweep runs from 240 to 325 counts. The first accepted web command switches to a manual target starting at the current setpoint, then moves one count at a time toward the request. The FPGA holds the last requested target when Wi-Fi disconnects. FPGA reset restores the sweep.

The page plots estimated position and active target together, with a separate PWM graph and 60-second CSV export. The target is a whole number from **240 to 325 in FPGA counts**. Calibrate against the physical gap before using millimetres. **Holding target** means the active controller setpoint has reached the requested count. Check the estimated-position trace to see how closely the magnet follows it.

## Connections

Keep the working ADC, PWM, FPGA reset, and **STM32 PB5 → FPGA P26** MOSI wiring. Move the FPGA chip-select connection to **STM32 PA12 → FPGA P20**. On the E155 v4 carrier, jumper **J6 pin 20 → J6 pin 40**, open **SW7 switch 5**, and remove any separate `PA11`–`P20` jumper. This leaves `PA11` available to the socketed Click's enable input. Keep SW7 switches 1 and 2 open to isolate UART from the FPGA. [E155 carrier schematic](https://hmc-e155.github.io/assets/doc/E155%20Development%20Board%20Schematic.pdf)

| Signal | From | To |
|---|---|---|
| SPI clock | STM32 PB3 | FPGA P21 |
| SPI select | STM32 PA12 | FPGA P20 |
| SPI MISO | FPGA P12 | STM32 PB4 |
| SPI MOSI | STM32 PB5 | FPGA P26 |
| UART to ESP | STM32 PA9 | ESP8266 RX |
| UART from ESP | ESP8266 TX | STM32 PA10 |

FPGA PWM is on **P48** and active-low reset is on **P43**. UART is 125000 baud, 8N1. Keep the ESP8266 powered from its usual 3.3 V supply.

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

## Build and bring up

1. With coil power disconnected, build the copied FPGA sources using `fpga/build.ps1` with OSS CAD Suite on PATH. It targets UPduino v3.1, iCE40UP5K-SG48, and builds `fpga/build/top.bin`. In your existing FPGA project, keep the oscillator configuration and import the copied sources and `pins.pcf`. Use the active source list from the build script. The older SPI transmitters are included as reference sources.
2. Open the copied `web_monitor/esp8266/MaglevWeb/MaglevWeb.ino` in Arduino IDE and upload with the ESP8266 board package. Follow the manual boot steps above for a WiFi ESP Click. `web_server.cpp` contains the access-point name and password. Set a lab-specific password before running the command interface.
3. Open `mcu/finalprojectsp.emProject` **inside this folder** in SEGGER and build/download it to the STM32. This replaces the temporary USB flashing bridge if you used it in step 2.
4. Join **MicroPEs-FinalTest1** (initial password **MicroPEs155**), then open **[http://192.168.4.1/](http://192.168.4.1/)**. Flash the three copied builds together so FPGA SPI framing and dashboard limits match.
5. With power still off to the coil, check that SPI has **112 clocks** per PA12 pulse and that the active-target trace sweeps. Send 286 and confirm the goal becomes 286 while the active target ramps. Reset the FPGA to start in sweep mode again before the powered test. Verify that the control trace tracks the chosen target during the bench test.

## Link and checks

SPI remains mode 0, MSB first, and nominally 125 kHz. STM32 DMA1 channels 2 and 3 exchange seven 16-bit words per CS assertion every 25 ms. The FPGA snapshots telemetry at CS assertion and commits a complete, valid command on CS release. The STM32 reads acknowledgment on a later transaction. DMA1 channel 4 transmits UART replies.

| Word | FPGA → STM32 | STM32 → FPGA for setpoint (all zero for polling) |
|---:|---|---|
| 0 | Header `0x4d31` | Command `0xa501` |
| 1 | Last completed position estimate | Nonzero command ID |
| 2 | Active target | Requested target in counts |
| 3 | Requested goal | Bitwise complement of word 2 |
| 4 | Bits 0–7 duty, bit 8 position valid, bit 9 manual mode | Bitwise complement of word 1 |
| 5 | Last accepted command ID | Bitwise complement of word 0 |
| 6 | XOR of words 0–5 | Trailer `0xc35a` |

The MCU requires an FPGA acknowledgment matching both ID and requested goal. A timeout leaves the outcome unconfirmed. Check the displayed goal before sending another command. Polling never changes the setpoint. The ramp counter uses the same clock interval as the original sweep, about 32 ms at 48 MHz per count.

From this folder, run `node web_monitor/build_dashboard.mjs` to embed dashboard edits before rebuilding the ESP8266. The dashboard test runs with `node web_monitor/test_dashboard.mjs`. SEGGER protocol and simulated DMA checks use `mcu/maglev_web_tests.emProject` with the `Debug` and `Debug DMA` configurations.

## FPGA simulation

Run both self-checking SystemVerilog benches from `final_test1` with QuestaSim or ModelSim on PATH.

~~~text
vsim -c -do fpga/tests/run.do
~~~

| Bench | Checks |
|---|---|
| `tb_gap_link` | 125 kHz SPI framing, coherent telemetry during input changes, checksum, MISO release, rejected frames and repeated IDs, acknowledgment after CS rises, manual target endpoints, ramp timing, hold, and reset to sweep |
| `tb_pipelined_conversion` | Integer position result for all 4,096 ADC codes, valid-signal timing, restart during conversion, and latching the input across a conversion |

The batch run prints `PASS` for each bench and exits with a nonzero status on failure. To inspect waveforms after the batch run compiles the benches, open the QuestaSim transcript and run these commands from `final_test1`.

~~~tcl
cd fpga/build/sim
vsim -voptargs=+acc -onfinish stop work.tb_gap_link
add wave sim:/tb_gap_link/clk sim:/tb_gap_link/n_reset sim:/tb_gap_link/cs_n sim:/tb_gap_link/sck
add wave sim:/tb_gap_link/mosi sim:/tb_gap_link/miso sim:/tb_gap_link/position_valid
add wave -radix hex sim:/tb_gap_link/reply
add wave -radix unsigned sim:/tb_gap_link/setpoint sim:/tb_gap_link/dut/accepted_id
run -all
~~~

With Icarus Verilog on PATH, run these PowerShell commands from `final_test1`. Run each `vvp` command after its compile succeeds.

~~~powershell
New-Item -ItemType Directory -Force fpga/build/sim | Out-Null
iverilog -g2012 -s tb_gap_link -o fpga/build/sim/gap_link.vvp fpga/pwm_sweeper/gap_link.sv fpga/tests/tb_gap_link.sv
vvp fpga/build/sim/gap_link.vvp
iverilog -g2012 -s tb_pipelined_conversion -o fpga/build/sim/conversion.vvp fpga/pwm_sweeper/pipelined_conversion.sv fpga/tests/tb_pipelined_conversion.sv
vvp fpga/build/sim/conversion.vvp
~~~

The benches cover the FPGA data and setpoint logic in isolation. The powered bench procedure above checks the PID and the magnet's physical response. [E155 QuestaSim/ModelSim tutorial](https://hmc-e155.github.io/tutorials/tutorial-posts/modelsim-simulation-tutorial/#designing-a-good-testbench)

Board reference: [E155 v4 development board schematic](https://hmc-e155.github.io/assets/doc/E155%20Development%20Board%20Schematic.pdf).
