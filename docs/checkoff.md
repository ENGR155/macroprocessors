# Final specification and evidence record

The team confirms that the physical levitator works and **the website passes all website specifications**. This supersedes the November report's pending website integration status. See the [final report](../final-report.qmd) and [results](../results.qmd).

## Final interface and operating outcome

| Item | Outcome | Evidence |
|---|---|---|
| Physical levitation | Working | Team's final confirmation |
| Website specifications | All pass | Team's final acceptance confirmation |
| Position target entry | Implemented, 240–325 internal counts | Dashboard and target API |
| Live position, target, and PWM | Implemented | Dashboard traces and telemetry |
| CSV export | Implemented | Rolling 60-second data window |
| PID display and controls | Removed | Final dashboard requirement |
| Local Wi-Fi operation | Implemented | ESP32 access point and embedded page |

The local MCU reports estimated target values and does not receive a hardware acknowledgment. Its 24-bit protocol differs from the saved 112-bit FPGA link; the [source record](../final-report.qmd#source-reproducibility) explains this archive issue.

## Original proposal record

| ID | Original commitment | Final report treatment |
|---|---|---|
| P1 | 10 g moving mass; five webpage-commanded 20–10–20 mm round trips without contact | Working levitation confirmed; final mass, measured gaps, and round-trip record not supplied |
| E1 | Five round trips within ±5 mm of each requested endpoint | No independent endpoint measurements supplied |
| P2 | Requested/estimated gap, current, and fault state with no visible latency | Final interface plots position counts, target, and PWM with communication status; no measured current channel or numerical latency supplied |
| P3 | Webpage updates to position PI constants | Final dashboard deliberately omits PID display and controls |
| E2 | Visibly noticeable webpage-controlled motion across controllable range | Working project and final website confirmed; no range video or measured displacement supplied |

The original proposal is preserved rather than retroactively rewritten. Website acceptance applies to the completed interface described above. It is not a claim that removed proposal features or unspecified physical measurements were independently verified.

Further characterization can record calibrated distance, actual timing, hold duration, current, temperature, and shutdown behavior. No results for those quantities are fabricated in the final report.
