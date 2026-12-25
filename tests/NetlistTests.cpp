#include "CircuitText.h"
#include "engine/Netlist.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using Catch::Approx;

namespace {
auto count(const engine::Netlist& n, char kind) {
    return std::count_if(n.elements.begin(), n.elements.end(), [kind](auto& e) { return e.kind == kind; });
}

const engine::Element& part(const engine::Netlist& n, std::string_view name) {
    return *std::find_if(n.elements.begin(), n.elements.end(), [name](auto& e) { return e.name == name; });
}

int errorLine(std::string_view circuit, std::string_view models = "") {
    try {
        engine::parseNetlist(circuit, models);
    } catch (const engine::NetlistError& e) {
        return e.line;
    }
    return 0;
}
}  // namespace

TEST_CASE("reads SPICE values") {
    CHECK(engine::parseValue("0.018u") == Approx(1.8e-8));
    CHECK(engine::parseValue("1.2meg") == Approx(1.2e6));
    CHECK(engine::parseValue("12.5m") == Approx(0.0125));
    CHECK(engine::parseValue("100P") == Approx(1e-10));
    CHECK(engine::parseValue("470") == Approx(470.0));
    CHECK(engine::parseValue("-0.6") == Approx(-0.6));
    CHECK(engine::parseValue("1e-14") == Approx(1e-14));
}

TEST_CASE("reads both overdrive circuits completely") {
    const auto on = engine::parseNetlist(circuits::kOverdriveTurboOn, circuits::kModels);
    CHECK(count(on, 'R') == 26);
    CHECK(count(on, 'C') == 13);
    CHECK(count(on, 'J') == 4);
    CHECK(count(on, 'Q') == 2);
    CHECK(count(on, 'V') == 2);
    CHECK(on.params.at(0).name == "drive_ohms");

    const auto off = engine::parseNetlist(circuits::kOverdriveTurboOff, circuits::kModels);
    CHECK(count(off, 'R') == 17);
    CHECK(count(off, 'C') == 9);
    CHECK(count(off, 'D') == 4);
    CHECK(off.params.size() == 2);
}

TEST_CASE("connects parts, settings and models") {
    const auto off = engine::parseNetlist(circuits::kOverdriveTurboOff, circuits::kModels);
    const auto& opto = part(off, "RPC3");
    CHECK(opto.nodes == std::vector<int>{off.node("o3"), off.node("g30")});
    REQUIRE(opto.value.param >= 0);
    CHECK(off.params[static_cast<size_t>(opto.value.param)].name == "drive_ohms");
    CHECK(off.params[static_cast<size_t>(opto.value.param)].value == Approx(499e3));

    const auto& zener = part(off, "D36r");
    REQUIRE(zener.model >= 0);
    CHECK(off.models[static_cast<size_t>(zener.model)].type == "d");
    CHECK(off.models[static_cast<size_t>(zener.model)].values.at("n") == Approx(14.3));

    const auto tone = engine::parseNetlist(circuits::kOverdriveTone, circuits::kModels);
    CHECK(count(tone, 'A') == 2);
    CHECK(part(tone, "X1").value.param == 0);
    CHECK(part(tone, "X2").value.param == 1);
    CHECK(part(tone, "X2").most.number == Approx(315e-6));

    CHECK(off.nodes[0] == "0");
    CHECK_THROWS_AS(off.node("nowhere"), std::out_of_range);
}

TEST_CASE("says which line is wrong") {
    CHECK(errorLine("R1 in out 1k\nZ9 in out 5\n") == 2);
    CHECK(errorLine("R1 in out 1q\n") == 1);
    CHECK(errorLine("* note\n\nJ1 a b c NOPE\n") == 3);
    CHECK(errorLine("R1 in out\n") == 1);
    CHECK(errorLine("R1 in out {nothing}\n") == 1);
    CHECK(errorLine("V1 a b 5\n") == 1);  // supplies always go to ground
    CHECK(errorLine("R1 in out 0\n") == 1);
    CHECK(errorLine("X1 in out amp gain=1\n") == 1);
    CHECK(errorLine("R1 in out 1k\nX1 in out amp 1 most=1u\n") == 2);
    CHECK(errorLine("X1 in out ota 1m\n") == 1);
    CHECK(errorLine("X1 in out ota gain=1m\n") == 1);
    CHECK(errorLine("X1 in out mystery gm=1\n") == 1);
    CHECK(errorLine("R1 in out 1k\nX1 in out opamp\n") == 2);
    CHECK(errorLine("X1 in out vca gain=1 most=1u\n") == 1);
}
