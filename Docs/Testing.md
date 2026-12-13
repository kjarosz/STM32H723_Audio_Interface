# Testing on the PC

Everything in `Dsp/` is plain C++, so it builds and runs on the PC as well. You can check
most changes there in about a second, without the pedal.

```
cmake --preset host                              # once
cmake --build --preset host --target check       # build, then run every test
```

In Neovim, `<leader>mt` does the same (it configures the host preset the first time). Failed
checks go to the quickfix list like compiler errors.

The host preset uses whatever C++17 compiler CMake finds (MinGW g++ here). Nothing
from the Arm toolchain or the HAL is involved. `App/`, `Core/` and `Drivers/` are not built at all.

## What's there

| Folder   | Contents |
|----------|----------|
| `Tests/` | `dsp_tests`: unit tests and golden-file tests ([doctest](https://github.com/doctest/doctest), vendored in `Tests/third_party/`). |
| `Tests/golden/` | Reference WAV files for the golden tests. |
| `Tools/` | `render`: runs a WAV file through an effect, for listening. |
| `Host/`  | Shared by both: WAV reading and writing, test signals, and `host::render()`, which drives `AudioEngine` the same way `App/app.cpp` does (int16 samples, knobs read every 32 frames). |

## Unit tests

These feed in signals whose correct output is known, or check properties that must hold for
any input:

- **Silence in, silence out**: catches uninitialised state and DC leaks.
- **DC gain**, and an **impulse** to check the echo arrives exactly `depth` samples late.
- **Impulse response length**: nothing comes out after the delay line's length.
- **Bounded and finite** output for full-scale noise while the knobs jump around every block.
- **Block-size independence**: blocks of 1, 7, 32… frames give bit-identical output.
- **No clicks**: a knob jump or a footswitch press must not cause a step larger than a set limit.
- **Engine**: exact int16 round trip for all 65536 values, saturation instead of wrap-around,
  rounding, the 5 ms bypass crossfade, knob clamping, splitting of long blocks.

Run a subset, or list everything, with the executable directly:

```
build/host/Tests/dsp_tests --test-case="flanger*"
build/host/Tests/dsp_tests --list-test-cases
build/host/Tests/dsp_tests --success          # print passing checks too
```

When a new effect is added: copy `Tests/flanger_test.cpp` as a starting point, add the file to
`Tests/CMakeLists.txt`, and add the effect to the table in `Host/render.cpp` so `render` and the
golden tests can use it.

## Golden-file tests

`Tests/golden_test.cpp` renders the built-in test signal through each effect with a few knob
settings and compares the result with `Tests/golden/*.wav`, allowing ±2 steps per sample for
floating-point differences between compilers. These tests don't say whether the sound is
*right*. They say whether it *changed*.

- **A golden test fails but you didn't mean to change the sound**: that's a bug. The failure
  message names the new output (`build/host/Tests/golden_actual/*.wav`) and the time where it
  differs most. Listen to both files or compare them in Audacity.
- **You did mean to change it** (new algorithm, retuned knob range): re-record, *listen to the
  new files*, then commit them together with the code change:

  ```
  cmake --build --preset host --target update-golden
  ```

To add a case, add a line to the table in `golden_test.cpp` and run `update-golden`.

## Listening tests: `render`

```
build/host/Tools/render --list                                   # effects and their knobs
build/host/Tools/render test dry.wav --effect none               # the built-in test signal, unprocessed
build/host/Tools/render test out.wav --knob rate=0.2 --knob depth=0.9
build/host/Tools/render guitar.wav out.wav --sweep depth=0:1     # knob moves over the whole file
build/host/Tools/render guitar.wav out.wav --bypass              # footswitch off
```

- Input `test` is the built-in 3-second signal: a sawtooth chord, then white noise, then
  clicks. A flanger's sweep is easiest to hear on the noise.
- Any WAV works as input: 16/24/32-bit integer or 32-bit float, stereo is mixed down to mono.
  Output is 16-bit mono, as on the pedal. Record a dry DI guitar track once and reuse it.
- The pedal runs at 48 kHz. Other sample rates are processed at their own rate, with a warning,
  so time-based knobs behave the same in seconds but not in samples.
- Knob positions are 0.0 … 1.0, like the pots. Knobs you don't set sit at 0.5.

## What still needs the hardware

The tests cover the DSP maths, not the board. Check these on the pedal: the codec and its
levels, noise and hum, DMA timing and `audioStats.overruns`, the cycle budget per block (see
"Profiling" in `Building.md`), and how the knobs feel. The same code compiles with a different
compiler and FPU there, so the output may differ from the PC by a step or two per sample.
