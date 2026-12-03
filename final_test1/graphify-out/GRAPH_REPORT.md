# Graph Report - final_test1  (2026-12-03)

## Corpus Check
- 95 files · ~2,962,302 words
- Verdict: corpus is large enough that graph structure adds value.
- Unclassified: 16 file(s) not represented in the graph (top: .s 3, .emProject 3, .jlink 3)

## Summary
- 1349 nodes · 2990 edges · 47 communities (36 shown, 11 thin omitted)
- Extraction: 94% EXTRACTED · 6% INFERRED · 0% AMBIGUOUS · INFERRED: 186 edges (avg confidence: 0.85)
- Token cost: 0 input · 0 output

## Graph Freshness
- Built from commit: `b87bfd77`
- Run `git rev-parse HEAD` and compare to check if the graph is stale.
- Run `graphify update .` after code changes (no API cost).

## Community Hubs (Navigation)
- cmsis_gcc.h
- cmsis_armclang_ltm.h
- __DSB
- cmsis_armclang.h
- cmsis_iccarm.h
- core_cm4.h
- JsonReply
- main.c
- core_armv81mml.h
- core_cm55.h
- core_cm85.h
- core_armv8mml.h
- core_cm33.h
- core_cm35p.h
- cmsis_compiler.h
- core_armv8mbl.h
- core_cm23.h
- tb_gap_link
- test_dashboard.mjs
- cmsis_armcc.h
- core_cm3.h
- core_cm7.h
- core_sc300.h
- core_cm0.h
- core_cm0plus.h
- Final Test 1 - ESP32 web-controlled levitation target
- cmsis_version.h
- pmu_armv8.h
- rom_sync.py
- dsp_mac
- pac_armv81.h
- __PACKED_STRUCT
- __PACKED_STRUCT
- __ROR
- accumulator.sv
- controller_fsm.sv
- field_to_position.sv
- spi_byte_tx.sv
- spi_word_tx.sv
- T_UINT32
- T_UINT32
- mpu_armv8.h
- JsonReply

## God Nodes (most connected - your core abstractions)
1. `__DSB()` - 95 edges
2. `__ISB()` - 74 edges
3. `JsonReply` - 13 edges
4. `JsonReply` - 13 edges
5. `__DMB()` - 11 edges
6. `main()` - 11 edges
7. `tb_gap_link` - 10 edges
8. `main()` - 8 edges
9. `ARM_MPU_LoadEx()` - 7 edges
10. `main()` - 7 edges

## Surprising Connections (you probably didn't know these)
- `__NVIC_SystemReset()` --calls--> `__DSB()`  [INFERRED]
  mcu/CMSIS_5/CMSIS/Core/Include/core_armv81mml.h → mcu/CMSIS_5/CMSIS/Core/Include/cmsis_gcc.h
- `__NVIC_SystemReset()` --calls--> `__DSB()`  [INFERRED]
  mcu/CMSIS_5/CMSIS/Core/Include/core_armv8mbl.h → mcu/CMSIS_5/CMSIS/Core/Include/cmsis_gcc.h
- `__NVIC_SystemReset()` --calls--> `__DSB()`  [INFERRED]
  mcu/CMSIS_5/CMSIS/Core/Include/core_armv8mml.h → mcu/CMSIS_5/CMSIS/Core/Include/cmsis_gcc.h
- `__NVIC_SystemReset()` --calls--> `__DSB()`  [INFERRED]
  mcu/CMSIS_5/CMSIS/Core/Include/core_cm0.h → mcu/CMSIS_5/CMSIS/Core/Include/cmsis_gcc.h
- `__NVIC_SystemReset()` --calls--> `__DSB()`  [INFERRED]
  mcu/CMSIS_5/CMSIS/Core/Include/core_cm0plus.h → mcu/CMSIS_5/CMSIS/Core/Include/cmsis_gcc.h

## Import Cycles
- None detected.

## Communities (47 total, 11 thin omitted)

### Community 0 - "cmsis_gcc.h"
Cohesion: 0.03
Nodes (131): __CLREX(), __CLZ(), __cmsis_start(), __disable_fault_irq(), __disable_irq(), __enable_fault_irq(), __enable_irq(), __get_APSR() (+123 more)

### Community 1 - "cmsis_armclang_ltm.h"
Cohesion: 0.03
Nodes (114): __CLZ(), __disable_fault_irq(), __disable_irq(), __enable_fault_irq(), __enable_irq(), __get_APSR(), __get_BASEPRI(), __get_CONTROL() (+106 more)

