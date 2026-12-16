# Speed

Where the CPU time goes, how to measure it, and what is left to try. Started for
[issue 16](https://github.com/rommix0/ensoniq-ts-reborn/issues/16) (2026-12-15).

## Now

The engine (`Engine::render`, 48 kHz, blocks of 256) on the development PC, MSVC x64, as a share of one core. The
panel's drawing is not in these numbers and has not been measured.

| | Idle | 8-note chords |
|---|---|---|
| 1.1.2 | 22% | 27% |
| 1.2.0: A148 (link-time optimisation) and E35 (ESP), and the resampler's loop reordered | 15% | 20% |

`tsemu bench` (the machine alone, chords): MSVC x3.84 before, x5.24 now; MinGW i686 x3.68 and x5.16; Linux GCC x4.6 and
x6.8.

The load is high at idle because the OS, the voices and the effects run all the time, as in the instrument. Do not
pause the machine in silence: the sequencer and MIDI need it running.

## The ESP, for later

The ES5510 is the largest single cost: about 9% of a core of the 15 to 20% above. It was measured by replacing the
program run in `Esp::runSample` with only its end-of-sample work (`endOfSample`, `hostTransfer`, the HALT check). Without
`hostTransfer` the OS stalls waiting for the ESP and the measurement is wrong.

`Esp::step` interprets about 103 instructions per frame, the same program every frame until the OS changes the effect.
Each one switches on the ALU operation and on the RAM operation, and tests several operand flags. Ideas, the least work
first; none has been tried:

1. Resolve the operands when a word is written: an index into one flat register array for the plain registers, the slow
   `readReg`/`writeReg` path only for the special ones (192 and up).
2. One handler per kind of word (ALU operation, RAM operation, operand select), picked when the word is written, so a
   step is one indirect call instead of several branches.
3. Work out the flags only where a later word reads them (a skip, or a read of CCR).
4. Translate the whole program to native code. The fastest and the most work; it needs a back end per CPU (x64 and
   arm64), and some hosts and macOS restrict code made at run time.

Nine points is the most any of these can save; a real gain is less. Keep in mind:

- The host writes program words and registers while the program runs, one transfer per sample (E26), so anything
  prepared ahead must be redone in `setInstr`.
- The pipeline's order (E17), the skip rules (E4, E5) and the two-word delay of a RAM read (E18) must stay exact. The
  reference hashes in [AGENTS.md](../AGENTS.md) must not change on any toolchain.
- Nothing may allocate or lock in the audio path; `Esp::setInstr` is in it.
- Running the ESP on a second thread does not lower the total load and adds a wait in the audio callback.
