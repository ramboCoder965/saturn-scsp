# Components, validation and limitations

Three independently developed components, consolidated 2026-11-21 from this repository and the Shining Force III
(SFIII) sound work. This is a consolidation: no new SCSP research was done for it. Every scope statement below comes
from the components' own records (`docs/provenance/`, `TASK.md`, `docs/PROVENANCE.md`); nothing is widened here.

| Target | Namespace | Header | Kind |
|---|---|---|---|
| `saturn_scsp::attack_envelope` | `scsp` | `<scsp_attack_envelope.h>` | static library |
| `saturn_scsp::slot_voice` | `independent_scsp` | `<independent_slot_voice/slot_voice.hpp>` | static library |
| `saturn_scsp::delay` | `delay_research` | `<independent_delay/delay_executor.hpp>` (+ `delay_resource.hpp`, `delay_parameters.hpp`, `delay_arithmetic.hpp`) | header-only |
| `saturn_scsp::scsp` | | all of the above | interface |

The original APIs and namespaces are kept unchanged; the component sources are byte-identical to their provenance
records (hashes in `docs/provenance/*-PROVENANCE.json`). Only build files, a consumer test and documentation are
new.

## Using it from a game (SFIII, Astal)

```cmake
add_subdirectory(path/to/saturn-scsp saturn_scsp)   # tests and tools stay off in a subproject
target_link_libraries(my_game PRIVATE saturn_scsp::slot_voice saturn_scsp::delay)
```

Options: `SATURN_SCSP_BUILD_TESTS`, `SATURN_SCSP_BUILD_TOOLS` (default on only at top level),
`SATURN_SCSP_SANITIZE` (ASan + UBSan, GCC/Clang). C++17.

Game-specific work stays in the game: sequence/bank parsing, the sound driver, voice allocation, register policy,
sound-RAM layout and initialisation, the decay/release envelope and driver modulation, mixing to the host output,
and every asset. The library takes register words, caller-owned RAM and explicit state; it reads no files except in
the optional render tool.

## Attack envelope (`scsp::AttackEnvelope`)

**Supports:** the SCSP attack phase: attack rate with key-rate scaling, envelope-clock sample timing, EGHOLD output
behaviour, LPSLNK phase exit, the attack-to-decay-1 handoff timing. Instant attack for effective rates of 32 and up.

**Validation (run 2026-11-21 on this branch):** 54/54 local reference vectors, zero sample mismatches
(`scsp_attack_vectors`; also under ASan/UBSan). The vectors are Beetle Saturn / Mednafen observations, not hardware
measurements, and their redistribution rights are not cleared (kept private; the test is skipped without them).

**Limits:** initial level 639 vs 640 is not distinguished by the data; AR 1-4 completion is extrapolated; several
parameter combinations are model extensions without direct vector coverage; no physical-hardware evidence. Decay,
sustain and release are not part of this component.

## Slot voice (`independent_scsp::SlotVoice`)

**Supports:** 32 slots rendered from caller-supplied sound RAM: PCM8/PCM16 reads, addressing, forward / reverse /
alternating loops, interpolation, the FM sound stack and chains (stack taps, delayed writes, signed-Q5 correction),
hardware PLFO/ALFO with explicit counter initialisation, and the noise generator with explicit state. `step()` gives
one stereo frame. The SFIII native extension (`FrameControls`: per-slot envelope attenuation, sound-direct bypass,
LFO gain) is included; its defaults reproduce the frozen component exactly. The patch itself is preserved as
`docs/provenance/NATIVE-CONTROLS.patch` (reversing it gives the frozen upstream hashes).

**Validation:**
* Run 2026-11-21: the component's state-contract test (`slot_voice_state_contract`), also under ASan/UBSan; the
  consumer check.
* Recorded at acceptance (2026-11-17, frozen source `fc77fbb`, not re-run here because the reference packets are
  SFIII-private): 48/48 previously unseen probes exact; 24/24 dynamic and 170/170 supplemental comparisons;
  246/259 recording-initialised archive comparisons; 46/259 with runtime defaults. SFIII's integration review
  rebuilt it and reported the 48 former holdouts exact.

**Limits:** no envelope generator (the caller supplies attenuation through `FrameControls`); the 13 archive misses
remain; the inferred common recording start is unqualified outside six captures; RAM outside the supplied span is
zero, mirroring is not modelled; FM/loop-escape details are marked provisional in the source; unmeasured modes are
unsupported. Acceptance covers the measured component only, not a complete SCSP or hardware.

## DELAY executor (`delay_research::process_frame`)

**Supports:** the measured DELAY.EXB DSP program profile: 128 program steps per 44.1 kHz frame over explicit state
(mixers, effect returns, TEMP, MEMS, latches, ring counter) and caller-owned word RAM; ring-length code 2;
transactional memory events. Unsupported words, modes, selectors and states are rejected with an error (state and
RAM unchanged); there is no silent pass-through. The program resource itself is not included and never embedded.

**Validation:**
* Run 2026-11-21: the component's four suites (`delay_arithmetic`, `delay_parameters`, `delay_resource`,
  `delay_executor`), also under ASan/UBSan; the consumer check.
* Recorded at review (2026-11-17, source `05ea0cc`, private replay packets not re-run here): 229 development
  streams (312,012 frames) with zero failures; 207 state containers and all memory events exact; nonrecovering
  UBSan clean. SFIII later recorded 244 replay streams.

**Limits:** a bounded profile, not a general SCSP DSP: only MEMS 0-3 / MIXS 32-33 inputs, Y-mode 1 (mode 0 only with
zero fraction/Y), ring-length code 2; address modification, TABLE, nondefault shift/store and other controls are
rejected; arbitrary programs are rejected (three trials fail at frame 2, step 28). No stereo mixing, no timing claim,
no hardware acceptance.

## Not in the library

No register-file bus, sound-RAM controller, voice allocator, decay/release envelope, general DSP or complete sound
engine was independently accepted. SFIII's driver/adapters are game policy and stay there. The former SFIII
renderer and DSP interpreter (flagged in the 2026-11-15 provenance audit) and all emulator material are excluded.
These gaps are documented, not open research tasks: new SCSP research starts only when a game hits a concrete
blocker.