### Community 2 - "__DSB"
Cohesion: 0.06
Nodes (84): SCB_CleanDCache(), SCB_CleanDCache_by_Addr(), SCB_CleanInvalidateDCache(), SCB_CleanInvalidateDCache_by_Addr(), SCB_DisableDCache(), SCB_DisableICache(), SCB_EnableDCache(), SCB_EnableICache() (+76 more)

### Community 3 - "cmsis_armclang.h"
Cohesion: 0.05
Nodes (67): __CLZ(), __disable_fault_irq(), __disable_irq(), __enable_fault_irq(), __enable_irq(), __get_APSR(), __get_BASEPRI(), __get_CONTROL() (+59 more)

### Community 4 - "cmsis_iccarm.h"
Cohesion: 0.06
Nodes (51): __CLZ(), __get_APSR(), __get_MSPLIM(), __get_PSPLIM(), __iar_u32(), __iar_uint16_read(), __iar_uint16_write(), __iar_uint32_read() (+43 more)

### Community 5 - "core_cm4.h"
Cohesion: 0.11
Nodes (20): ITM_CheckChar(), ITM_ReceiveChar(), ITM_SendChar(), __NVIC_ClearPendingIRQ(), NVIC_DecodePriority(), __NVIC_EnableIRQ(), NVIC_EncodePriority(), __NVIC_GetActive() (+12 more)

### Community 6 - "JsonReply"
Cohesion: 0.09
Nodes (11): JsonReply, at_, end_, exchange(), sendJson(), setTarget(), setup(), exchange() (+3 more)

### Community 7 - "main.c"
Cohesion: 0.09
Nodes (34): configure_uart_pin(), forward_bytes(), init_uart(), main(), report_bridge_status(), service_pc_input(), board_init(), format_status() (+26 more)

### Community 8 - "core_armv81mml.h"
Cohesion: 0.10
Nodes (45): DCB_GetAuthCtrl(), DCB_SetAuthCtrl(), DIB_GetAuthStatus(), ITM_CheckChar(), ITM_ReceiveChar(), ITM_SendChar(), __NVIC_ClearPendingIRQ(), NVIC_ClearTargetState() (+37 more)

### Community 9 - "core_cm55.h"
Cohesion: 0.10
Nodes (45): DCB_GetAuthCtrl(), DCB_SetAuthCtrl(), DIB_GetAuthStatus(), ITM_CheckChar(), ITM_ReceiveChar(), ITM_SendChar(), __NVIC_ClearPendingIRQ(), NVIC_ClearTargetState() (+37 more)

### Community 10 - "core_cm85.h"
Cohesion: 0.10
Nodes (45): DCB_GetAuthCtrl(), DCB_SetAuthCtrl(), DIB_GetAuthStatus(), ITM_CheckChar(), ITM_ReceiveChar(), ITM_SendChar(), __NVIC_ClearPendingIRQ(), NVIC_ClearTargetState() (+37 more)

### Community 11 - "core_armv8mml.h"
Cohesion: 0.10
Nodes (44): DCB_GetAuthCtrl(), DCB_SetAuthCtrl(), DIB_GetAuthStatus(), ITM_CheckChar(), ITM_ReceiveChar(), ITM_SendChar(), __NVIC_ClearPendingIRQ(), NVIC_ClearTargetState() (+36 more)

### Community 12 - "core_cm33.h"
Cohesion: 0.10
Nodes (44): DCB_GetAuthCtrl(), DCB_SetAuthCtrl(), DIB_GetAuthStatus(), ITM_CheckChar(), ITM_ReceiveChar(), ITM_SendChar(), __NVIC_ClearPendingIRQ(), NVIC_ClearTargetState() (+36 more)

### Community 13 - "core_cm35p.h"
Cohesion: 0.10
Nodes (44): DCB_GetAuthCtrl(), DCB_SetAuthCtrl(), DIB_GetAuthStatus(), ITM_CheckChar(), ITM_ReceiveChar(), ITM_SendChar(), __NVIC_ClearPendingIRQ(), NVIC_ClearTargetState() (+36 more)

### Community 14 - "cmsis_compiler.h"
Cohesion: 0.25
Nodes (15): __NVIC_ClearPendingIRQ(), NVIC_DecodePriority(), __NVIC_DisableIRQ(), __NVIC_EnableIRQ(), NVIC_EncodePriority(), __NVIC_GetEnableIRQ(), __NVIC_GetPendingIRQ(), __NVIC_GetPriority() (+7 more)

### Community 15 - "core_armv8mbl.h"
Cohesion: 0.12
Nodes (37): DCB_GetAuthCtrl(), DCB_SetAuthCtrl(), DIB_GetAuthStatus(), __NVIC_ClearPendingIRQ(), NVIC_ClearTargetState(), NVIC_DecodePriority(), __NVIC_DisableIRQ(), __NVIC_EnableIRQ() (+29 more)

