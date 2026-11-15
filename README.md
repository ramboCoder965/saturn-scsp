# Independent SCSP Attack Envelope Implementation

Standalone C++17 implementation of the Sega Saturn SCSP attack-envelope generator, derived independently from the 54 reference CSV vectors in `vectors/`.

## Build & Test Instructions

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Or run the standalone test binary directly:

```bash
./build/test_vectors vectors
```

## Derived Mathematical Model

### 1. Effective Attack Rate
Given `ar` in `[0, 31]`, `krs` in `[0, 15]`, and signed `octave`:
- If `ar == 0`, `eff_rate = 0` (the envelope never steps).
- Otherwise, `scale = clamp(krs + octave, 0, 15)` and `eff_rate = ar + scale`.
- If `eff_rate >= 32`, attack is **instant**: at key-on, `level = 0` and `attacking = false`.

### 2. Initial State and Envelope Clock
- For `eff_rate < 32`, key-on initializes `level = 639` (`0x27f`) and `attacking = true`.
- The envelope engine ticks every 2 output samples (`sample_counter` even). All 54 reference vectors share an initial sample-counter phase of `4598` (`env_counter = sample_counter >> 1 = 2299` at `s = 0`, so the first envelope tick is at `s = 2` with `env_counter = 2300`).

### 3. Level Update and Step Timing
When an attack step fires with right-shift `shift` (`1..4`) and `level > 0`:
```
level = level - ((level >> shift) + 1)
```
(clamped at `0`).

- **`eff_rate` in `1..24`**: `shift = 4` on every active tick:
  - Even `eff_rate = 24 - 2*k` (`k = 0..11`): ticks when `k == 0` or `(env_counter & ((1 << k) - 1)) == (1 << (k - 1))`.
  - Odd `eff_rate = 23 - 2*k` (`k = 0..11`): ticks when `(env_counter & ((1 << k) - 1)) == 0` and `((env_counter >> k) & 3) != 0` (3 out of 4 sub-cycles).
- **`eff_rate` in `25..31`**: ticks on every `env_counter`, with `n = max(0, 30 - eff_rate)` and:
  ```
  shift = 1 + (n >> 1) + ((n & 1) & (env_counter & 1))
  ```
  This yields constant shifts for even rates (`30, 31 -> 1`, `28 -> 2`, `26 -> 3`) and alternating shifts for odd rates (`29 -> 1/2`, `27 -> 2/3`, `25 -> 3/4`).

### 4. Phase Exit, `EGHOLD`, and `LPSLNK`
- **`LPSLNK == false`**: attack ends (`attacking = false`) as soon as `level == 0`.
- **`LPSLNK == true`**: attack ends if and only if `in_loop` becomes `true` (holding at `level = 0` if `level` reaches `0` early, or exiting immediately from a non-zero `level` when `in_loop` becomes `true`).
- **`EGHOLD == true`**: the internal attack progression still runs to completion at its normal rate, while the *output* level is forced to `0` as long as `attacking == true`.

## Validation Results

- **Vector suite**: `54/54` CSV vectors passed (`0` sample mismatches across all rows, including exact attack-to-decay1 handoff timing on the 5 `d1r20` vectors).
- **Unit checks**: multi-sample `step(N)` equivalence, `eff_rate == 31` vs `32` instant-attack threshold, and `ar == 0` hold behavior all passed.

## Unresolved Limitations & Uncertainty

1. **Initial level (`639` vs `640`)**: At sample 0, all non-instant vectors report `[vmin, vmax] = [639, 642]`. Both `639` and `640` produce identical subsequent levels for shifts `1..4`, so the vectors do not distinguish `639` from `640` at sample 0.
2. **Partial recordings (`AR 1..4`)**: `ar01.csv` through `ar04.csv` do not complete within the 80,000-sample window (ending at levels `254`, `170`, `91`, and `44` respectively). Completion behavior for `AR 1..4` is extrapolated from `AR 5..24`.
3. **Untested parameter combinations**: Combinations such as `ar == 0` with `lpslnk == true` or `eghold == true`, `lpslnk == true` with `in_loop == true` at sample 0, and `octave` values outside `[-2, +3]` are implemented by direct extension of the derived model and are not directly covered by the 54 vectors.
4. **Reference-emulator basis**: As noted in `TASK.md`, the 54 vectors were recorded from Beetle Saturn (Mednafen) rather than physical Saturn hardware.
