# Current specification and evidence record

Updated November 30, 2026. The team reports stable levitation with the pipelined FPGA PID controller. The listed proposal acceptance tests still need their specific measured evidence; a stable hold alone does not establish web-commanded motion, physical gap accuracy, or remote tuning.

| ID | Commitment | Evidence | Status |
|---|---|---|---|
| P1 | 10 g total moving mass; five webpage-commanded 20–10–20 mm round trips without contact | Mass measurement, ruler/camera, uninterrupted video | Not demonstrated |
| E1 | Five round trips reaching within ±5 mm of each requested gap | Independent endpoint gap readings | Not demonstrated |
| P2 | Real-time requested/estimated gap graph, current, and fault state; no visible latency | Webpage and physical motion shown together; measured latency | Duty-only dashboard implemented; required telemetry and physical link confirmation pending |
| P3 | Update position PI constants from the webpage | Accepted gains and coordinated application at update boundary | Current FPGA gains are fixed; web gain writes disabled |
| E2 | Visibly noticeable webpage-controlled movement across the controllable range | Motion demonstration | Not demonstrated |

Excellence includes proficiency. These reproduce the [current proposal](proposal.qmd), rather than the earlier shared-control implementation criteria.

Additional engineering validation covers sensor resolution and independent holdout accuracy, actual FPGA acquisition/control/PWM timing, current and thermal limits, and independent shutdown. The proposal's 5 kHz acquisition, 1 kHz feedback, 20 kHz PWM, and 50 ms command watchdog are historical targets, not measurements or established guarantees of the current controller. The MCU's 40 Hz DMA monitor is separate from feedback timing, and its error counters do not establish a controller shutdown path.

Keep the wiring revision, firmware/HDL version, configuration, conditions, instrument uncertainty, and raw data with each result. See [Results](../results.qmd) and the [earlier application verification](verification.md).
