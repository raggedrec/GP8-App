// Reads the circuit files in circuits/ into a list of parts.
#pragma once

#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace engine {

struct NetlistError : std::runtime_error {
    int line;
    NetlistError(int lineNumber, const std::string& what);
};

struct Value {
    double number = 0.0;
    int param = -1;  // 0 or more: use Netlist::params[param] instead of number
};

struct Param {
    std::string name;
    double value = 0.0;
};

struct Model {
    std::string name, type;                 // type is lower case: "njf", "pnp", "npn", "d"
    std::map<std::string, double> values;   // keys are lower case
};

struct Element {
    char kind = 0;  // one of R C V J Q D E, or for the X lines: O (op-amp), A (gain chip) or T (phaser cell)
    std::string name;
    std::vector<int> nodes;
    Value value;
    Value most;      // A: the strongest input current it passes
    int model = -1;
};

struct Netlist {
    std::vector<std::string> nodes;  // nodes[0] is ground, "0"
    std::vector<Param> params;
    std::vector<Model> models;
    std::vector<Element> elements;

    int node(std::string_view name) const;  // throws std::out_of_range
};

double parseValue(std::string_view text);  // "0.018u" is 1.8e-8. Throws std::invalid_argument
Netlist parseNetlist(std::string_view circuit, std::string_view models);

}  // namespace engine
