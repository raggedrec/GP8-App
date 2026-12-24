// Compares the unit with the ngspice stand-in, over tests/reference/overdrive.csv (see tools/make_reference.py).
#include "UnitRig.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <sstream>
#include <string>

using Catch::Approx;

namespace {
// The design allows 1 dB on the level and 2 dB on the harmonics.
void compare(const std::string& turbo, int setting) {
    std::ifstream file(REFERENCE_CSV);
    std::string line;
    std::getline(file, line);
    int rows = 0;
    while (std::getline(file, line)) {
        std::istringstream cells(line);
        std::vector<std::string> cell;
        for (std::string c; std::getline(cells, c, ',');)
            cell.push_back(c);
        REQUIRE(cell.size() == 10);
        if (cell[0] != turbo || std::stoi(cell[1]) != setting)
            continue;
        ++rows;

        const double drive = std::stod(cell[2]), hz = std::stod(cell[3]), peak = std::stod(cell[4]);
        Rig rig({true, static_cast<double>(setting), drive, turbo == "ON"});
        rig.play(0.2, sine(hz, peak));
        const auto found = harmonicsDb(rig.play(0.5, sine(hz, peak)), rig.rate, hz);

        INFO(line);
        const double fundamental = std::stod(cell[5]);
        CHECK(found[0] == Approx(fundamental).margin(1.0));
        for (size_t n = 1; n < 5; ++n) {
            if (cell[5 + n] == "nan" || hz * static_cast<double>(n + 1) > 12000.0)
                continue;
            const double want = std::stod(cell[5 + n]);
            if (want < fundamental - 60.0)
                continue;
            INFO("harmonic " << n + 1);
            CHECK(found[n] == Approx(want).margin(2.0));
        }
    }
    CHECK(rows == 21);
}
}  // namespace

TEST_CASE("matches ngspice: Turbo ON, knobs at 0") { compare("ON", 0); }
TEST_CASE("matches ngspice: Turbo ON, knobs at 50") { compare("ON", 50); }
TEST_CASE("matches ngspice: Turbo ON, knobs at 100") { compare("ON", 100); }
TEST_CASE("matches ngspice: Turbo OFF, knobs at 0") { compare("OFF", 0); }
TEST_CASE("matches ngspice: Turbo OFF, knobs at 50") { compare("OFF", 50); }
TEST_CASE("matches ngspice: Turbo OFF, knobs at 100") { compare("OFF", 100); }
