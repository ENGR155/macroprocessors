# Final Test 1 - ESP32 web-controlled levitation target

## Final project status

The team confirms that the physical levitator works and the website passes all website specifications for the original position dashboard. The dashboard now also supports runtime PID tuning with the new FPGA variant described below. See the [final report](../final-report.qmd).

**Current FPGA selection:** use [`../fpga/pwm_sweeper2`](../fpga/pwm_sweeper2/README.md) for website PID tuning. It is based on the actual working `../fpga/pwm_sweeper` source, which is preserved unchanged. Ordinary target transfers retain the working 24-bit layout and software-estimate target fields. New 19-byte SPI packets add validated PID write/readback without changing clock speed or PID cadence. PID status comes from actual FPGA gain registers; there is no MCU `pid_defaults` field. The older `final_test1/fpga/pwm_sweeper` seven-word design and historical records below are not the build target for this feature.

## Millimeter slider and wave motion

The dashboard uses a **10.0-20.0 mm slider in 0.1 mm steps**, with the same scale on position/target cards, plots, wave endpoints, and CSV columns. Choose a target and press **Set and hold**.

The current scale keeps only what the previous website labeled **10.5-12.6 mm** and relabels those endpoints **10-20 mm**. Applying the previous conversion gives rounded wire endpoints **217 and 427 counts**. Display conversion is `mm = 10 + (count - 217) / 21`; commands use `count = round(217 + (mm - 10) * 21)`. Both ESP target routes reject commands outside 217-427 counts. All position/wave sliders stay within 10-20 mm, and the position plot keeps that axis. Measurements outside the window display **Outside range** and leave a gap in the trace; CSV retains their raw counts and leaves the scaled mm columns blank.

Reupload the ESP32 sketch for this endpoint correction. The previously updated STM32 accepts the entire restricted window and needs no further change. FPGA source and clocks are unchanged.

**Triangle**, **Square**, and **Sine** motion have lower/upper position sliders and a **4-60 second period**. Press **Start wave** to run; **Stop and hold** stops future commands and retains the last requested goal. Settings changes, a hidden/closed page, rejected commands, or a lost connection stop the browser's wave generator. Return to the page and press Start to resume. Square-wave requests still pass through the normal 19-count-per-25-ms STM32 ramp. Wave targets use the existing serialized request loop, at most 10 updates/s; telemetry keeps its 30 Hz polling schedule. PID application is disabled during a wave. Sine motion starts at the lower endpoint and smoothly returns there once per period. Adding Sine requires only rebuilding/uploading the ESP32 sketch; STM32 and FPGA code are unchanged.

The STM32 now returns `result:"queued"` immediately after validating a target, then continues its bounded ramp while answering telemetry and subsequent target requests. `setpoint_confirmed` remains false because the ordinary FPGA packet does not echo the setpoint. The dashboard checks the STM32's advertised limits and disables the new target controls until matching firmware is loaded.

For the initial wider-command-range update, rebuild/download **`mcu/finalprojectsp.emProject`** and rebuild/upload **`web_monitor/esp32/MaglevWebESP32/MaglevWebESP32.ino`**. The later 10-20 mm display-scale correction requires only the ESP32 upload if that STM32 update is already installed. The adjacent `web_server.cpp` and generated `dashboard.h` are part of the sketch. No FPGA rebuild is needed. `workingcopy`, both FPGA source folders, clocks, PID arithmetic, SPI wiring, and UART baud are unchanged. The display uses the requested 10-20 mm scale; physical calibration and stable levitation across the full span can be checked on the bench.

Validation: dashboard behavior, conversion/quantization, API limits, waveform endpoints, stop/disconnect/visibility behavior, CSV, PID regressions, embedded-header freshness, and the 30 Hz request scheduler passed. Both STM32 Debug projects built, and the PID/target simulator passed **156 assertions**. A browser preview confirmed the slider/readouts/wave layout and had no JavaScript errors. ESP32 compilation was attempted with installed core 4.0.0 and remains blocked by Windows's **Illegal System DLL Relocation** error launching its compiler. No board was flashed for this change.

## Runtime PID tuning

The pre-PID MCU, webserver/dashboard, and actual original FPGA source are preserved in [`workingcopy`](workingcopy/README.md). Its STM32 project builds independently. The runtime-PID FPGA has also received a startup fix: gains are initialized to 1800 / 1000 / 15000 during FPGA configuration, even without an external reset pulse. Rebuild `../fpga/pwm_sweeper2` and refresh the website for that correction; no new MCU/ESP32 firmware change is required.

