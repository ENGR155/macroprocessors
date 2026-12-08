param([Parameter(Mandatory=$true)][string]$CellsSim)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force build | Out-Null
    $originalPid = [IO.File]::ReadAllText((Join-Path $PSScriptRoot '../pwm_sweeper/pipelined_pid_controller.sv'))
    $originalSpi = [IO.File]::ReadAllText((Join-Path $PSScriptRoot '../pwm_sweeper/mcu_interface.sv'))
    $originalAdc = [IO.File]::ReadAllText((Join-Path $PSScriptRoot '../pwm_sweeper/adc_spi.sv'))
    [IO.File]::WriteAllText((Join-Path $PSScriptRoot 'build/original_pid.sv'), $originalPid.Replace('module pipelined_pid_controller', 'module original_pid_controller'))
    [IO.File]::WriteAllText((Join-Path $PSScriptRoot 'build/original_spi.sv'), $originalSpi.Replace('module mcu_interface', 'module original_mcu_interface'))
    [IO.File]::WriteAllText((Join-Path $PSScriptRoot 'build/original_adc.sv'), $originalAdc.Replace('module adc_spi', 'module original_adc_spi'))
    & iverilog -g2012 -s tb_pid_tuning -o build/pid_tuning.vvp tests/tb_pid_tuning.sv mcu_interface.sv pipelined_pid_controller.sv dsp_mac.sv dsp_addsub.sv build/original_pid.sv build/original_spi.sv $CellsSim
    if ($LASTEXITCODE) { throw 'Testbench compile failed' }
    & vvp build/pid_tuning.vvp
    if ($LASTEXITCODE) { throw 'PID testbench failed' }
    & iverilog -g2012 -s tb_adc_equivalence -o build/adc_equivalence.vvp tests/tb_adc_equivalence.sv adc_spi.sv counter.sv build/original_adc.sv
    if ($LASTEXITCODE) { throw 'ADC equivalence compile failed' }
    & vvp build/adc_equivalence.vvp
    if ($LASTEXITCODE) { throw 'ADC equivalence failed' }
} finally { Pop-Location }
