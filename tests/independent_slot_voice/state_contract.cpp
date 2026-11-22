#include "slot_voice.hpp"
#include <stdexcept>
#include <iostream>

using namespace independent_scsp;
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
int main() {
    SlotVoice engine({0x7f, 0xff}, 0xffffe);
    // Deliberate wrap at the 20-bit byte-address boundary; absent bytes are zero.
    Registers r{}; r[0] = 0x080f; r[1] = 0xfffe; r[3] = 3;
    r[4] = 31; r[11] = 0xe000;
    engine.key_on(31, r);
    engine.step(); require(engine.slots[31].sample == 32767, "signed big-endian positive PCM");
    engine.step(); require(engine.slots[31].sample == 0, "unmapped RAM must be zero");
    // Explicit measured state belongs to the supplied slot data, including slots
    // never present in the imported LFO examples. No physical-slot table.
    SlotVoice clock({}, 0);
    for (int i = 0; i < 1019; ++i) clock.step();
    require(clock.slots[0].lfo_counter == 0 && clock.slots[31].lfo_counter == 0,
            "inactive clock initial period");
    clock.step();
    require(clock.slots[0].lfo_counter == 1 && clock.slots[31].lfo_counter == 1,
            "inactive slots advance equally");
    r = {}; r[0] = 0x0820; r[3] = 512; r[9] = 28 << 10;
    clock.initialize_lfo(6, 201, 2, 3);
    clock.key_on(6, r);
    for (int i = 0; i < 4; ++i) clock.step();
    require(clock.slots[6].lfo_counter == 201, "key-on must preserve explicit LFO state and hold");
    clock.step(); require(clock.slots[6].lfo_counter == 202, "explicit countdown expiration");
    for (int i = 0; i < 4; ++i) clock.step();
    require(clock.slots[6].lfo_counter == 203, "new frequency applies after retained countdown");
    // Signed 8-bit PCM must sign-extend before gaining its eight low zero bits.
    SlotVoice pcm8({0x80, 0x7f}, 0);
    r = {}; r[0] = 0x0810; r[3] = 2;
    pcm8.key_on(0, r); pcm8.step();
    require(pcm8.slots[0].sample == -32768, "8-bit negative full-scale");
    pcm8.step(); require(pcm8.slots[0].sample == 32512, "8-bit positive full-scale");
    // Verify binary matrix jump against the separately clocked 32-slot path.
    SlotVoice noise_clock({}, 0), noise_jump({}, 0);
    noise_clock.initialize_noise(12345); noise_jump.initialize_noise(12345);
    for (int i = 0; i < 999; ++i) noise_clock.step();
    noise_jump.advance_noise(999 * 32);
    require(noise_clock.noise_state() == noise_jump.noise_state(), "noise jump must agree with slot clocks");
    // The interior fixed-control portions of two independent key-64 triangle
    // recordings bound this mantissa to 1285; combined-gain rounding gives 1284.
    SlotVoice pitch({}, 0);
    r = {}; r[0] = 0x0820; r[3] = 512; r[8] = 0x010a;
    r[9] = (1 << 8) | (2 << 5);
    pitch.key_on(0, r); pitch.initialize_lfo(0, 128, 1000);
    pitch.step(); require(pitch.slots[0].phase == 1285 * 16, "measured negative pitch transfer");
    // A negative fractional coordinate still has integer counter zero. Only
    // the following integer underflow must escape the reverse loop check.
    SlotVoice reverse({}, 0);
    r = {}; r[0] = 0x0840; r[2] = 1; r[3] = 2; r[8] = 512;
    reverse.key_on(0, r);
    for (int i = 0; i < 3; ++i) reverse.step();
    require(!reverse.slots[0].counter_escaped, "reverse fractional crossing is not integer underflow");
    reverse.step(); require(reverse.slots[0].counter_escaped, "reverse integer underflow escapes loop check");
    // An unmeasured physical arrangement exercises explicit inactive-neighbor
    // state. Source 0 -> carrier 3 uses selector 29; only slot 4's phase differs.
    std::vector<std::uint8_t> ram(4096);
    auto put = [&](unsigned sample, unsigned value) {
        ram.at(sample * 2) = std::uint8_t(value >> 8);
        ram.at(sample * 2 + 1) = std::uint8_t(value);
    };
    for (unsigned i = 0; i < 512; ++i) put(i, 64);
    for (unsigned i = 0; i < 8; ++i) put(1024 + i, i * 1000);
    SlotVoice neighbor_a(ram, 0), neighbor_b(ram, 0);
    r = {}; r[0] = 0x0820; r[3] = 512;
    neighbor_a.key_on(0, r); neighbor_b.key_on(0, r);
    r[1] = 2048; r[7] = (9 << 12) | (29 << 6) | 29;
    neighbor_a.key_on(3, r); neighbor_b.key_on(3, r);
    neighbor_b.slots[4].phase = 1024;
    neighbor_a.step(); neighbor_b.step();
    neighbor_a.step(); neighbor_b.step();
    require(neighbor_a.slots[3].sample == 1968 && neighbor_b.slots[3].sample == 2937,
            "FM upper tap must depend on supplied neighbor state, including unseen slots");
    // A pending source-0 write collides with carrier 4's selector-60 read.
    // Distinct source values also check this ordering after startup, so a
    // first-two-frame override cannot substitute for the bank read/write rule.
    // The carrier ramp distinguishes address choices without window trimming.
    for (unsigned i = 0; i < 8; ++i) put(i, 64 * (i + 1));
    SlotVoice collision(ram, 0), following(ram, 0);
    r = {}; r[0] = 0x0820; r[3] = 512;
    collision.key_on(0, r); following.key_on(0, r);
    r[1] = 2048; r[7] = (9 << 12) | (60 << 6) | 60;
    collision.key_on(4, r);
    r[7] = (9 << 12) | (59 << 6) | 59;
    following.key_on(5, r);
    collision.step(); following.step();
    require(collision.slots[4].sample == 0, "four-slot read must precede pending write in first bank");
    require(collision.sound_stack[0] == 63, "pending write must commit during the colliding slot");
    require(following.slots[5].sample == 968, "following slot must see the committed write");
    collision.step();
    require(collision.slots[4].sample == 1000, "four-slot read must precede pending write in second bank");
    require(collision.sound_stack[32] == 127, "second bank pending write must commit the next source value");
    collision.step();
    require(collision.slots[4].sample == 2968, "subsequent read must see the prior bank write");
    collision.step();
    require(collision.slots[4].sample == 4968, "second bank read must retain its older dynamic source value");
    collision.step();
    require(collision.slots[4].sample == 6968, "four-slot collision ordering must continue after startup");
    // The dynamic handoff reaches modulation 32760 in signed Q5. Carries from
    // each phase fraction must wrap inside that word before integer extraction;
    // the upper tap's final +1 sample is outside the word. Distinct guard values
    // distinguish these operations from wrapping both final sample offsets.
    std::vector<std::uint8_t> guards(8192 * 2);
    auto guard = [&](unsigned index, unsigned value) {
        guards.at(index * 2) = std::uint8_t(value >> 8);
        guards.at(index * 2 + 1) = std::uint8_t(value);
    };
    guard(2048 - 1024, 1000); guard(2048 - 1023, 2000);
    guard(2048 + 1023, 8000); guard(2048 + 1024, 10000);
    guard(2048 + 1025, 11000);
    auto tap_boundary = [&](unsigned own_phase, unsigned next_phase) {
        SlotVoice voice(guards, 0);
        Registers carrier{}; carrier[0] = 0x0820; carrier[1] = 4096;
        carrier[3] = 512; carrier[7] = (12 << 12) | (8 << 6) | 8;
        voice.key_on(0, carrier);
        voice.slots[0].phase = own_phase;
        voice.slots[1].phase = next_phase;
        voice.sound_stack[8] = 8190;
        voice.step(); return voice.slots[0].sample;
    };
    require(tap_boundary(13312, 990) == 6062, "lower Q5 carry must wrap independently of upper tap");
    require(tap_boundary(13312, 13568) == 1562, "both Q5 carries must wrap before extraction");
    require(tap_boundary(0, 13568) == 3500, "upper Q5 carry must wrap independently of lower tap");
    require(tap_boundary(0, 990) == 9500, "upper final +1 sample must remain outside Q5 word wrap");
    std::cout << "state contract passed\n";
}
