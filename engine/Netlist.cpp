#include "engine/Netlist.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <optional>

namespace engine {

NetlistError::NetlistError(int lineNumber, const std::string& what)
    : std::runtime_error("line " + std::to_string(lineNumber) + ": " + what), line(lineNumber) {}

int Netlist::node(std::string_view name) const {
    const auto it = std::find(nodes.begin(), nodes.end(), name);
    if (it == nodes.end())
        throw std::out_of_range("no node called " + std::string(name));
    return static_cast<int>(it - nodes.begin());
}

namespace {

std::string lower(std::string_view text) {
    std::string s(text);
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// Splits on spaces, brackets and "=", so "vc={x}" gives "vc" and "{x}".
std::vector<std::string> words(std::string_view line) {
    std::vector<std::string> out;
    std::string word;
    for (const char c : line) {
        if (std::isspace(static_cast<unsigned char>(c)) || c == '(' || c == ')' || c == '=') {
            if (!word.empty())
                out.push_back(std::move(word));
            word.clear();
        } else {
            word += c;
        }
    }
    if (!word.empty())
        out.push_back(std::move(word));
    return out;
}

// Calls use(lineNumber, words) for every line that is not blank or a comment.
template <typename Use>
void forEachLine(std::string_view text, Use&& use) {
    int number = 0;
    while (!text.empty()) {
        ++number;
        const auto end = text.find('\n');
        const auto parts = words(text.substr(0, end));
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        if (parts.empty() || parts[0][0] == '*')
            continue;
        try {
            use(number, parts);
        } catch (const NetlistError&) {
            throw;
        } catch (const std::exception& e) {
            throw NetlistError(number, e.what());
        }
    }
}

class Reader {
public:
    void readModels(std::string_view text) {
        bool inSubcircuit = false;  // the engine has its own M5241L, so the ngspice one is skipped
        forEachLine(text, [&](int line, const std::vector<std::string>& w) {
            const auto first = lower(w[0]);
            if (first == ".subckt") {
                inSubcircuit = true;
            } else if (first == ".ends") {
                inSubcircuit = false;
            } else if (!inSubcircuit) {
                if (first != ".model" || w.size() < 3 || w.size() % 2 == 0)
                    throw NetlistError(line, "expected .model NAME TYPE(KEY=VALUE ...)");
                Model m{w[1], lower(w[2]), {}};
                for (size_t i = 3; i < w.size(); i += 2)
                    m.values[lower(w[i])] = parseValue(w[i + 1]);
                net.models.push_back(std::move(m));
            }
        });
    }

    void readCircuit(std::string_view text) {
        net.nodes.push_back("0");
        // Settings first, so a part may use one that is listed further down.
        forEachLine(text, [&](int, const std::vector<std::string>& w) {
            if (lower(w[0]) == ".param")
                for (size_t i = 1; i + 1 < w.size(); i += 2)
                    net.params.push_back({w[i], parseValue(w[i + 1])});
        });
        forEachLine(text, [&](int line, const std::vector<std::string>& w) {
            if (w[0][0] != '.')
                readPart(line, w);
            else if (lower(w[0]) != ".param")
                throw NetlistError(line, "unknown command " + w[0]);
        });
    }

    Netlist net;

private:
    void readPart(int line, const std::vector<std::string>& w) {
        Element e;
        e.kind = static_cast<char>(std::toupper(static_cast<unsigned char>(w[0][0])));
        e.name = w[0];

        const auto need = [&](size_t count) {
            if (w.size() != count)
                throw NetlistError(line, w[0] + " has the wrong number of values");
        };
        const auto addNodes = [&](size_t count) {
            for (size_t i = 1; i <= count; ++i)
                e.nodes.push_back(nodeNumber(w[i]));
        };

        switch (e.kind) {
            case 'R':
            case 'C':
                need(4);
                addNodes(2);
                e.value = value(w[3]);
                if (e.value.param < 0 && !(e.value.number > 0.0))
                    throw NetlistError(line, w[0] + " must be more than zero");
                break;
            case 'V':
                need(4);
                addNodes(2);
                e.value = value(w[3]);
                if (e.nodes[1] != 0)
                    throw NetlistError(line, w[0] + " must connect to ground");
                break;
            case 'E':
                need(6);
                addNodes(4);
                e.value = value(w[5]);
                if (e.nodes[1] != 0)
                    throw NetlistError(line, w[0] + " must drive its output against ground");
                break;
            case 'J':
            case 'Q':
                need(5);
                addNodes(3);
                e.model = model(line, w[4]);
                break;
            case 'D':
                need(4);
                addNodes(2);
                e.model = model(line, w[3]);
                break;
            case 'X':
                if (w.size() == 5 && lower(w[4]) == "opamp") {
                    e.kind = 'O';
                    addNodes(3);
                } else if (w.size() == 8 && lower(w[3]) == "amp" && lower(w[4]) == "gain" && lower(w[6]) == "most") {
                    e.kind = 'A';
                    addNodes(2);
                    e.value = value(w[5]);
                    e.most = value(w[7]);
                } else if (w.size() == 6 && lower(w[3]) == "ota" && lower(w[4]) == "gm") {
                    e.kind = 'T';
                    addNodes(2);
                    e.value = value(w[5]);
                } else {
                    throw NetlistError(line, "expected: " + w[0] + " plus minus out opamp, " + w[0] +
                                                 " in out amp gain=VALUE most=AMPS or " + w[0] + " in out ota gm=VALUE");
                }
                break;
            default: throw NetlistError(line, "unknown part " + w[0]);
        }
        net.elements.push_back(std::move(e));
    }

    int nodeNumber(const std::string& name) {
        const auto it = std::find(net.nodes.begin(), net.nodes.end(), name);
        if (it != net.nodes.end())
            return static_cast<int>(it - net.nodes.begin());
        net.nodes.push_back(name);
        return static_cast<int>(net.nodes.size()) - 1;
    }

    Value value(const std::string& text) const {
        if (text.size() < 3 || text.front() != '{' || text.back() != '}')
            return {parseValue(text), -1};
        const auto name = text.substr(1, text.size() - 2);
        for (size_t i = 0; i < net.params.size(); ++i)
            if (net.params[i].name == name)
                return {net.params[i].value, static_cast<int>(i)};
        throw std::invalid_argument("no .param called " + name);
    }

    int model(int line, const std::string& name) const {
        for (size_t i = 0; i < net.models.size(); ++i)
            if (net.models[i].name == name)
                return static_cast<int>(i);
        throw NetlistError(line, "no model called " + name);
    }
};

std::optional<double> scaleFor(const std::string& suffix) {
    if (suffix.empty()) return 1.0;
    if (suffix == "meg") return 1e6;
    if (suffix == "k") return 1e3;
    if (suffix == "m") return 1e-3;
    if (suffix == "u") return 1e-6;
    if (suffix == "n") return 1e-9;
    if (suffix == "p") return 1e-12;
    return std::nullopt;
}

}  // namespace

double parseValue(std::string_view text) {
    // Read digits by hand rather than with strtod, which depends on the computer's language settings.
    size_t i = 0;
    double sign = 1.0, number = 0.0, place = 1.0;
    bool digits = false, afterPoint = false;
    if (i < text.size() && (text[i] == '-' || text[i] == '+'))
        sign = text[i++] == '-' ? -1.0 : 1.0;
    for (; i < text.size(); ++i) {
        if (text[i] == '.' && !afterPoint) {
            afterPoint = true;
        } else if (std::isdigit(static_cast<unsigned char>(text[i]))) {
            number = number * 10.0 + (text[i] - '0');
            place *= afterPoint ? 10.0 : 1.0;
            digits = true;
        } else {
            break;
        }
    }
    double scale = 1.0;
    auto rest = lower(text.substr(i));
    if (rest.size() > 1 && rest[0] == 'e') {
        int exponent = 0;
        const char* start = rest.data() + (rest[1] == '+' ? 2 : 1);
        const char* finish = rest.data() + rest.size();
        const auto [end, error] = std::from_chars(start, finish, exponent);
        if (error == std::errc{}) {
            scale = std::pow(10.0, exponent);
            rest = std::string(end, finish);
        }
    }
    const auto suffix = scaleFor(rest);
    if (!digits || !suffix)
        throw std::invalid_argument("cannot read the value " + std::string(text));
    return sign * number / place * scale * *suffix;
}

Netlist parseNetlist(std::string_view circuit, std::string_view models) {
    Reader reader;
    reader.readModels(models);
    reader.readCircuit(circuit);
    return std::move(reader.net);
}

}  // namespace engine
