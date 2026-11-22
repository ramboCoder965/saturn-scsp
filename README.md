# Saturn SCSP: independent components

Standalone C++17 components of the Sega Saturn SCSP sound chip, for reuse by Shining Force III, Astal and other
Saturn projects. It is not a complete SCSP, sound engine or emulator; each component covers only the scope it was
validated for.

| Component | Target | What it does |
|---|---|---|
| Attack envelope | `saturn_scsp::attack_envelope` | SCSP attack phase: rate/key-rate scaling, timing, EGHOLD, LPSLNK exit |
| Slot voice | `saturn_scsp::slot_voice` | 32 slots: PCM8/16, loops, interpolation, FM stack, PLFO/ALFO, noise |
| DELAY executor | `saturn_scsp::delay` | the measured DELAY.EXB DSP program profile (header-only) |

`saturn_scsp::scsp` links all three. Interfaces, validation and limitations per component:
[`docs/COMPONENTS.md`](docs/COMPONENTS.md).

All three were developed independently with a clean-room process; see [`docs/PROVENANCE.md`](docs/PROVENANCE.md)
and the records in [`docs/provenance/`](docs/provenance/).

## Build and test

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Seven tests: the attack-envelope vectors, the slot-voice state contract, the four DELAY suites and a consumer check
that uses every public header through the namespaced targets. `-DSATURN_SCSP_SANITIZE=ON` builds with ASan and
UBSan.

The attack-envelope vector test needs the local `vectors/` directory (54 CSV files). It passes all 54 with zero
sample mismatches, including attack-to-decay1 handoff timing on the five applicable vectors. These are Beetle
Saturn/Mednafen observations, not physical hardware measurements, and their redistribution rights have not been
established: they are retained in this private repository for validation and must not be redistributed publicly
until those rights are cleared. Without them the test is skipped. The harness also accepts any directory:
`./build/test_vectors /path/to/vectors`.

## Using it from a game

```cmake
add_subdirectory(path/to/saturn-scsp saturn_scsp)
target_link_libraries(my_game PRIVATE saturn_scsp::slot_voice saturn_scsp::delay)
```

Tests and tools are not built when the library is a subproject. Keep project-specific adapters, sound drivers,
sequence players, register policy, RAM setup, assets and integration code in the game; this repository holds only
reusable SCSP components.

## Attack envelope model summary

For non-instant attacks, the model starts at attenuation level 639 and advances on the measured envelope clock.
Effective attack rates 1–24 use rate-gated steps; rates 25–31 step every envelope tick with rate-dependent shifts.
An effective rate of 32 or above is treated as instant attack. EGHOLD forces the output level to zero while internal
attack progression continues. With LPSLNK, attack ends when the voice reaches its loop; otherwise it ends at level
zero. See the implementation comments and `TASK.md` for the detailed derived model.

Its limitations: the initial level 639 versus 640 is not distinguished by the recorded output ranges; AR 1–4
recordings end before the attack completes, so completion there is extrapolated; several parameter combinations are
model extensions without direct vector coverage; all observations come from Beetle Saturn/Mednafen, not hardware.

## License

The MIT license in `LICENSE` covers this repository's own software and documentation. The slot voice and DELAY
executor carry their own MIT notices (`docs/provenance/LICENSE-slot-voice-MIT`, `docs/provenance/LICENSE-delay-MIT`).
No license covers the reference vectors, any original Sega program, sample or recording; none of those are part of
the library. See [`docs/PROVENANCE.md`](docs/PROVENANCE.md).
