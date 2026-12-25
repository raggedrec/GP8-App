// Compares the rack with the ngspice stand-in, over tests/reference/EFFECT.csv (see tools/make_reference.py).
#include "UnitRig.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <map>
#include <sstream>
#include <string>

using Catch::Approx;

namespace {
using Row = std::map<std::string, std::string>;  // by column name

std::vector<Row> rowsOf(const std::string& effect, const std::string& set) {
    std::ifstream file(std::string(REFERENCE_DIR) + "/" + effect + ".csv");
    const auto cells = [&file] {
        std::vector<std::string> out;
        std::string line, cell;
        std::getline(file, line);
        // A name in quotes may hold a comma.
        bool quoted = false;
        for (const char c : line)
            if (c == '"')
                quoted = !quoted;
            else if (c == ',' && !quoted)
                out.push_back(std::exchange(cell, {}));
            else
                cell += c;
        out.push_back(cell);
        return out;
    };
    const auto names = cells();
    std::vector<Row> rows;
    for (auto values = cells(); values.size() == names.size(); values = cells()) {
        Row row;
        for (size_t i = 0; i < names.size(); ++i)
            row[names[i]] = values[i];
        if (row["set"] == set)
            rows.push_back(row);
    }
    return rows;
}

unit::Knobs knobsFrom(const std::string& effect, Row row) {
    const auto number = [&row](const std::string& name) { return std::stod(row.at(name)); };
    REQUIRE(effect == "overdrive");
    return only(unit::OverdriveKnobs{true, number("tone"), number("drive"), row.at("turbo") == "ON"});
}

// The design allows 1 dB on the level and 2 dB on the harmonics.
void compare(const std::string& effect, const std::string& set) {
    const auto rows = rowsOf(effect, set);
    REQUIRE(rows.size() > 4);
    for (const auto& row : rows) {
        const auto number = [&row](const std::string& name) { return std::stod(row.at(name)); };
        const double hz = number("freq_hz"), peak = number("input_vpeak"), fundamental = number("h1");
        Rig rig(knobsFrom(effect, row));
        rig.play(number("settle"), sine(hz, peak));
        const auto found = harmonicsDb(rig.play(0.5, sine(hz, peak)), rig.rate, hz);

        INFO(hz << " Hz, " << peak << " V, level " << fundamental);
        CHECK(found[0] == Approx(fundamental).margin(1.0));
        for (int n = 2; n <= 5; ++n) {
            const auto& cell = row.at("h" + std::to_string(n));
            if (cell == "nan" || hz * n > 12000.0 || std::stod(cell) < fundamental - 60.0)
                continue;
            INFO("harmonic " << n);
            CHECK(found[static_cast<size_t>(n - 1)] == Approx(std::stod(cell)).margin(2.0));
        }
    }
}
}  // namespace

TEST_CASE("matches ngspice: overdrive, Turbo ON, low") { compare("overdrive", "Turbo ON, knobs at 0"); }
TEST_CASE("matches ngspice: overdrive, Turbo ON, middle") { compare("overdrive", "Turbo ON, knobs at 50"); }
TEST_CASE("matches ngspice: overdrive, Turbo ON, high") { compare("overdrive", "Turbo ON, knobs at 100"); }
TEST_CASE("matches ngspice: overdrive, Turbo OFF, low") { compare("overdrive", "Turbo OFF, knobs at 0"); }
TEST_CASE("matches ngspice: overdrive, Turbo OFF, middle") { compare("overdrive", "Turbo OFF, knobs at 50"); }
TEST_CASE("matches ngspice: overdrive, Turbo OFF, high") { compare("overdrive", "Turbo OFF, knobs at 100"); }
