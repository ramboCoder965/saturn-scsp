# Provenance and licensing

## Implementation

The SCSP attack-envelope implementation, tests, build files, and documentation
were developed independently by the repository owner with Claude Opus 5.5
assistance. Development used a clean-room process: the behavior was derived
from supplied measurements and the task specification, without copying,
translating, or consulting emulator implementation source code.

The MIT license applies only to the independently authored software and
documentation. It does not cover third-party data or materials.

## Reference vectors

The 54 CSV files in `vectors/` are observations recorded from Beetle Saturn,
which is based on Mednafen. They are emulator observations, not measurements
from physical Sega Saturn hardware. The task notes describe the extraction
format and experimental setup.

The redistribution rights and license for these CSV observations have not
been established by this repository. They are not automatically MIT-licensed
because the implementation is independently authored. They are retained in
this private repository for validation, but must stay out of any public
release until redistribution is cleared. Pass their directory to
`test_vectors` when running the validation suite.

## Slot voice and DELAY executor (added 2026-11-21)

Both components were developed as separate MIT clean-room research during the
Shining Force III work, reviewed and frozen on 2026-11-17, and copied here from
the SFIII native snapshot. Their records are kept unchanged in
[`provenance/`](provenance/):

* Slot voice: frozen source `fc77fbbef5532dcc0a1c7ad4b052632a6f141a36`, MIT
  notice `LICENSE-slot-voice-MIT`, acceptance record
  `SLOT-VOICE-ACCEPTANCE.md`, hashes in `SLOT-VOICE-PROVENANCE.json`. The copy
  here is SFIII's native version: the frozen source plus `NATIVE-CONTROLS.patch`
  (explicit envelope attenuation, sound-direct bypass and LFO gain inputs whose
  defaults reproduce the frozen behaviour).
* DELAY executor: source `05ea0cc45530885d9ebf29d6cc1aa9c7f40753c4`, MIT notice
  `LICENSE-delay-MIT`, contract `DELAY-EXECUTOR.md`, review
  `DELAY-EXECUTOR-REVIEW.md`, hashes in `DELAY-PROVENANCE.json`. Unmodified.

Checked when consolidating (2026-11-21): all 18 copied files match the SHA-256
values in those manifests; reversing `NATIVE-CONTROLS.patch` reproduces the
frozen upstream hashes of `slot_voice.cpp` and `slot_voice.hpp`; the sources
include only the C++ standard library and their own headers; no emulator or
GPL material was found in them. The component sources are not edited in this
repository; only build files, the consumer test and documentation were added.

These components are the replacements for the former SFIII wave/FM/LFO/noise
renderer and DSP interpreter, which the 2026-11-15 SFIII provenance audit
flagged for expression similarity to emulator source. Those former
implementations, SFIII's sound driver and adapters, game data, captures and
reference packets are excluded and must not be added here.

## Exclusions

No GPL emulator source code, emulator binaries, or unrelated SFIII research
artifacts are part of this package. Do not add them without a separate
provenance and license review.
