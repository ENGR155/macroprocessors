# Hall-sensed magnetic levitation - ENGR 155

## Final project

The team confirmed working physical levitation and the position dashboard. The latest revision adds runtime PID tuning with actual FPGA readback, 30 Hz browser scheduling, and 500000-baud UART. The ESP32 interface retains 240-325-count targets, position/target/PWM plots, communication status, and CSV export. Start with the [final report](final-report.qmd), [results](results.qmd), [documentation](documentation.qmd), and [runtime setup](final_test1/README.md). [Demonstration video](https://photos.app.goo.gl/ZrwjrXndgtsAcPfx5).

Use **fpga/pwm_sweeper2** with **final_test1/mcu** and the **ESP32 sketch** for PID tuning. The matching design retains ordinary 24-bit position packets and adds validated 152-bit PID packets. Defaults are 1800 / 1000 / 15000. The earlier `final_test1/fpga/pwm_sweeper` 112-bit interface is historical. The [variant guide](fpga/pwm_sweeper2/README.md) records the passing 51.58 MHz Jacquard build against the unchanged 48 MHz target and links its source/bitstream verification.

## Final repository map

| Location | Contents |
|---|---|
| `final_test1/mcu` | Final STM32 DMA bridge and SEGGER project |
| `fpga/pwm_sweeper2` | Current runtime-PID FPGA, timing correction, and verification |
| `fpga/pwm_sweeper`, `final_test1/workingcopy` | Preserved original controller and pre-PID software baseline |
| `final_test1/web_monitor/esp32/MaglevWebESP32` | Final ESP32 sketch and server |
| `final_test1/web_monitor/dashboard.html` | Shared dashboard source |
| `final-report.qmd`, `*.qmd`, `docs` | Quarto report and engineering history |
| `hardware/final-components.csv` | Final known components, with unknown prices identified |

Run `quarto render`, then `node tools/check-site.mjs` to build and validate the report site. See [website maintenance](WEBSITE.md). Local rendering does not publish.

## Historical repository notes — November 30 and earlier

The remaining notes describe earlier code, interfaces, and test status. The final report and final workspace notes above supersede their references to the current build.

[Demonstration Video](https://photos.app.goo.gl/ZrwjrXndgtsAcPfx5)

**Report update - November 30, 2026:** The team reports stable levitation with FPGA ADC acquisition, pipelined position conversion, and pipelined PID. The current top sweeps a position target from 260 to 312 internal counts and drives PWM on pad 48. The STM32 DMA application and ESP8266 dashboard monitor the PID's duty output. See [latest updates](updates.qmd), [current design](design.qmd), [FPGA](fpga.qmd), [MCU](mcu.qmd), and [results](results.qmd). The [November 15 report](progress.qmd) and the older application below remain historical records.

**Live duty monitor.** [mcu/finalprojectsp.emProject](mcu/finalprojectsp.emProject) builds [mcu/src/main.c](mcu/src/main.c) with SPI RX/TX DMA and USART TX DMA. The ESP8266 serves duty counts/percentage, a plot, CSV export, and communication status. Position, setpoint, coil current, and controller faults are not exported; gains are fixed RTL coefficients, and web gain writes are disabled. See the [website monitor guide](web.qmd) and [detailed setup](web_monitor/README.md). The physical ESP/STM32 link still needs confirmation. `main_nov18.c` remains the standalone polling experiment.

## Earlier application implementation

Earlier shared-control option 2, for one overhead electromagnet and a suspended permanent magnet with ballast, using the **STM32L432KC + UPduino v3.1** course boards. The browser changes a downward gap setpoint; the MCU estimates gap and runs a 1 kHz position controller; the MCU samples current and one or two Hall channels at 5 kHz with SPI DMA; the FPGA runs a 5 kHz current PI loop, generates 20 kHz PWM, and supervises output independently. The original Word proposal is absent from this checkout; see the [available proposal record](docs/proposal.qmd).

**Status, 2026-10-26:** software/HDL implementation and bench plan; no hardware has been selected, assembled, or tested. Default builds cannot energize the coil. Example limits, geometry, calibration, and gains require measurements. See [verification](docs/verification.md) for executed checks and remaining validation.

The revised design uses one shared 1 MHz MCU SPI bus with separate ADC/FPGA chip selects, 8-byte measured/requested-current packets, a 50 ms FPGA watchdog, and a 10 mm gap ceiling. Read [the updated design](docs/design.md) and [wire contract](docs/protocol.md) before building; both devices must be rebuilt together.

## Earlier application bring-up

These steps describe the older `firmware/` and `fpga/rtl/` application. For the working controller and current monitor, start with [latest updates](updates.qmd), [FPGA](fpga.qmd), and [web setup](web.qmd).

1. Read [design and timing](docs/design.md), then [hardware and wiring](docs/hardware.md).
2. Choose and characterize the object/coil/sensors using [bring-up](docs/bringup.md). Hall observability is the first experiment.
3. Follow [build and programming](docs/build.md). The existing course ESP8266 firmware is used unchanged.
4. Use [calibration](docs/calibration.md), then tune the inner loop before the outer loop.
5. Track deliverables with [course requirements](docs/course.md), [proposal](docs/proposal.md), and [checkoff](docs/checkoff.md).

## Repository map

| Location | Contents |
|---|---|
| `fpga/pwm_sweeper` | Current ADC interface, pipelined conversion/PID, setpoint sweep, duty transmitter, PWM, and constraints |
| `mcu/src/main.c`, `mcu/finalprojectsp.emProject` | Current STM32 DMA duty-telemetry application |
| `mcu/src/main_nov18.c`, `mcu/maglev_spi_nov18.emProject` | Separate standalone polling experiment |
| `web_monitor` | ESP8266 server/dashboard, setup guide, and monitor test sources |
| `firmware/src` | CMSIS board driver, main scheduler, height controller, packet codec, embedded HTML |
| `firmware/include/config.h`, `firmware/src/config.c` | Measured scaling, local Hall model, controller gains, current/gap bounds |
| `fpga/rtl` | 8-byte SPI command receiver, fixed-point PI, PWM/fault supervisor, oscillator wrapper |
| `fpga/constraints/upduino.pcf` | Proposed pad assignment for explicit jumpers |
| `fpga/tb`, `tests` | Shared-bus integration/PI testbenches and host-side C/Python tests |
| `tools/calibrate.py` | Offline Hall calibration with independent holdout validation |
| `hardware/bom.csv`, `hardware/netlist.md` | Candidate parts, budget allowances, circuit connectivity |
| `docs` | Implementation, experiments, schedule, and course deliverables |
| `*.qmd`, `_quarto.yml`, `assets` | Quarto project website, theme settings, and navigation |
| `data/results` | Measurement log schema; no fabricated measurements |

The report site can be rendered with `quarto render` and checked with `node tools/check-site.mjs`. See [website editing and preview](WEBSITE.md) for the page map and workflow. The `gh-pages` branch contains a prior website build; a local render does not publish changes. CAD illustrations and historical schematics are included. The demonstration video is linked above; final assembly photos and calibrated traces remain separate supporting material.

Codex state, `AGENTS.md`, scratch folders, build outputs, and local environment files are ignored. Firmware, HDL, documentation, and tests remain trackable. See [references](docs/references.md) for course and manufacturer sources.
