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

## Exclusions

No GPL emulator source code, emulator binaries, or unrelated SFIII research
artifacts are part of this package. Do not add them without a separate
provenance and license review.
