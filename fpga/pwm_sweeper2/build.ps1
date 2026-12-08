$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force build | Out-Null
    # A failed build must not leave an older bitstream looking like new output.
    if (Test-Path -LiteralPath build/top.bin) { Remove-Item -LiteralPath build/top.bin }
    $sources = @('top', 'adc_spi', 'counter', 'dsp_addsub', 'dsp_mac',
                 'pipelined_conversion', 'pipelined_pid_controller', 'pwm', 'mcu_interface') |
                 ForEach-Object { "$_.sv" }
    & yosys -p "read_verilog -sv -DOSS_CAD $($sources -join ' '); synth_ice40 -dsp -top top -json build/top.json"
    if ($LASTEXITCODE) { throw 'Synthesis failed' }
    # Seed 4 is the verified placement; retain the existing 48 MHz requirement.
    & nextpnr-ice40 --up5k --package sg48 --json build/top.json --pcf pins.pcf --asc build/top.asc --freq 48 --seed 4 --report build/timing.json
    if ($LASTEXITCODE) { throw '48 MHz timing/place-and-route failed; clock target was not reduced' }
    & icepack build/top.asc build/top.bin
    if ($LASTEXITCODE) { throw 'Bitstream packaging failed' }
} finally { Pop-Location }