### Community 16 - "core_cm23.h"
Cohesion: 0.12
Nodes (37): DCB_GetAuthCtrl(), DCB_SetAuthCtrl(), DIB_GetAuthStatus(), __NVIC_ClearPendingIRQ(), NVIC_ClearTargetState(), NVIC_DecodePriority(), __NVIC_DisableIRQ(), __NVIC_EnableIRQ() (+29 more)

### Community 17 - "tb_gap_link"
Cohesion: 0.07
Nodes (17): adc_spi, counter, gap_link, pwm, sweep_8bit, top, tb_gap_link, clock_frame (+9 more)

### Community 18 - "test_dashboard.mjs"
Cohesion: 0.08
Nodes (16): html, targets, ctx, data, elements, esp32Server, fetches, firmware (+8 more)

### Community 19 - "cmsis_armcc.h"
Cohesion: 0.14
Nodes (21): __get_APSR(), __get_BASEPRI(), __get_CONTROL(), __get_FAULTMASK(), __get_FPSCR(), __get_IPSR(), __get_MSP(), __get_PRIMASK() (+13 more)

### Community 20 - "core_cm3.h"
Cohesion: 0.19
Nodes (21): ITM_CheckChar(), ITM_ReceiveChar(), ITM_SendChar(), __NVIC_ClearPendingIRQ(), NVIC_DecodePriority(), __NVIC_DisableIRQ(), __NVIC_EnableIRQ(), NVIC_EncodePriority() (+13 more)

### Community 21 - "core_cm7.h"
Cohesion: 0.19
Nodes (21): ITM_CheckChar(), ITM_ReceiveChar(), ITM_SendChar(), __NVIC_ClearPendingIRQ(), NVIC_DecodePriority(), __NVIC_DisableIRQ(), __NVIC_EnableIRQ(), NVIC_EncodePriority() (+13 more)

### Community 22 - "core_sc300.h"
Cohesion: 0.18
Nodes (21): ITM_CheckChar(), ITM_ReceiveChar(), ITM_SendChar(), __NVIC_ClearPendingIRQ(), NVIC_DecodePriority(), __NVIC_DisableIRQ(), __NVIC_EnableIRQ(), NVIC_EncodePriority() (+13 more)

### Community 23 - "core_cm0.h"
Cohesion: 0.14
Nodes (20): T_UINT16_READ(), T_UINT16_WRITE(), T_UINT32(), T_UINT32_READ(), T_UINT32_WRITE(), __NVIC_ClearPendingIRQ(), NVIC_DecodePriority(), __NVIC_DisableIRQ() (+12 more)

### Community 24 - "core_cm0plus.h"
Cohesion: 0.25
Nodes (15): __NVIC_ClearPendingIRQ(), NVIC_DecodePriority(), __NVIC_DisableIRQ(), __NVIC_EnableIRQ(), NVIC_EncodePriority(), __NVIC_GetEnableIRQ(), __NVIC_GetPendingIRQ(), __NVIC_GetPriority() (+7 more)

### Community 25 - "Final Test 1 - ESP32 web-controlled levitation target"
Cohesion: 0.11
Nodes (16): Bench checklist - keep coil power OFF throughout, Build and software checks, Existing FPGA and STM32 setup, Expected HTTP 400 (out of range):, Expected HTTP 403 (no command header):, Final Test 1 - ESP32 web-controlled levitation target, Flash directly over USB-C (primary workflow), FPGA simulation (+8 more)

### Community 26 - "cmsis_version.h"
Cohesion: 0.29
Nodes (13): __NVIC_ClearPendingIRQ(), __NVIC_DisableIRQ(), __NVIC_EnableIRQ(), __NVIC_GetEnableIRQ(), __NVIC_GetPendingIRQ(), __NVIC_GetPriority(), __NVIC_GetVector(), __NVIC_SetPendingIRQ() (+5 more)

### Community 27 - "pmu_armv8.h"
Cohesion: 0.23
Nodes (14): ARM_PMU_CNTR_Disable(), ARM_PMU_CNTR_Enable(), ARM_PMU_CNTR_Increment(), ARM_PMU_CYCCNT_Reset(), ARM_PMU_Disable(), ARM_PMU_Enable(), ARM_PMU_EVCNTR_ALL_Reset(), ARM_PMU_Get_CCNTR() (+6 more)

### Community 28 - "rom_sync.py"
Cohesion: 0.23
Nodes (4): exchange(), main(), ReplyTimeout, slip()

