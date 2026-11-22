# Standalone DELAY executor contract

The independently written C++17 interface is include/delay_executor.hpp. It
includes only standard C++ and the new resource/parameter/arithmetic helpers in
this workspace. The MIT license covers this independent source and documentation;
it grants no rights over private original resources, recordings or SEGA manuals.
The CMake interface target delay_dsp aliases delay_resource for existing users.

## Inputs, state and memory

Use load_resource plus interpret_parameters for the supplied original resource,
or provide Parameters explicitly. Program words are numeric 64-bit storage words;
coefficients are right-aligned raw 13-bit words; address constants are 16-bit word
offsets. The lossless Resource retains opaque name/header/remaining address bytes.
The executor does not interpret those bytes or identify a program by name.

State contains sixteen raw 32-bit mixer containers, sixteen raw 16-bit effect returns,
128 TEMP containers, 32 memory-input containers, explicit working latches,
counter, pending address/read/write values, external inputs and ring codes.
TEMP/MEMS/read-value data use canonical sign-extended 24-bit representation in
their 32-bit containers. Result latch uses zero-extended raw 26-bit representation.
Initial bits come only from the caller. There is no automatic initialization of
recorded church history or RAM. Serialization field names/byte layout belong
only in the test adapters; the component knows none of their packet offsets.

WordMemory declares a first logical word address, native `uint16_t` values and a
count. Address units are explicit logical 16-bit words. Adapters must translate
their serialized byte order/address scheme; the current reference adapter uses
its observed `uint16_t` array indices. Reads or writes outside the provided range
return unavailable_memory. No unknown RAM is synthesized as zero, and raw zero
in a provided image is not assumed to decode to silence.

## Execution and failures

process_frame accepts explicit sixteen-word mixer and two-word external input
vectors, performs 128 program calls, updates the measured ring counter and returns
the sixteen raw effect words plus exact memory completions. Calls represent
frames at sample_rate=44100. DSP execution leaves mixer containers holding that
call's inputs; input refresh/clearing between frames is the caller's job.
The component does not mix wet/dry stereo, pan, scale host volume or emit WAVs.

process_instruction executes only the selected raw program word and does not
decrement the frame counter. This interface supports controlled step probes;
no program-position-specific synthesis behavior is selected by the step number.

Both APIs return Execution. Callers must inspect error/operator bool before
using returned effect data. Errors identify the failed step and, for unsupported
set bits, the mask. There is no silent pass-through, muted success or reference
lookup fallback. State and RAM remain unchanged on failure. Completed effects
are valid only on success. An optional const-state Observer can inspect tentative
entry/step states; observations and event records from a failed transaction are
tentative, not committed RAM changes.

Transactions use fixed arrays with capacity 128 events/writes and no per-frame
dynamic allocation. Earlier tentative writes are visible to later reads within
the frame. All writes and the updated state commit together after success.
Physical cycle timing and real-time performance are not claimed by this API.

## Supported behavior and explicit limits

The component supports the measured instruction combinations needed by the
supplied DELAY program. It is not a complete SCSP DSP implementation. See
TARGETED-DERIVATION.md for the supporting measurements and manual page citations.

* TEMP read/write addressing uses the explicit counter modulo 128. Coefficient
  selection, signed 24-bit by signed 13-bit arithmetic, floor reduction by 4096 and raw 26-bit
  result wrap are supported.
* Default signed 24-bit saturation feeds TEMP, high 16-bit effect stores and the inferred
  default memory encoding. Default read conversion is tested for all 65536 words.
* MEMS selectors 0..3 and MIXS selectors 32/33 are supported. Other input selectors
  are rejected even when a particular fixture would happen to return zero.
* Y-mode 1 uses coefficients. Mode 0 is supported only with zero fraction and Y
  latches; nonzero alternatives and modes 2/3 are rejected. This restriction avoids
  inventing unmeasured fraction/Y-slice semantics.
* Ring-length code 2 and counter values 0..32767 are supported, with modulo 32768
  frame decrement. Other counter geometries are rejected. Ring base remains
  explicit data and uses documented 4096-word units; unknown accesses still fault.
* Entering pending reads or writes complete from their entering address/value.
  MEMS stores use the old read latch. New requests survive into the next call.
  Both entering pending flags or both new request flags together are rejected.
* The raw set-bit mask admits fields 0,2..6,9..14,16..17,24..30,32..43,45..62,
  subject to the selector/mode checks above. Unknown set bits, address modification,
  TABLE, nondefault shift/store, non-floating conversion, fraction/address/Y loads
  and nonzero negation controls are rejected explicitly.
* An all-zero word is supported only when it entails no visible state work in
  the measured profile: TEMP source/result are zero, selected input and computed
  address already match their latches, and no transaction is pending. Otherwise
  unsupported_zero_word_state is returned. Reference optimization of unobserved
  work is not asserted to be a hardware NOP.
* Invalid raw result/coefficient widths and noncanonical narrow state are errors.
  An oversized or unknown memory range is not an implicit alternate memory mode.

Unsupported behavior is not inferred from filenames, case labels or target audio.
No source/resource bytes, RAM or recordings are embedded. The execution library
never reads a reference observation; that is solely the comparison adapter's job.

## Verification boundary

Autonomous replay compares all 207 measured DSP state containers at each available
boundary, all memory event sequences and final RAM. State is restored once per
full run, not between samples or instructions; only explicit per-frame external
inputs are supplied later. Independent synthetic fixtures reset exactly as their
experiment specifies. The exhaustive read sweep consists of independent resets.

Development evidence currently covers 312012 complete frames, 65828 direct calls,
1937710 memory events and 229 streams. Strict build, four unit checks and full
UBSan replay pass. The intentional expected-bit negative control fails exactly
as required. Reports and failed comparisons remain private under results/.
The frozen original-DELAY profile subsequently passed scoped independent reviewer
acceptance; see EXECUTOR-REVIEW.md for the verified packet identity and results.
Integration and cross-platform qualification remain separate and have not occurred.
No acceptance of arbitrary programs, states, unused modes or original hardware is
implied by these comparisons.
