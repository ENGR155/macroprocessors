$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force build | Out-Null
    & yosys -Q -p 'read_verilog -sv mcu_interface.sv; hierarchy -top mcu_interface; proc; opt; write_json build/mcu_sim.json'
    if ($LASTEXITCODE) { throw 'SPI netlist generation failed' }
    & yosys -Q -p 'read_verilog -lib -sv +/ice40/cells_sim.v; read_verilog -sv tests/pid_gain_control.sv pipelined_pid_controller.sv dsp_mac.sv dsp_addsub.sv; hierarchy -top pid_gain_control; proc; flatten; opt; select pid_gain_control; write_json -selected build/gain_sim.json'
    if ($LASTEXITCODE) { throw 'PID netlist generation failed' }
    & node tests/test_spi_netlist.mjs
    if ($LASTEXITCODE) { throw 'Synthesized RTL checks failed' }
    $originalAdc = [IO.File]::ReadAllText((Join-Path $PSScriptRoot '../pwm_sweeper/adc_spi.sv'))
    # The SystemVerilog/Slang reference ignores out-of-range writes to the
    # inner 12-bit channel. Yosys's native reader can flatten these into a
    # write to the other channel. Guard that reference operation so the proof
    # checks the Jacquard behavior, not the native reader's indexing artifact.
    $originalAdc = $originalAdc.Replace('channel_v[channel][18-bit_count] <= miso;', 'if (bit_count >= 7 && bit_count <= 18) channel_v[channel][18-bit_count] <= miso;')
    [IO.File]::WriteAllText((Join-Path $PSScriptRoot 'build/original_adc.sv'), $originalAdc.Replace('module adc_spi', 'module original_adc_spi'))
    & yosys -Q -p 'read_verilog -sv -DOSS_CAD adc_spi.sv counter.sv build/original_adc.sv; hierarchy -check; proc; flatten adc_spi original_adc_spi; equiv_make original_adc_spi adc_spi equiv; hierarchy -top equiv; async2sync; opt; equiv_simple; equiv_induct -seq 4; equiv_status -assert'
    if ($LASTEXITCODE) { throw 'ADC equivalence proof failed' }
    $originalConversion = [IO.File]::ReadAllText((Join-Path $PSScriptRoot '../pwm_sweeper/pipelined_conversion.sv'))
    [IO.File]::WriteAllText((Join-Path $PSScriptRoot 'build/original_conversion.sv'), $originalConversion.Replace('module pipelined_conversion', 'module original_conversion'))
    & yosys -Q -p 'read_verilog -sv pipelined_conversion.sv build/original_conversion.sv; proc; equiv_make original_conversion pipelined_conversion equiv; hierarchy -top equiv; opt; equiv_simple; equiv_induct -seq 4; equiv_status -assert'
    if ($LASTEXITCODE) { throw 'Position conversion equivalence proof failed' }
} finally { Pop-Location }
