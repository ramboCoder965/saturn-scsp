# Sega Saturn SCSP attack envelope

A standalone C++17 implementation of the Sega Saturn SCSP attack-envelope
generator. This repository currently implements the attack phase, including
attack-rate/key-rate scaling, sample timing, EGHOLD output behavior, and
LPSLNK phase exit. It is not a complete SCSP, sound synthesizer, or emulator.

The implementation was developed independently by the repository owner with
Claude Opus 5.5 assistance using a clean-room process. See
[`docs/PROVENANCE.md`](docs/PROVENANCE.md) for the development and data
provenance.

## Build and test

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

The vector harness accepts a directory path:

```sh
./build/test_vectors /path/to/local/vectors
```

The local validation suite contains 54 CSV vectors. The current implementation
passes all 54 with zero sample mismatches, including attack-to-decay1 handoff
timing on the five applicable vectors. These are Beetle Saturn/Mednafen
observations, not physical hardware measurements. Their redistribution rights
have not been established. The vectors are retained in this private repository
for validation, but must not be redistributed publicly unless their rights are
cleared. Without the local vectors, the harness can still be built but the
vector validation cannot be run.

## Model summary

For non-instant attacks, the model starts at attenuation level 639 and advances
on the measured envelope clock. Effective attack rates 1–24 use rate-gated
steps; rates 25–31 step every envelope tick with rate-dependent shifts. An
effective rate of 32 or above is treated as instant attack. EGHOLD forces the
output level to zero while internal attack progression continues. With LPSLNK,
attack ends when the voice reaches its loop; otherwise it ends at level zero.
See the implementation comments and `TASK.md` for the detailed derived model.

## Limitations

- The initial level 639 versus 640 is not distinguished by the recorded output
  ranges.
- AR 1–4 recordings end before the attack completes; completion behavior there
  is extrapolated from other rates.
- Several parameter combinations are extensions of the model and lack direct
  vector coverage.
- All supplied observations come from Beetle Saturn/Mednafen, not physical
  hardware.

## Reuse

This component is intended to be usable by both Astal and Shining Force III as
a small library dependency. Keep project-specific adapters, assets, and
integration code in those projects; keep this repository focused on reusable
SCSP components. The current scope is only the attack-envelope generator.

## License

The MIT license applies to the independently authored software and
documentation. It does not establish rights to redistribute the reference
vectors. See `LICENSE` and
[`docs/PROVENANCE.md`](docs/PROVENANCE.md).