For the Jacquard `46.62 MHz achieved, 48 MHz required` failure, use the latest `../fpga/pwm_sweeper2/build/pwm_sweeper2-timing-fix-jacquard.zip`. That revision prepares the ADC bit address during SPI-low and uses parallel quotient-decision comparisons. Both ADC sampling and position-conversion results/latency were proved equivalent to the original; the clock target stays 48 MHz. The supplied local build reports 50.78 MHz maximum frequency. Only the FPGA needs updating for this timing correction.

Flash `../fpga/pwm_sweeper2`, rebuild/download `mcu/finalprojectsp.emProject`, and rebuild/upload the ESP32 sketch. The new FPGA defaults are **Kp 1800, Ki 1000, Kd 15000**, copied from the working source. The dashboard fills its gain fields from readback, validates integer values from 0 to 32767, and applies all three only when **Apply PID gains** is pressed. Success requires a matching FPGA request ID and matching readback values; failed or stale readback disables editing. Inputs retain edits while live plots continue at the existing 30 Hz polling target.

The gain query runs between normal 25 ms position polls. UART stays 500000 baud, SPI stays 125 kHz, PA11 remains chip select, and the FPGA oscillator/ADC/PWM/PID schedules stay unchanged. The FPGA changes gains between calculations and retains its integral accumulator. Reset restores its compiled defaults. See the [variant README](../fpga/pwm_sweeper2/README.md) for build, test, wire protocol, and loading instructions.

## Development setup and earlier verification record

This folder contains the copied FPGA and STM32 runtime plus the ESP32 web monitor. The ESP8266 implementation remains in `web_monitor/esp8266/MaglevWeb/` for reference. All commands below run from **this `final_test1` folder**.

The FPGA PID gains remain `KP=2000`, `KI=100`, `KD=14000`, with derivative from position error. Reset starts the automatic 240-325-count sweep. The first accepted web command selects a manual goal; the active target ramps one count at a time toward it. Wi-Fi loss leaves the FPGA holding its last goal. The dashboard plots estimated position, active target, and PWM duty, and exports the last 60 seconds as CSV. Targets are **integer FPGA counts, 240-325**, not calibrated millimetres. **Holding target** describes the controller setpoint; use the position trace to assess the magnet itself.

The historical dashboard omitted PID controls. The current dashboard uses the new readback and `/api/pid` route above; older firmware can still supply position data, but gain editing stays disabled without matching readback.

## 30 Hz ESP32 dashboard update

The dashboard now targets 30 requests per second, counting the HTTP/UART response time inside each 33.3 ms interval. Only one request runs at a time; slow replies reduce the achieved rate without building a request backlog. Failed requests retry after 500 ms. Wi-Fi latency and target commands can temporarily lower the update rate.

The ESP32 runtime UART1 and STM32 USART1 now both use **500000 baud, 8N1**. Rebuild and upload `web_monitor/esp32/MaglevWebESP32/MaglevWebESP32.ino` and rebuild/download `mcu/finalprojectsp.emProject` together. An old/new firmware pair has mismatched baud rates and will time out. ESP32 USB upload and Serial Monitor remain **115200 baud**. Existing runtime wiring stays the same. STM32 FPGA sampling remains **25 ms (40 Hz)**; this update does not require an FPGA build or flash.

Regenerate the embedded dashboard with `node web_monitor/build_dashboard.mjs`, then run `node web_monitor/test_update_rate.mjs` and `node web_monitor/build_dashboard.mjs --check`. The generator updates both embedded page copies; the legacy ESP8266 server remains a **125000-baud reference** and does not match the new STM32 baud rate without a separate change.

To check the achieved rate on hardware, open browser developer tools on the dashboard and inspect consecutive `/api/status` requests in Network. Aim for roughly 33 ms between request starts with advancing telemetry `seq` values; repeated `seq` values do not add graph points. Keep one dashboard client open when measuring. These settings target 30 Hz; the physical Wi-Fi/UART rate still needs a bench check.

