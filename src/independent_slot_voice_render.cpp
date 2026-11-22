#include "slot_voice.hpp"
#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
// Small, independently written JSON reader for the adapter, not the component.
struct Json {
    enum Kind { Null, Boolean, Number, String, Array, Object } kind = Null;
    std::string scalar;
    std::vector<Json> array;
    std::map<std::string, Json> object;
    const Json& at(const std::string& key) const { return object.at(key); }
    unsigned number() const {
        if (kind != Number || scalar.empty() || scalar[0] == '-') throw std::runtime_error("expected nonnegative integer");
        std::size_t end = 0; auto n = std::stoull(scalar, &end);
        if (end != scalar.size() || n > 0xffffffffu) throw std::runtime_error("integer out of range");
        return unsigned(n);
    }
    unsigned hex() const {
        if (kind != String || scalar.empty()) throw std::runtime_error("expected hex string");
        std::size_t end = 0; auto n = std::stoull(scalar, &end, 16);
        if (end != scalar.size() || n > 0xffffffffu) throw std::runtime_error("hex out of range");
        return unsigned(n);
    }
};
class Parser {
    const std::string& text; std::size_t pos = 0;
    void whitespace() { while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos]))) ++pos; }
    char take() { if (pos == text.size()) throw std::runtime_error("truncated JSON"); return text[pos++]; }
    void expect(char c) { whitespace(); if (take() != c) throw std::runtime_error("invalid JSON punctuation"); }
    std::string string() {
        expect('"'); std::string s;
        for (;;) {
            char c = take(); if (c == '"') return s;
            if (static_cast<unsigned char>(c) < 32) throw std::runtime_error("JSON control character");
            if (c == '\\') {
                c = take();
                switch (c) {
                case '"': case '\\': case '/': break;
                case 'b': c = '\b'; break; case 'f': c = '\f'; break;
                case 'n': c = '\n'; break; case 'r': c = '\r'; break; case 't': c = '\t'; break;
                case 'u': {
                    unsigned code = 0;
                    for (int i = 0; i < 4; ++i) {
                        char h = take(); unsigned d;
                        if (h >= '0' && h <= '9') d = unsigned(h - '0');
                        else if (h >= 'a' && h <= 'f') d = unsigned(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') d = unsigned(h - 'A' + 10);
                        else throw std::runtime_error("invalid unicode escape");
                        code = code * 16 + d;
                    }
                    if (code >= 0xd800 && code <= 0xdfff) throw std::runtime_error("surrogate escapes unsupported");
                    if (code < 128) s += char(code);
                    else if (code < 2048) { s += char(0xc0 | code >> 6); s += char(0x80 | (code & 63)); }
                    else { s += char(0xe0 | code >> 12); s += char(0x80 | ((code >> 6) & 63)); s += char(0x80 | (code & 63)); }
                    continue;
                }
                default: throw std::runtime_error("invalid JSON escape");
                }
            }
            s += c;
        }
    }
    Json value(unsigned depth) {
        if (depth > 64) throw std::runtime_error("JSON nesting limit");
        whitespace(); if (pos == text.size()) throw std::runtime_error("missing JSON value");
        Json v;
        if (text[pos] == '"') { v.kind = Json::String; v.scalar = string(); }
        else if (text[pos] == '[') {
            v.kind = Json::Array; ++pos; whitespace();
            if (pos < text.size() && text[pos] != ']') for (;;) {
                v.array.push_back(value(depth + 1)); whitespace();
                if (pos == text.size() || text[pos] != ',') break;
                ++pos;
            }
            expect(']');
        } else if (text[pos] == '{') {
            v.kind = Json::Object; ++pos; whitespace();
            if (pos < text.size() && text[pos] != '}') for (;;) {
                auto key = string(); expect(':');
                if (!v.object.emplace(key, value(depth + 1)).second) throw std::runtime_error("duplicate JSON key");
                whitespace(); if (pos == text.size() || text[pos] != ',') break;
                ++pos;
            }
            expect('}');
        } else {
            auto begin = pos;
            while (pos < text.size() && text[pos] != ',' && text[pos] != ']' && text[pos] != '}' && !std::isspace(static_cast<unsigned char>(text[pos]))) ++pos;
            v.scalar = text.substr(begin, pos - begin);
            if (v.scalar == "true" || v.scalar == "false") v.kind = Json::Boolean;
            else if (v.scalar == "null") v.kind = Json::Null;
            else {
                // Unknown metadata may contain signed integers. Unsigned
                // register/state accessors validate their own numeric domain.
                v.kind = Json::Number;
                std::size_t digit = !v.scalar.empty() && v.scalar[0] == '-' ? 1 : 0;
                if (digit == v.scalar.size()) throw std::runtime_error("invalid JSON number");
                if (v.scalar[digit] == '0' && digit + 1 != v.scalar.size()) throw std::runtime_error("leading zero in JSON number");
                for (; digit < v.scalar.size(); ++digit)
                    if (!std::isdigit(static_cast<unsigned char>(v.scalar[digit]))) throw std::runtime_error("invalid JSON integer");
            }
        }
        return v;
    }
public:
    explicit Parser(const std::string& source) : text(source) {}
    Json parse() { auto v = value(0); whitespace(); if (pos != text.size()) throw std::runtime_error("trailing JSON"); return v; }
};
std::string read(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open input: " + path);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
void word(std::ostream& out, unsigned n, unsigned bytes) {
    for (unsigned i = 0; i < bytes; ++i) out.put(char((n >> (8 * i)) & 255));
}
void write_wav(const std::string& path, const std::vector<independent_scsp::Frame>& data, unsigned offset, unsigned frames) {
    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("cannot open output");
    out.write("RIFF", 4); word(out, frames * 4 + 36, 4); out.write("WAVEfmt ", 8);
    word(out, 16, 4); word(out, 1, 2); word(out, 2, 2); word(out, 44100, 4);
    word(out, 176400, 4); word(out, 4, 2); word(out, 16, 2);
    out.write("data", 4); word(out, frames * 4, 4);
    for (unsigned i = offset; i < offset + frames; ++i) {
        word(out, std::uint16_t(data[i].left), 2); word(out, std::uint16_t(data[i].right), 2);
    }
    if (!out) throw std::runtime_error("output write failed");
}
}
int main(int argc, char** argv) {
    try {
        std::map<std::string, std::string> args;
        for (int i = 1; i < argc; i += 2) {
            if (i + 1 >= argc) throw std::runtime_error("argument needs a value");
            std::string key = argv[i];
            if (key != "--probe" && key != "--sample-ram" && key != "--output"
                && key != "--recording-preroll" && key != "--preroll-to-recording")
                throw std::runtime_error("unknown argument");
            if (!args.emplace(key, argv[i + 1]).second) throw std::runtime_error("duplicate argument");
        }
        auto probe_text = read(args.at("--probe")); auto p = Parser(probe_text).parse();
        auto ram_text = read(args.at("--sample-ram"));
        independent_scsp::SlotVoice engine({ram_text.begin(), ram_text.end()}, p.at("sample_ram_base").hex());
        auto phase_input = p.object.find("pre_keyon_phase_fractions");
        if (phase_input != p.object.end()) {
            if (phase_input->second.array.size() != 32) throw std::runtime_error("phase pre-roll requires 32 slots");
            for (unsigned id = 0; id < 32; ++id) {
                unsigned phase = phase_input->second.array[id].number();
                if (phase >= 16384) throw std::runtime_error("phase fraction out of range");
                engine.slots[id].phase = phase;
            }
        }
        bool seen[32]{}; bool has_fm = false, has_pitch = false, has_noise = false;
        bool explicit_lfo = false;
        for (const auto& s : p.at("slots").array) {
            unsigned id = s.at("slot").number();
            if (id >= 32 || seen[id]) throw std::runtime_error("invalid/duplicate slot");
            seen[id] = true;
            if (s.at("regs").array.size() != 16) throw std::runtime_error("expected 16 register words");
            independent_scsp::Registers regs{};
            for (unsigned i = 0; i < 16; ++i) {
                unsigned r = s.at("regs").array[i].hex();
                if (r > 65535) throw std::runtime_error("register out of range");
                regs[i] = std::uint16_t(r);
            }
            engine.key_on(id, regs);
            has_fm |= regs[7] >> 12;
            has_pitch |= (regs[9] >> 5) & 7;
            has_noise |= ((regs[9] & 7) && ((regs[9] >> 3) & 3) == 3)
                      || (((regs[9] >> 5) & 7) && ((regs[9] >> 8) & 3) == 3);
            auto it = s.object.find("lfo_initial_state");
            if (it != s.object.end()) {
                explicit_lfo = true;
                const auto& state = it->second;
                unsigned c = state.at("counter").number();
                if (c > 255) throw std::runtime_error("LFO counter out of range");
                auto h = state.object.find("hold_samples");
                engine.initialize_lfo(id, std::uint8_t(c), state.at("samples_until_step").number(),
                                      h == state.object.end() ? 0 : h->second.number());
            }
        }
        if (p.at("slots").array.empty()) throw std::runtime_error("no slots");
        auto explicit_noise = p.object.find("global_noise_initial_state");
        if (explicit_noise != p.object.end()) engine.initialize_noise(explicit_noise->second.number());
        // The task specifies a two-second window. Explicit duration metadata can
        // override this; never open reference WAVs to discover output length.
        unsigned frames = 88200;
        auto length = p.object.find("output_frames");
        if (length != p.object.end()) frames = length->second.number();
        if (!frames || frames > 44100 * 60) throw std::runtime_error("invalid output length");
        auto preroll = args.find("--recording-preroll");
        auto initial = engine;
        Json measured;
        std::uint64_t elapsed_to_window = 0;
        if (preroll != args.end()) {
            if (explicit_lfo) throw std::runtime_error("use either per-slot LFO state or pre-roll metadata");
            auto metadata_text = read(preroll->second);
            measured = Parser(metadata_text).parse();
            auto& interval_text = args.at("--preroll-to-recording");
            std::size_t used = 0; auto interval = std::stoull(interval_text, &used);
            if (used != interval_text.size() || interval > 44100 * 60) throw std::runtime_error("invalid pre-roll interval");
            // This input field denotes first nonzero output, not observed key-on.
            auto window = p.object.find("keyon_sample_in_recording");
            elapsed_to_window = interval + (window != p.object.end() ? window->second.number()
                : p.at("window_start_first_nonzero_in_full_recording").number());
        } else if (args.count("--preroll-to-recording")) throw std::runtime_error("missing pre-roll measurement");
        auto initialize_recording = [&](unsigned offset) {
            engine = initial;
            if (preroll == args.end()) return;
            if (elapsed_to_window < offset) throw std::runtime_error("pre-roll time underflow");
            auto phase = measured.object.find("pre_keyon_phase_fractions");
            if (phase != measured.object.end()) {
                if (phase_input != p.object.end()) throw std::runtime_error("duplicate phase initialization");
                if (phase->second.array.size() != 32) throw std::runtime_error("phase pre-roll requires 32 slots");
                for (unsigned id = 0; id < 32; ++id) {
                    unsigned fraction = phase->second.array[id].number();
                    if (fraction >= 16384) throw std::runtime_error("phase fraction out of range");
                    if (!seen[id]) engine.slots[id].phase = fraction;
                }
            }
            const auto& counters = measured.at("variables").at("Slots->LFOCounter").at("slots").array;
            const auto& timers = measured.at("variables").at("Slots->LFOTimeCounter").at("slots").array;
            const auto& registers = measured.at("variables").at("SlotRegs").at("slots").array;
            if (counters.size() != 32 || timers.size() != 32 || registers.size() != 32)
                throw std::runtime_error("pre-roll must describe all 32 slots");
            for (unsigned id = 0; id < 32; ++id) {
                unsigned counter = counters[id].number(), remaining = timers[id].number();
                if (counter > 255 || remaining == 0 || remaining > 65535 || registers[id].array.size() != 16)
                    throw std::runtime_error("invalid measured LFO state");
                const auto old_lfo = registers[id].array[9].number();
                const auto period = independent_scsp::SlotVoice::lfo_period(old_lfo >> 10);
                auto elapsed = elapsed_to_window - offset;
                if (elapsed < remaining) remaining -= unsigned(elapsed);
                else {
                    elapsed -= remaining;
                    counter = unsigned((counter + 1 + elapsed / period) & 255);
                    remaining = period - unsigned(elapsed % period);
                }
                // Inferred history: old rate until key-on, retained countdown,
                // then current registers on subsequent reload. No waveform fit.
                engine.initialize_lfo(id, std::uint8_t(counter), remaining);
            }
            auto noise = measured.object.find("global_noise_state");
            if (noise != measured.object.end()) {
                if (explicit_noise != p.object.end()) throw std::runtime_error("duplicate noise initialization");
                engine.initialize_noise(noise->second.number());
                engine.advance_noise((elapsed_to_window - offset) * 32);
            }
        };
        std::array<int, 32> escape_frames{};
        auto render = [&] {
            escape_frames.fill(-1);
            std::vector<independent_scsp::Frame> data; data.reserve(frames + 2);
            for (unsigned i = 0; i < frames + 2; ++i) {
                data.push_back(engine.step());
                for (unsigned id = 0; id < 32; ++id)
                    if (engine.slots[id].counter_escaped && escape_frames[id] < 0) escape_frames[id] = int(i);
            }
            return data;
        };
        initialize_recording(0);
        auto audio = render();
        unsigned offset = 0;
        while (offset < 2 && audio[offset].left == 0 && audio[offset].right == 0) ++offset;
        auto explicit_offset = p.object.find("keyon_offset");
        if (explicit_offset != p.object.end()) offset = explicit_offset->second.number();
        if (offset > 2) throw std::runtime_error("key-on offset outside allowed 0..2");
        if (preroll != args.end()) {
            initialize_recording(offset);
            std::cout << "global_noise_initial_state=" << engine.noise_state() << '\n';
            for (unsigned id = 0; id < 32; ++id) if (seen[id])
                std::cout << "lfo_init_slot=" << id << " counter=" << unsigned(engine.slots[id].lfo_counter)
                          << " remaining=" << engine.slots[id].lfo_remaining << '\n';
            audio = render();
        }
        write_wav(args.at("--output"), audio, offset, frames);
        for (unsigned id = 0; id < 32; ++id) if (escape_frames[id] >= 0)
            std::cout << "counter_escape_slot=" << id << " after_keyon_frame=" << escape_frames[id]
                      << " next_window_frame=" << escape_frames[id] + 1 - int(offset) << '\n';
        std::cout << "keyon_offset=" << offset << " frames=" << frames
                  << " provisional_fm=" << has_fm << " pitch_lfo_present=" << has_pitch
                  << " noise_lfo_present=" << has_noise
                  << " recording_lfo_state=" << (preroll != args.end() ? "inferred_common_preroll" : "explicit_or_runtime_default") << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "slot_voice_render: " << e.what() << '\n'; return 1;
    }
}
