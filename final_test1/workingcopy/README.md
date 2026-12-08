# Preserved working baseline

This folder contains the pre-runtime-PID MCU and website/server from commit `85c303b`, plus a byte-for-byte copy of the actual working `../../fpga/pwm_sweeper` source. It does not contain the new runtime gain control. `snapshot.json` records the source revision and SHA-256 hashes of the copied files.

- Original FPGA: `fpga/pwm_sweeper/` (Kp 1800, Ki 1000, Kd 15000; original pins, ADC, PWM, oscillator, and controller).
- Original STM32: `mcu/src/main.c`, opened through `mcu/finalprojectsp.emProject` in this folder. Its supporting CMSIS/device/startup files are included, so it builds independently.
- Original ESP32: `web_monitor/esp32/MaglevWebESP32/MaglevWebESP32.ino`, adjacent `web_server.cpp`, parser and embedded dashboard. The website is `web_monitor/dashboard.html`.
- The older ESP8266 reference and dashboard-generation scripts are preserved under `web_monitor/` as well.

The baseline retains PA11 chip select, 125 kHz mode-0 SPI, 40 Hz FPGA polling and the 500000-baud STM32/ESP32 UART link. USB diagnostics remain 115200 baud. Rebuild and flash this matching FPGA, STM32 and ESP32 set to return to the pre-PID-tuning software. The copied FPGA source is the same as the actual working folder, not the unrelated older seven-word FPGA design in `final_test1/fpga`.

No compiled output or running hardware state is captured here; this is a buildable source snapshot. Subsequent PID fixes remain outside this folder.
