# Connect to ST-LINK_gdbserver (cmake --build --preset debug --target gdbserver),
# flash the ELF given on the command line, and stop at main().
#
#   arm-none-eabi-gdb -x Scripts/debug.gdb build/debug/STM32H723_audio_interface.elf

target extended-remote localhost:61234
monitor reset
load
break main
continue