Verification for this update: the STM32 Debug rebuild, embedded-header freshness check, and `test_update_rate.mjs` passed. Dashboard behavior regressions also passed with the pre-existing firmware PID-field assertion excluded in memory; the unmodified full test suite still fails that assertion because the current STM32 source sends that field. The older protocol simulator expects a different SPI frame from the current source and was not used to validate this UART-only change. ESP32 compilation with the installed 4.0.0 core was attempted, but Windows could not launch `xtensa-esp32-elf-g++.exe` due to an Illegal System DLL Relocation error. No boards were flashed and no physical 30 Hz rate has been measured here.

## Identify the pictured board

The supplied front photo shows a **30-pin classic ESP32 DevKit-style USB-C board**, a **WCH CH340C USB-to-UART bridge**, EN and BOOT buttons, and exposed header labels **D16** and **D17**. The module shield says ESP-32 / WiFi+BT SoC Inside / ISM2.4G 802.11 b/g/n. This identifies the board family and USB bridge sufficiently to use the generic **ESP32 Dev Module** target; it does not establish the board manufacturer or an exact WROOM module revision.

This port uses **GPIO16 (D16) for ESP RX** and **GPIO17 (D17) for ESP TX**. With the antenna at the top and USB-C at the bottom as in the photo, both are on the right header: D17 immediately above D16, between D5 and D4. Follow the printed labels. **RX0/TX0 are USB programming/diagnostic pins; leave them out of the STM32 connection.**

These defaults are for the pictured classic ESP32 without PSRAM. Do not reuse them blindly on another board: ESP32-WROVER reserves GPIO16/17 for PSRAM, and S2/S3/C3 and other families require their own verified pinout and board setting. The sketch rejects non-classic ESP32 targets at compile time. The uploader should identify a classic ESP32 chip; if it identifies another family, stop and check the exact module before wiring.

## Flash directly over USB-C (primary workflow)

1. **Disconnect coil power and leave the STM32 UART wires disconnected.** Connect the ESP32 directly to the Windows PC with a USB-C **data** cable. The onboard CH340C handles programming; no external UART adapter or Nucleo flashing bridge is needed.
2. In Arduino IDE Preferences, add Espressif's stable Boards Manager URL: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`. Install **esp32 by Espressif Systems**, version **3.3.0**, in Boards Manager. This is the pinned verification target, not a claim that the current restricted environment compiled it.
3. Open `web_monitor/esp32/MaglevWebESP32/MaglevWebESP32.ino`. Arduino also compiles the adjacent `web_server.cpp`. Use these Tools options for the pictured classic board:

   | Setting | Value |
   |---|---|
   | Board | **ESP32 Dev Module** (`esp32:esp32:esp32`) |
   | Upload speed | **115200** |
   | CPU frequency | **240 MHz (WiFi/BT)** |
   | Flash frequency / mode | **40 MHz / DIO** |
   | Flash size | **4 MB (32 Mb)**, confirm against uploader/board specification |
   | Partition scheme | **Default 4MB with spiffs (1.2MB APP/1.5MB SPIFFS)** |
   | PSRAM | **Disabled** |
   | Core debug level | **None** |
   | Serial Monitor | **115200 baud** (USB diagnostics) |

