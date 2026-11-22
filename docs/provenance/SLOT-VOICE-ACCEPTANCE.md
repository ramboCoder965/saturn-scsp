# Frozen measured-scope acceptance

The owner directed this freeze after independent approval in the authorized
`reviewer-handoff/q5-acceptance-20261117/README.md`.

* Accepted source commit: `fc77fbbef5532dcc0a1c7ad4b052632a6f141a36`.
* Acceptance tag: `accepted-slot-voice-20261117`, pointing to that source commit.
* Review date: 2026-11-17.

The reviewer approved the signed-Q5 tap-addition correction and requested no
further correction. An additional **48/48 previously unseen probes** passed
without retuning. They varied source/carrier pitches, keys 68/75, MDL 7/15,
six placements including the four-slot collision and bank wrap, and both PCM8
and PCM16 carriers. Six original-shim repetitions qualified capture identity.
These are reviewer-reported results; the acceptance handoff supplies the review
record rather than another local measurement set to rerun.

The reviewer also reproduced 24/24 dynamic and 170/170 prior supplemental
comparisons, 246/259 recording-initialized archive comparisons and 46/259 with
runtime defaults. Both name controls pass. The 688 prior WAVs and twelve
previously passing dynamic WAVs remain byte-identical; exactly the 926 previously
incorrect channel values change to reference-exact values. The regression
rejects the old implementation, and clean-export, unit and UBSan checks pass.

## Preserved limits

Approval covers the measured component and corrected FM behavior. It does not
grant full-engine, DSP, installer or native-integration acceptance. No integration
was performed or authorized. The clean implementation boundary remains in force.

All **13 archive failures remain visible and fully scored**. The inferred common
recording start remains unqualified outside the six previously qualified
captures. Envelope dynamics, RAM contents/mirroring beyond the supplied synthetic
allocation, unmeasured modes and other documented limitations are unchanged.
See [research.md](research.md) and the complete [archive results](results-archive.md).

The source checkpoint is frozen. This acceptance-record update changes only
documentation; the component, adapter, analysis, tests, scoring tools and input
inventory remain identical to the accepted commit. No additional correction,
retuning, measurement generation or integration is part of the freeze.
