# Building

The firmware builds with CMake and the GNU Arm toolchain. STM32CubeIDE is not needed
(the old `.cproject` build does not know about `App/` and `Dsp/` and no longer works).

## One-time setup

- **Ninja** (runs the build CMake generates): `winget install Ninja-build.Ninja`
- **Compiler, programmer, GDB server**: nothing to do if STM32CubeIDE is installed under `C:/ST/`.
  CMake finds the copies bundled inside it (`cmake/stm32cubeide_tools.cmake`). A tool on `PATH`
  wins, or you can point at one explicitly with `ARM_TOOLCHAIN_DIR` (compiler `bin` folder) or
  `STM32_PROGRAMMER_DIR` (a standalone STM32CubeProgrammer `bin` folder).

To build and test the DSP code on the PC instead (no board needed), see `Testing.md`.

## Build and flash

```
cmake --preset debug                          # once, or after adding files (release: -O2)
cmake --build --preset debug                  # build
cmake --build --preset debug --target flash   # build, write to the chip over ST-LINK, reset
```

Output lands in `build/<preset>/`: `.elf` (for the debugger), `.hex`/`.bin`, and a `.map` file.
The link step prints RAM/flash usage per memory region.

## Debug

Two processes: a GDB server that talks to the ST-LINK, and GDB (or your editor) talking to it.

```
cmake --build --preset debug --target gdbserver        # terminal 1, leave running
arm-none-eabi-gdb -x Scripts/debug.gdb build/debug/STM32H723_audio_interface.elf   # terminal 2
```

`Scripts/debug.gdb` connects, flashes, and stops at `main`. `arm-none-eabi-gdb` is in the same
CubeIDE folder as the compiler (add it to `PATH` or use the full path).

In Neovim, nvim-dap can drive the same setup: the bundled GDB is version 14, which has a built-in
DAP mode (`arm-none-eabi-gdb -i dap`). The connect/flash commands are the ones in `Scripts/debug.gdb`.

## Editor (Neovim + clangd)

`.clangd` points clangd at `build/debug/compile_commands.json`, which exists after
`cmake --preset debug`. The PC-only folders (`Tests/`, `Tools/`, `Host/`) use
`build/host/compile_commands.json` from `cmake --preset host` instead (see `Testing.md`).

clangd must be started with `--query-driver=**/arm-none-eabi-*,**/mingw64/bin/*`, which lets it
ask the compilers for their built-in headers and target: the first glob is the cross compiler,
the second the PC compiler used by the host preset. Without it `<cstdint>` and friends show as
missing, or the PC files get MSVC's headers. Don't set clangd's `compilationDatabasePath` init
option: it overrides `.clangd`.

## Layout

| Folder         | Owner         | Contents                                                       |
|----------------|---------------|----------------------------------------------------------------|
| `Core/`, `Drivers/`, `Middlewares/` | STM32CubeMX | Generated init code, HAL, CMSIS. Edit only inside `USER CODE` blocks. |
| `App/`         | us            | Firmware glue: DMA buffers, interrupts, knobs, footswitch, codec setup. |
| `Dsp/`         | us            | Hardware-independent audio code: `Effect` interface, `AudioEngine`, effects. No HAL includes allowed, so it can also be built for the PC. |
| `Tests/`, `Tools/`, `Host/` | us | PC-only: tests, the `render` listening tool, and their helpers. See `Testing.md`. |

Regenerating code from `STM32H723_audio_interface.ioc` in CubeMX only touches the CubeMX folders.
`main.c` just calls `App_Init()` and `App_Loop()`.

## Profiling

`App/app.cpp` keeps `audioStats` up to date. In the debugger, `p audioStats` shows the CPU cycles
for the last and the worst audio block, and `budgetCycles`, the most a block may take before audio
drops out. `overruns` counts blocks that were dropped.
