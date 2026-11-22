# SFIII sound work inventory

Inventory performed 2026-11-21 before integration. Sources reviewed in the SFIII
native sound-engine documentation, provenance review and closeout, independent
component acceptance records, integration review, tests and build manifests.
No SFIII files are modified by this library integration.

## Reusable component candidates

| Area | Status in SFIII research | Validation recorded there | Provenance and decision |
|---|---|---|---|
| Attack envelope | Already implemented in this repository | 54 local reference CSVs pass; emulator observations, not hardware measurements | Independently authored here from clean-room measurements. Keep as-is. |
| Slot voice: PCM8/PCM16 reads, addressing, forward/reverse/alternating loops, interpolation | Independent replacement developed and frozen at `fc77fbbef5532dcc0a1c7ad4b052632a6f141a36`; SFIII integration includes a documented controls patch | Acceptance record reports 48/48 unseen probes exact; 24/24 dynamic and 170/170 supplemental comparisons reproduced; archive 246/259 with 13 retained failures. SFIII integration review independently rebuilt/tests and reports 48/48 former holdouts exact | MIT; clean-room component, source hashes and patch preserved. Suitable, with limits documented in upstream acceptance. |
| FM synthesis and chains | Part of the same slot-voice component: stack taps, delayed writes and signed-Q5 correction | Same accepted measured scope; 48/48 new probes, with documented archive misses and unqualified inferred initialization outside six captures | MIT independent component. Suitable; do not represent as complete FM or hardware acceptance. |
| Hardware LFO / modulation and noise | Part of same slot-voice component: PLFO/ALFO, clock, noise state and explicit initialization hooks | Included in slot voice comparisons; no separate full hardware acceptance. Prior SFIII audit reports LFO mismatch in the replaced legacy implementation | MIT independent component. Suitable only at component's tested scope; envelope and driver modulation laws are not part of it. |
| DSP effects | Independent DELAY executor; supports the measured DELAY.EXB profile, not arbitrary SCSP programs | Four component tests; 244 replay streams, 207 state containers compared at available boundaries, exact replay recorded; nonrecovering UBSan clean; reviewed acceptance. Restrictions reject unsupported modes/controls/states | MIT clean-room executor. Suitable with explicit limited-profile API and limitations. No other effects or generic DSP claim. |
| Registers and sound RAM | SFIII driver and adapter decode sequence banks, allocate voices, transform registers, own RAM and initialize DSP state | Extensive game-specific integration/replay tests; native integration review covers its explicit bridge policy | Game/driver adapter material, not a standalone chip library. Do not port it. The slot component accepts register words and caller RAM. |
| Envelope beyond attack | SFIII has measured/implemented decay/release and driver envelope staging in the sequence player; independent slot component intentionally has no envelope generator | SFIII sequence/audio suites and render comparisons; only attack vectors are in this repository | Driver and game policies are not portable evidence for a complete envelope model. Keep only this repo's independently validated attack component. |

## Exclusions and provenance boundary

The 2026-11-15 SFIII provenance audit found high/medium-high implementation-
expression similarity risks in the former wave/FM/stack/LFO/noise renderer and
former DSP interpreter. Those historical SFIII implementations, emulator source,
and emulator-derived helpers are excluded. SFIII's sequence parser, sound driver,
bank assets, game-specific register setup, audio captures, ROM/disc resources,
reference binaries and serialized measurement packets are also excluded.

The accepted slot voice and DELAY executor are separately documented MIT
clean-room research components. Port only their source, component tests,
MIT notices, and provenance/limitations records. Do not port SFIII integration
adapters or observations. In particular, this library's existing vectors remain
local validation data whose redistribution rights are not established.

## Integration selection

Integrate the source and component regression tests for the frozen slot voice
and DELAY profile as standalone C++17 targets. Preserve their original APIs and
namespaces. Keep SFIII-specific driver, sequencer, envelope bridge, register
policy and RAM initialization out of the library. The DELAY component remains a
bounded profile executor, not a full SCSP DSP. No register-file bus, complete
voice allocator, sound RAM controller, decay/release envelope, or game audio
pipeline was independently accepted for extraction.

Reference records: `native/docs/native/sound-provenance-review-20261115.md`,
`native/docs/native/sound-provenance-closeout-20261117.md`,
`native/docs/native/independent-sound-review-20261117.md`,
`native/native/third_party/independent_slot_voice/ACCEPTANCE.md`, and
`native/native/third_party/independent_delay/{EXECUTOR.md,EXECUTOR-REVIEW.md,PROVENANCE.json}`
in the SFIII checkout. Acceptance figures above are those documented there; this
inventory is not a fresh execution of SFIII's private reference replays.
