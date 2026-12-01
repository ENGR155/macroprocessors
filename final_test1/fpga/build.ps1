$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force build | Out-Null
    $sources = @('top', 'adc_spi', 'counter', 'dsp_addsub', 'dsp_mac',
                 'pipelined_conversion', 'pipelined_pid_controller', 'pwm',
                 'sweep_8bit', 'gap_link') | ForEach-Object { "pwm_sweeper/$_.sv" }
    & yosys -p "read_verilog -sv -DOSS_CAD $($sources -join ' '); synth_ice40 -dsp -top top -json build/top.json"
    if ($LASTEXITCODE) { throw 'FPGA synthesis failed' }
    & nextpnr-ice40 --up5k --package sg48 --json build/top.json --pcf pwm_sweeper/pins.pcf --asc build/top.asc --freq 48
    if ($LASTEXITCODE) { throw 'FPGA place and route failed' }
    & icepack build/top.asc build/top.bin
    if ($LASTEXITCODE) { throw 'FPGA bitstream packaging failed' }
} finally {
    Pop-Location
}
