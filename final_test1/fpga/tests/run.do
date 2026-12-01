# Run with: vsim -c -do fpga/tests/run.do
# Start in final_test1 so simulator outputs stay under fpga/build.
onerror {quit -code 1 -f}

set fpga_dir [file normalize fpga]
set rtl_dir [file join $fpga_dir pwm_sweeper]
set test_dir [file join $fpga_dir tests]
set sim_dir [file join $fpga_dir build sim]
file mkdir $sim_dir
cd $sim_dir

if {![file isdirectory work]} {
    vlib work
}
vmap work work
vlog -sv [file join $rtl_dir gap_link.sv] [file join $test_dir tb_gap_link.sv]
vlog -sv [file join $rtl_dir pipelined_conversion.sv] [file join $test_dir tb_pipelined_conversion.sv]

foreach bench {tb_gap_link tb_pipelined_conversion} {
    vsim -t 1ps -onfinish stop -voptargs=+acc work.$bench
    onbreak {resume}
    run -all
    if {[examine -radix unsigned sim:/$bench/passed] ne "1"} {
        puts "FAIL $bench"
        quit -code 1 -f
    }
    quit -sim
}
quit -code 0 -f