### Community 29 - "dsp_mac"
Cohesion: 0.18
Nodes (5): dsp_addsub, dsp_mac, dsp_mac_tb, pid_controller, pipelined_pid_controller

### Community 30 - "pac_armv81.h"
Cohesion: 0.36
Nodes (8): __get_PAC_KEY_P(), __get_PAC_KEY_U(), __set_PAC_KEY_P(), __set_PAC_KEY_U(), __TZ_get_PAC_KEY_P_NS(), __TZ_get_PAC_KEY_U_NS(), __TZ_set_PAC_KEY_P_NS(), __TZ_set_PAC_KEY_U_NS()

### Community 32 - "__PACKED_STRUCT"
Cohesion: 0.40
Nodes (4): T_UINT16_READ(), T_UINT16_WRITE(), T_UINT32_READ(), T_UINT32_WRITE()

### Community 33 - "__PACKED_STRUCT"
Cohesion: 0.40
Nodes (4): T_UINT16_READ(), T_UINT16_WRITE(), T_UINT32_READ(), T_UINT32_WRITE()

### Community 34 - "__ROR"
Cohesion: 0.40
Nodes (5): __ROR(), __SXTAB16(), __SXTAB16_RORn(), __SXTB16(), __SXTB16_RORn()

### Community 45 - "mpu_armv8.h"
Cohesion: 0.31
Nodes (13): ARM_MPU_ClrRegion(), ARM_MPU_ClrRegion_NS(), ARM_MPU_ClrRegionEx(), ARM_MPU_Load(), ARM_MPU_Load_NS(), ARM_MPU_LoadEx(), ARM_MPU_OrderedMemcpy(), ARM_MPU_SetMemAttr() (+5 more)

### Community 46 - "JsonReply"
Cohesion: 0.31
Nodes (3): JsonReply, at_, end_

## Knowledge Gaps
- **21 isolated node(s):** `accumulator`, `controller_fsm`, `field_to_position`, `spi_word_tx`, `spi_word_tx` (+16 more)
  These have ≤1 connection - possible missing edges or undocumented components. (Counts symbols only; 118 node(s) total have ≤1 connection when file, concept and rationale nodes are included.)
- **11 thin communities (<3 nodes) omitted from report** — run `graphify query` to explore isolated nodes.

## Suggested Questions
_Questions this graph is uniquely positioned to answer:_

- **Why does `__ISB()` connect `__DSB` to `cmsis_gcc.h`, `cmsis_armclang_ltm.h`, `cmsis_armclang.h`, `core_armv81mml.h`, `core_cm55.h`, `core_cm85.h`, `core_armv8mml.h`, `core_cm33.h`, `core_cm35p.h`, `cmsis_compiler.h`, `core_armv8mbl.h`, `core_cm23.h`, `cmsis_armcc.h`, `core_cm3.h`, `core_cm7.h`, `core_sc300.h`, `core_cm0.h`, `core_cm0plus.h`, `cmsis_version.h`?**
  _High betweenness centrality (0.053) - this node is a cross-community bridge._
- **Are the 93 inferred relationships involving `__DSB()` (e.g. with `SCB_CleanDCache()` and `SCB_CleanDCache_by_Addr()`) actually correct?**
  _`__DSB()` has 93 INFERRED edges - model-reasoned connections that need verification._
- **What connects `accumulator`, `controller_fsm`, `field_to_position` to the rest of the system?**
  _21 weakly-connected nodes found - possible documentation gaps or missing edges._
- **Should `cmsis_gcc.h` be split into smaller, more focused modules?**
  _Cohesion score 0.02984734563681932 - nodes in this community are weakly interconnected._
- **Why does `__DSB()` connect `__DSB` to `cmsis_gcc.h`, `core_cm4.h`, `core_armv81mml.h`, `core_cm55.h`, `core_cm85.h`, `core_armv8mml.h`, `core_cm33.h`, `core_cm35p.h`, `cmsis_compiler.h`, `core_armv8mbl.h`, `core_cm23.h`, `core_cm3.h`, `core_cm7.h`, `core_sc300.h`, `core_cm0.h`, `core_cm0plus.h`, `cmsis_version.h`?**
  _High betweenness centrality (0.051) - this node is a cross-community bridge._
- **Are the 70 inferred relationships involving `__ISB()` (e.g. with `SCB_CleanDCache()` and `SCB_CleanDCache_by_Addr()`) actually correct?**
  _`__ISB()` has 70 INFERRED edges - model-reasoned connections that need verification._
- **Should `cmsis_armclang_ltm.h` be split into smaller, more focused modules?**
  _Cohesion score 0.034182908545727135 - nodes in this community are weakly interconnected._