4. Identify **the ESP32's own COM port**: open Windows Device Manager > Ports (COM & LPT), unplug/replug only the ESP32, and select the port that disappears/reappears, normally `USB-SERIAL CH340 (COMx)`. Its hardware ID is commonly `VID_1A86&PID_7523`. If no port appears, try a known data cable/USB port and install the CH340 driver from [WCH](https://www.wch-ic.com/downloads/CH341SER_EXE.html). A driver name or COM number alone does not identify the ESP32 module variant.
5. Close serial monitors, click **Verify**, then **Upload**. Keep the STM32 wires disconnected for this first upload. The Nucleo bridge and **COM3 belonged to the old ESP8266 attempt**; do not use them to program the ESP32. Leave `finalprojectsp` as the Nucleo runtime.
6. If automatic upload stays at `Connecting...`, use the pictured buttons: hold **BOOT**, press and release **EN** while BOOT stays held, start/retry Upload, and release BOOT once chip detection or writing begins. If already at `Connecting...`, hold BOOT and tap EN, then release BOOT when writing begins. After completion, release BOOT and tap EN to boot normally. No Click P0 jumper is involved. If uploading is still unreliable, keep 115200 upload speed and check the data cable, CH340 port, and driver.
7. Open Serial Monitor at **115200** and tap EN. The sketch prints the chip family, ESP-IDF version, runtime UART settings, and dashboard address. USB uses UART0 through CH340C. The dedicated STM32 **HardwareSerial UART1** uses **500000 baud, 8N1**, explicitly mapped to RX16/TX17. USB log text never enters that UART.
8. Join **MicroPEs-FinalTest1**, initial password **MicroPEs155**, and open [http://192.168.4.1/](http://192.168.4.1/). Set a lab-specific password in `web_server.cpp` before operating the command interface. This is an access point; internet is not required. Keep the PC on this Wi-Fi even if Windows reports no internet.

Reference: [Espressif Arduino installation](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html), [UART API](https://docs.espressif.com/projects/arduino-esp32/en/latest/libraries/serial.html), [ESP32 boot-mode selection](https://docs.espressif.com/projects/esptool/en/latest/esp32/advanced-topics/boot-mode-selection.html), and [classic ESP32 GPIO16/17 restrictions](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html). The official DevKitC page documents the chip/module restrictions, not the exact USB-C clone shown here.

## Three-wire runtime connection

Wire with both boards unplugged and **coil power off**. Remove the old ESP8266 Click from the UART path. Power the **Nucleo from its own USB** and the **ESP32 from its own USB-C** connection. Use **3.3 V UART logic** and exactly these three inter-board wires:

| From | To |
|---|---|
| Nucleo **D1 (PA9, TX)** | ESP32 **D16 (GPIO16, RX)** |
| ESP32 **D17 (GPIO17, TX)** | Nucleo **D0 (PA10, RX)** |
| Nucleo **GND** | ESP32 **GND** |

Leave both boards' **3V3, VIN and 5V power headers unconnected to each other**. Do not put a 5 V signal or the old level divider in this 3.3 V UART path. Leave ESP32 RX0/TX0 free for USB diagnostics. If the Nucleo is still on the E155 carrier, keep SW7 switches 1 and 2 open to isolate the FPGA from the UART.

## Existing FPGA and STM32 setup

Keep the working ADC, PWM, FPGA reset, and **STM32 PB5 -> FPGA P26** MOSI wiring. Chip select remains **STM32 PA12 -> FPGA P20**. On the E155 v4 carrier, the existing **J6 pin 20 -> J6 pin 40** jumper, open **SW7 switch 5**, and removal of a separate PA11-P20 jumper remain applicable. The replacement ESP32 uses the three wires above, outside the Click socket.

| Signal | From | To |
|---|---|---|
| SPI clock | STM32 PB3 | FPGA P21 |
| SPI select | STM32 PA12 | FPGA P20 |
| SPI MISO | FPGA P12 | STM32 PB4 |
| SPI MOSI | STM32 PB5 | FPGA P26 |

FPGA PWM remains **P48**, active-low reset **P43**. Build the existing FPGA with `fpga/build.ps1` and OSS CAD Suite on PATH; it targets UPduino v3.1 / iCE40UP5K-SG48 and writes `fpga/build/top.bin`. In SEGGER, build/download **`mcu/finalprojectsp.emProject` inside this folder**, not `esp8266_flash_bridge.emProject`. Its Debug configuration prints position, target, PWM and SPI diagnostics over RTT about four times per second. The ESP32 port does not change the STM32 DMA, FPGA SPI framing, PID, sweep, or ramp timing.

## Bench checklist - keep coil power OFF throughout

1. **ESP32 alone:** leave all runtime wires disconnected, flash over its USB-C connection, and check the 115200-baud USB startup diagnostics. Join the AP and load the dashboard at `http://192.168.4.1/`. Also open `http://192.168.4.1/api/health`; expect HTTP 200 with `ok:true`, `uart_baud:500000`, uptime and AP IP. `/api/health` does not contact the STM32. Live telemetry is unavailable at this stage; `/api/status` should return HTTP 504 after the 360 ms UART reply window, with diagnostic counters. This is expected without the Nucleo.
2. **Prepare the Nucleo and FPGA:** with the coil supply disconnected, load `mcu/finalprojectsp.emProject` and the matching existing FPGA build. Power logic only. Unplug both development boards, make the three runtime connections above, then reconnect each board's own USB power. No 3V3/VIN/5V connection between boards.
3. **Check the runtime link:** `GET /api/status` should now return HTTP 200 with `schema:"maglev-gap-v1"`. Confirm `valid:true`, fresh `age_ms`, advancing `seq`, and `position_valid:true` before sending a target. The dashboard should show live position/target/PWM and the reset sweep. If valid telemetry is absent, inspect UART/SPI diagnostics and wiring before proceeding. PA12 should have **112 SPI clocks per assertion**. Do not energize the coil to troubleshoot communications.
4. **Request 286:** use the dashboard's **Set and hold** button. Expect **FPGA accepted 286 counts**, `result:"accepted"`, `target_goal:286`, and manual mode. The active-target trace should ramp toward 286, reach 286 and show **Holding target**. The position trace still reflects the actual sensor with coil power off; it is not expected to follow the target physically. Export CSV and confirm the target values are present.
5. **Check command guard and range:** the PowerShell examples below send a valid request, reject a missing command header (403), and reject out-of-range 326 (400). A timeout or `result:"unconfirmed"` is not an acknowledgment; inspect the reported goal before trying again. Reset the FPGA to restore sweep mode before any later powered test.

~~~powershell
Invoke-RestMethod http://192.168.4.1/api/health
Invoke-RestMethod http://192.168.4.1/api/status
Invoke-RestMethod -Method Post -Uri http://192.168.4.1/api/target -Headers @{"X-Maglev-Command"="1"} -ContentType "application/x-www-form-urlencoded" -Body "target=286"
# Expected HTTP 403 (no command header):
Invoke-WebRequest -Method Post -Uri http://192.168.4.1/api/target -Body "target=286"
# Expected HTTP 400 (out of range):
Invoke-WebRequest -Method Post -Uri http://192.168.4.1/api/target -Headers @{"X-Maglev-Command"="1"} -Body "target=326"
~~~

The available routes remain `GET /`, `GET /api/health`, `GET /api/status`, and `POST /api/target`. Target POSTs require `X-Maglev-Command: 1`. UART requests/replies retain `@M1 <requestId> ...`; each HTTP exchange accepts only matching request IDs and syntactically valid JSON objects within 360 ms. The existing timeout response reports rejected/mismatched/overflow frames and received-byte previews.

## Build and software checks

`dashboard.html` is the single dashboard source. Regenerate **both** sketches' embedded copies before compiling either sketch:

~~~powershell
node web_monitor/build_dashboard.mjs
node web_monitor/build_dashboard.mjs --check
node web_monitor/test_dashboard.mjs
~~~

For a reproducible full build with Arduino CLI on PATH (or use the bundled `arduino-cli.exe` inside Arduino IDE's `resources/app/lib/backend/resources` directory):

~~~powershell
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.0 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli compile --fqbn "esp32:esp32:esp32:UploadSpeed=115200,CPUFreq=240,FlashFreq=40,FlashMode=dio,FlashSize=4M,PartitionScheme=default,PSRAM=disabled,DebugLevel=none" web_monitor/esp32/MaglevWebESP32
~~~

**Verification status (2026-12-03, after removing PID telemetry):** dashboard freshness checks and Node regressions passed for both ports without PID fields, including acknowledgment and the 286 target plot data. The STM32 runtime Debug build passed, along with the protocol simulator (98 assertions) and simulated SPI/UART DMA checks (133 assertions). An ESP32 compile was attempted with the now-installed **Arduino-ESP32 4.0.0** and **ESP32 Dev Module** settings above, but this environment could not launch `xtensa-esp32-elf-g++.exe` because Windows reported **Illegal System DLL Relocation**. The ESP32 build remains **unverified here**; **3.3.0 remains the specified reproducible target**, and no ESP32 core version has been successfully built by this environment. Build/upload the updated sketch in Arduino IDE. These software checks do not replace the physical-board checklist.

`web_monitor/test_json_reply.cpp` also contains C++14 compile-time parser regressions. Compile once normally for ESP8266 and once with `-DMAGLEV_TEST_ESP32` for the ESP32 header. Both variants passed the clangd 14 C++14 frontend check here, using the installed toolchain's standard include directory; this checks the parser assertions, not ESP32 code generation or linking. SEGGER protocol/simulated-DMA checks remain in `mcu/maglev_web_tests.emProject`, configurations `Debug` and `Debug DMA`. USB upload/reset, Wi-Fi, electrical UART at 500000, STM32/FPGA acknowledgment and live hardware plots require the bench checklist. Physical levitation still requires a separate powered test after communications checks pass.

## Legacy ESP8266 reference

The old sketch and parser are preserved under `web_monitor/esp8266/MaglevWeb/`. [Legacy Click wiring and Nucleo bridge instructions](web_monitor/esp8266/README.md) are retained separately; they are not the ESP32 USB-C workflow.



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
