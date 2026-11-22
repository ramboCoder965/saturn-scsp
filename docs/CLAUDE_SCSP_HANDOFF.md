# SCSP integration handoff

Date: 2026-11-21. This handoff records the inventory and the limited work done
before the owner asked to stop development. No SFIII repository files were
changed.

## SFIII components found

| Component | Status and evidence in SFIII | Provenance assessment |
|---|---|---|
| SCSP slot voice: PCM8/16 playback, address/loop modes, interpolation, FM stack/chains, hardware PLFO/ALFO, noise | Independently researched replacement accepted at `fc77fbbef5532dcc0a1c7ad4b052632a6f141a36`; acceptance records 48/48 previously unseen probes exact, plus prior comparison totals. SFIII integration review reports 48/48 former holdouts exact. Thirteen recording-initialized archive mismatches remain; runtime defaults were 46/259 exact. | Component and integration snapshot identify MIT clean-room source, source hashes, and the SFIII controls patch. Acceptance is limited to measured scope; no whole-engine/hardware claim. The predecessor SFIII renderer was flagged as emulator-expression-derived risk and must not be copied. |
| DELAY DSP profile | Independent executor for the measured DELAY.EXB program, with four unit suites. SFIII records 244 replay streams, 207 state containers compared at available boundaries, UBSan clean, scoped reviewer acceptance. | MIT clean-room implementation with manifest and source hashes. Supports a constrained program profile; unsupported controls, modes, states, coefficient behavior and arbitrary programs remain out of scope. The former SFIII DSP interpreter was flagged for provenance risk. |
| Attack envelope | This repository's existing independent model; SFIII separately integrated a clean-room attack model derived from measurements. | Independently authored clean-room work. This repo reports 54/54 local emulator-observation vectors passing, but they have not been rerun in this task and their redistribution rights remain uncleared. No physical-hardware claim. |
| Decay/release, driver envelope, velocity/TL/pitch/pan, sequence timing, voice allocation | Implemented/measured within the SFIII sequence player and driver path; game-specific adapters and broad sound comparisons exist. | These are driver/game policy and integration, not accepted standalone SCSP components. Some derive from reverse engineering Sega's sound driver; no port was attempted. |
| Register handling and sound RAM | SFIII adapters parse sequences/banks, allocate and configure slots, own sample RAM, and translate DSP state/RAM. | Game/driver-specific policies. Some adapter source has separate provenance review; it is not a standalone register-file or RAM-controller component. Do not copy without a separate source and licensing audit. |
| General SCSP DSP, other effects, complete sound engine | Not established. DELAY is a bounded profile, not a general DSP. | No accepted general implementation found. |

The 2026-11-15 SFIII provenance audit documented high or medium-high expression
similarity concerns in the former wave/FM/stack/LFO/noise path and former DSP
interpreter, after prior exposure to emulator source. Emulator code, binaries,
and those historical implementations are excluded. SFIII game sequences, banks,
captures, reference packets, ROM/disc data and game logic are also excluded.
The candidate standalone slot and DELAY components are separately documented
MIT research with independent source hashes and scoped reviews. Supporting
records were copied into the uncommitted `docs/provenance/` directory.

## Work in this repository

Completed: wrote `docs/SFIII_INVENTORY.md` before copying candidate implementation
files; copied the SFIII snapshot's slot voice source, native controls extension,
state-contract test, DELAY headers and four component tests, MIT notices, and
provenance/acceptance records into this checkout.

Not completed: no CMake changes, public API integration, README edits, new
library-level regression wiring, build, test, sanitizer run, commit of component
files, or push. These copied files are unvalidated in this repository and remain
uncommitted. Their locations are `include/independent_{slot_voice,delay}/`,
`src/independent_slot_voice*.cpp`, `tests/independent_{slot_voice,delay}/`, and
`docs/provenance/`.

## Test report

No tests or build were run by this task. The current repo's README reports 54/54
attack reference vectors passing historically; this result was not rerun.
SFIII's referenced integration records report their scoped results above; they
are historical evidence, not tests run against this checkout. There are no
newly observed test failures or mismatches. Known recorded slot-voice misses:
13/259 recording-initialized archive cases and only 46/259 exact with runtime
defaults. DELAY remains profile-limited and rejects unsupported cases.

## Handoff state

The branch commit contains only the completed inventory and this handoff. All
copied component code/tests/provenance files remain uncommitted for Claude's
review. No merge to `main` and no push were performed. The existing origin points
to the private `ramboCoder965/saturn-scsp` repository; its visibility was not
changed.
