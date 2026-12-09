# ENGR 155 final portfolio material map

The team confirms a working levitator and a website that passes all website specifications. The [final report](../final-report.qmd) consolidates the completed project's operation and outcome. The [E155 final portfolio rubric](https://hmc-e155.github.io/project/specs/project-final-report-specs.html) supplies the course's report requirements.

| Report material | Location | Evidence note |
|---|---|---|
| Abstract and system overview | [Final report](../final-report.qmd) | Final operating architecture |
| MCU overview | [MCU](../mcu.qmd) | SPI/UART DMA; three-byte position and 19-byte PID protocols |
| FPGA overview | [FPGA](../fpga.qmd) | Acquisition, conversion, PID, PWM, saved link revision |
| New hardware | [Hardware](../hardware.qmd) | Sensing, ADC, power stage, stand, ESP32 |
| Component quantities, part numbers, prices | [Component inventory](../hardware/final-components.csv) | Known parts listed; exact final prices and some ordering codes not supplied |
| Results | [Results](../results.qmd) | Team's final acceptance and source-derived parameters |
| Team biographies and personal links | [About](../about.qmd) | Stephen and Ben |
| References and acknowledgements | [References](../references.qmd) / [AI Use](../ai.qmd) | Sources and assistance |
| Software and HDL | [Repository](https://github.com/ENGR155/macroprocessors) / [Documentation](../documentation.qmd) | Current matching set: pwm_sweeper2 plus final_test1 STM32/ESP32 |
| Block diagrams | [Drawing set](../drawings.qmd) | System view and two RTL views with directions, clocks, protocols, and bus widths |
| Schematics | [Report figures](../final-report.qmd#electrical-schematics) / [Current drawing set](../drawings.qmd) | Three native KiCad sheets with pin names/numbers and confirmed gate-drive values |
| Demonstration video | [Team video](https://photos.app.goo.gl/ZrwjrXndgtsAcPfx5) | Supplied project demonstration; latest runtime-PID bench acceptance is separate |
| Final assembly photos | Not supplied for this revision | CAD views are not final photographs |

The position website acceptance is the team's baseline outcome report. Runtime PID tuning now addresses the gain-update specification; the latest software and routed FPGA checks are recorded separately from a powered tuning test. A verified source archive, bitstream, manifest, and demonstration-video link are available from [Documentation](../documentation.qmd). Exact prices, final assembly photographs, and quantitative physical measurements remain unspecified.

Original [proposal](proposal.qmd), [midpoint](../progress.qmd), and [checkoff record](checkoff.qmd) remain accessible. The earlier six-week plan and MCU-position/FPGA-current architecture have been superseded by the final FPGA feedback loop and STM32/ESP32 bridge.
