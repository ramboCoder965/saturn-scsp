# Reviewed independent executor checkpoint, 2026-11-17

The owner requested preservation of the independently reviewed checkpoint,
including the comparison adapter's output-directory fix. The private review
packet is reviewer-handoff/dsp-executor-review-20261117/. Its manifest SHA-256 is
`1d3c6df86f0c9044c0aba1be92bb50494f7375fed1adad5d5a38979f59558d71`.
Verification checked the exact 12-file set (excluding the manifest itself), every
stored size/hash and all three decompressed replay sizes/hashes. The four current
library sources match the frozen hashes in review.json. The adapter also matches
the reviewer's recorded hash, including `mkdir(parents=True, exist_ok=True)`.
No DSP library source was changed while recording this checkpoint.

Local checkpoint verification also passed the C++17 build and all four unit
checks, and reran all 229 development streams with zero failed cases
(`results/executor-replay/run-004/report.json`). The three rejected two-frame
reproducers returned exit 1/error 5 at step 28 with byte-identical stdout/stderr
to the reviewed logs. Those generated outputs remain under results/.

## Scope and evidence

This is scoped reference acceptance of the frozen original-DELAY profile:
original program and coefficients, ring-length code 2, base 42, explicit retained
initial state and declared counter/pending interventions, supplied 32768-word RAM,
and explicit bus/EXTS inputs. Direct arithmetic/store fixtures use their own
explicit resets. It is not hardware, arbitrary-program/state, final-stereo or
integration acceptance. Existing unsupported modes remain unsupported.

The reviewer reports reproduction of all 229 development streams: 312012 frames,
65828 direct calls and 1937710 memory events, with zero failed cases. New successful
tests cover 41984 complete frames, 8192 direct store calls and 4096 arithmetic
calls, including a continuous counter wrap, endpoint counters, raw RAM, pending
transactions and random raw bus/EXTS inputs. All 207 state containers, actual
memory events (256002 additional events) and applicable final RAM compare exactly.
The reviewer reports identical results under nonrecovering UBSan without findings,
and detection of exactly one deliberately changed expected TEMP bit with exit 1.
These are instrumented reference observations, not physical hardware measurements.

Three exploratory whole-program trials with arbitrary coefficients and address
constants remain rejected. Each passes frame 1 and rejects frame 2 at step 28
with `unsupported_zero_word_state` (error 5). Frame-exit differences after this
rejection reflect whole-frame rollback. Their two-frame reproducers and actual
failed comparison logs remain in the ignored packet. No arbitrary-coefficient
whole-program acceptance is claimed; the zero-word probe request remains open
if scope expands.

## Preservation boundary

The review packet, replay bytes, raw state/RAM, recordings, generated artifacts
and logs remain private and ignored. This checkpoint contains independent source,
tests, instructions, inventory hashes and documentation only. The MIT license
does not cover original resources or vendor manuals. Manual derivations retain
document IDs and page citations; no vendor sample program was imported.

Native integration remains a separate owner-approved step. Explicit state,
input, memory and wet/dry output contracts require separate integration review.
The library continues to use caller-supplied data, with no filename/case/audio
selection of runtime behavior and no expected observations fed into execution.
