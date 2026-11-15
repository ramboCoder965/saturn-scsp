#include "scsp_attack_envelope.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

struct VectorRow {
    int first;
    int last;
    int out;
    int vmin;
    int vmax;
};

struct VectorParams {
    int ar = 0;
    int krs = 0;
    int oct = 0;
    bool eghold = false;
    bool lpslnk = false;
    int lsa = -1;
    int d1r = -1;
};

VectorParams parse_filename(const std::string& filename) {
    VectorParams p;
    std::smatch m;

    if (std::regex_search(filename, m, std::regex(R"(ar(\d+))"))) {
        p.ar = std::stoi(m[1].str());
    }
    if (std::regex_search(filename, m, std::regex(R"(krs(\d+))"))) {
        p.krs = std::stoi(m[1].str());
    }
    if (std::regex_search(filename, m, std::regex(R"(oct(m?\+?-?\d+))"))) {
        std::string s = m[1].str();
        std::replace(s.begin(), s.end(), 'm', '-');
        p.oct = std::stoi(s);
    }
    p.eghold = (filename.find("eghold") != std::string::npos);
    p.lpslnk = (filename.find("lpslnk") != std::string::npos);
    if (std::regex_search(filename, m, std::regex(R"(lsa(\d+))"))) {
        p.lsa = std::stoi(m[1].str());
    }
    if (std::regex_search(filename, m, std::regex(R"(d1r(\d+))"))) {
        p.d1r = std::stoi(m[1].str());
    }
    return p;
}

std::vector<VectorRow> load_csv(const fs::path& path) {
    std::ifstream in(path);
    std::vector<VectorRow> rows;
    std::string line;
    std::getline(in, line);  // skip header
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string cell;
        VectorRow row{};
        std::getline(ss, cell, ',');
        row.first = std::stoi(cell);
        std::getline(ss, cell, ',');
        row.last = std::stoi(cell);
        std::getline(ss, cell, ',');
        row.out = std::stoi(cell);
        std::getline(ss, cell, ',');
        row.vmin = std::stoi(cell);
        std::getline(ss, cell, ',');
        row.vmax = std::stoi(cell);
        rows.push_back(row);
    }
    return rows;
}

bool validate_vector(const fs::path& path, std::string& err) {
    const std::string name = path.filename().string();
    const VectorParams p = parse_filename(name);
    const std::vector<VectorRow> rows = load_csv(path);
    if (rows.empty()) {
        err = "Empty CSV";
        return false;
    }

    const int max_sample = rows.back().last;
    std::vector<uint16_t> levels(static_cast<size_t>(max_sample) + 1);

    scsp::AttackEnvelope env;
    env.start(p.ar, p.krs, p.oct, p.eghold, p.lpslnk);

    // Track simple d1r=20 decay after attack ends to validate exact handoff sample.
    bool prev_attacking = env.is_attacking();
    uint16_t decay_level = env.internal_level();

    levels[0] = env.level();
    for (int s = 1; s <= max_sample; ++s) {
        const bool in_loop = (p.lsa >= 0 && s >= p.lsa);
        const scsp::AttackStepResult res = env.step(1, in_loop);
        if (res.attacking) {
            levels[static_cast<size_t>(s)] = res.level;
            decay_level = env.internal_level();
        } else {
            if (prev_attacking) {
                decay_level = env.internal_level();
            }
            if (p.d1r == 20 && (s % 2 == 0)) {
                const uint32_t env_counter =
                    (scsp::AttackEnvelope::kDefaultInitialSampleCounter + static_cast<uint32_t>(s)) >> 1;
                if ((env_counter & 3u) == 2u && decay_level < 1023) {
                    ++decay_level;
                }
            }
            levels[static_cast<size_t>(s)] = decay_level;
        }
        prev_attacking = res.attacking;
    }

    for (const auto& row : rows) {
        for (int s = row.first; s <= row.last; ++s) {
            const int lv = static_cast<int>(levels[static_cast<size_t>(s)]);
            if (lv < row.vmin || lv > row.vmax) {
                std::ostringstream oss;
                oss << "sample " << s << ": got " << lv << ", expected [" << row.vmin << ", " << row.vmax << "]";
                err = oss.str();
                return false;
            }
        }
    }
    return true;
}

bool run_unit_checks() {
    // 1. Multi-sample step(N) must match N calls to step(1).
    {
        scsp::AttackEnvelope single;
        scsp::AttackEnvelope batch;
        single.start(19, 3, 1);
        batch.start(19, 3, 1);

        for (int i = 0; i < 100; ++i) {
            single.step(1, false);
        }
        const auto res_batch = batch.step(100, false);
        if (res_batch.level != single.level() || res_batch.attacking != single.is_attacking()) {
            std::cerr << "FAIL unit check: batch step(100) mismatch\n";
            return false;
        }
    }

    // 2. Instant attack threshold at eff_rate == 32 vs non-instant at 31.
    {
        scsp::AttackEnvelope env31;
        env31.start(31, 0, 0);
        if (!env31.is_attacking() || env31.level() != scsp::AttackEnvelope::kInitialLevel) {
            std::cerr << "FAIL unit check: AR=31,KRS=0,OCT=0 should not be instant\n";
            return false;
        }

        scsp::AttackEnvelope env32;
        env32.start(31, 1, 0);
        if (env32.is_attacking() || env32.level() != 0) {
            std::cerr << "FAIL unit check: AR=31,KRS=1,OCT=0 should be instant\n";
            return false;
        }
    }

    // 3. AR=0 never advances regardless of KRS/octave.
    {
        scsp::AttackEnvelope env0;
        env0.start(0, 15, 7);
        const auto res = env0.step(50000, false);
        if (!res.attacking || res.level != scsp::AttackEnvelope::kInitialLevel) {
            std::cerr << "FAIL unit check: AR=0 should never advance\n";
            return false;
        }
    }

    return true;
}

}  // namespace

int main(int argc, char** argv) {
    const fs::path vec_dir = (argc > 1) ? fs::path(argv[1]) : fs::path("vectors");
    if (!fs::exists(vec_dir) || !fs::is_directory(vec_dir)) {
        std::cerr << "Vectors directory not found: " << vec_dir << "\n";
        return 1;
    }

    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(vec_dir)) {
        if (entry.path().extension() == ".csv") {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());

    int passed = 0;
    int failed = 0;
    for (const auto& f : files) {
        std::string err;
        if (validate_vector(f, err)) {
            ++passed;
        } else {
            ++failed;
            std::cerr << "FAIL " << f.filename().string() << ": " << err << "\n";
        }
    }

    const bool unit_ok = run_unit_checks();

    std::cout << "Vector tests: " << passed << "/" << files.size() << " passed, " << failed << " failed\n";
    std::cout << "Unit checks:  " << (unit_ok ? "PASSED" : "FAILED") << "\n";

    return (failed == 0 && unit_ok) ? 0 : 1;
}
