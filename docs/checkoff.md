# Final specification and evidence record

The team previously confirmed working physical levitation and a passing position dashboard. The latest source revision adds runtime PID tuning to address the proposal's web gain-update requirement. See the [final report](../final-report.qmd), [web interface](../web.qmd), and [results](../results.qmd).

## Current interface

| Item | Current implementation | Evidence |
|---|---|---|
| Physical levitation | Working baseline | Team's earlier hardware confirmation and demonstration video |
| Position target | 240-325 internal counts | Dashboard and target API |
| Live plots | Position, target, PWM; 30 Hz request target | Dashboard source and scheduling regressions |
| CSV | Rolling 60-second export | Dashboard regression |
| PID readback | Actual FPGA Kp/Ki/Kd and applied ID | Extended SPI response and MCU validation |
| PID update | All three gains, 0-32767, applied at an idle boundary | FPGA/MCU protocol checks and dashboard POST tests |
| Local operation | ESP32 access point; runtime UART at 500000 baud | Current source configuration |
| Latest powered PID demonstration | Not established by recorded software checks | Requires matching FPGA/MCU/ESP32 bench confirmation |

The current matching source set is `fpga/pwm_sweeper2` plus `final_test1/mcu` and the ESP32 sketch. Ordinary position packets remain 24 bits with software-estimated targets. Gain transactions are 152 bits with checksum and validated acknowledgment. The older 112-bit `gap_link` is historical, not the current target.

## Original proposal comparison

| ID | Original commitment | Current treatment |
|---|---|---|
| P1 | 10 g; five web-commanded 20-10-20 mm round trips without contact | Working baseline confirmed; final measured mass, gaps, and round-trip record not supplied |
| E1 | Five round trips within +/-5 mm of each endpoint | No independent endpoint dataset supplied |
| P2 | Requested/estimated gap, current, fault state with no visible latency | Current plots use position counts, targets, PWM, and communication status; no measured current channel or numerical latency dataset supplied |
| P3 | Web updates to position PI constants | Implemented as runtime Kp/Ki/Kd updates, FPGA readback, and matching-ID confirmation; powered tuning acceptance remains separate |
| E2 | Visibly noticeable web-controlled movement | Baseline working project and demonstration available; no calibrated displacement record supplied |

The original proposal is preserved. This update corrects the previous statement that PID controls were deliberately omitted from the final scope. Source and timing checks establish the new feature's implementation without assigning unmeasured physical performance.
