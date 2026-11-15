# Independent Sega Saturn SCSP Attack Envelope Implementation

## Objective

Develop an independent C++ implementation of the Sega Saturn
SCSP attack-envelope generator.

The implementation must be derived from observable behavior
recorded in the supplied test vectors.

Do not consult existing emulator implementations.

## Available measurements

The vectors/ directory contains 54 CSV files generated from
controlled Sega Saturn sound-chip experiments.

The recordings were produced using Beetle Saturn, which is
based on Mednafen.

These are reference-emulator measurements, NOT verified
physical Saturn hardware measurements.

Each experiment used a constant +32767 16-bit sample,
with total level (TL) set to zero, so changes in output
reflect the volume envelope.

All 54 recordings share the same sample-counter phase at
key-on.

Each CSV contains:

first,last,out,vmin,vmax

- first: first sample offset from key-on, inclusive.
- last: last sample offset in the run, inclusive.
- out: observed output value.
- vmin: minimum compatible 10-bit envelope level.
- vmax: maximum compatible 10-bit envelope level.

The vmin/vmax ranges were inferred from an independently
prepared output-level model. They are not direct per-sample
measurements of the internal hardware envelope.

The measurements cover:

- Attack rates AR 1 through 31.
- AR 0.
- Key-rate scaling.
- Instant-attack threshold.
- EGHOLD behavior.
- LPSLNK behavior.

Attack rates 1 through 4 have partial recordings because
they do not finish within the 80,000-sample measurement window.

All 54 measurements passed the original extraction checks.

## Hardware background

The SCSP uses a 10-bit envelope level and integer-based
envelope progression.

Relevant concepts include:

- AR: attack rate.
- KRS: key-rate scaling.
- Octave-dependent rate behavior.
- EGHOLD: envelope hold behavior.
- LPSLNK: loop-start-linked envelope behavior.

The goal is to reproduce the observed envelope progression,
including the exact sample timing of level changes.

## Required interface

Implement an independent C++ component supporting the
equivalent of:

start(ar, krs, octave)

step(sample_count, in_loop)

The step operation must expose:

- Current envelope level.
- Whether the envelope is still attacking.

You may propose a more suitable C++ interface if needed,
but preserve these capabilities.

## Implementation restrictions

DO NOT:

- Read Mednafen source.
- Read Beetle source.
- Read Ymir source.
- Read MAME source.
- Read MiSTer source.
- Read the existing Shining Force III native implementation.
- Access previous Gemini/Antigravity session memories.
- Search the internet for existing SCSP implementations.
- Copy or translate any existing emulator implementation.

Only use the supplied vectors and this task description.

You may independently derive mathematical relationships,
construct lookup tables, and write new C++ algorithms.

## Required work

1. Inspect and characterize the supplied CSV measurements.
2. Derive an envelope progression model independently.
3. Explain the mathematical model.
4. Implement the model in standalone C++.
5. Create a standalone test harness.
6. Validate against all 54 vectors.
7. Investigate edge cases and incomplete measurements.
8. Document remaining uncertainty.

Do not hardcode prerecorded envelope sequences as a substitute
for implementing the envelope generator.

Do not modify files outside this workspace.

## Deliverables

- Independently written C++ implementation.
- Header defining the public interface.
- Standalone tests.
- Build instructions.
- Numerical validation results.
- Brief explanation of the derived algorithm.
- Documentation of unresolved limitations.

Do not integrate the implementation into the original project.

The final implementation will be reviewed and integrated
separately.
