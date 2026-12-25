// Writes program code of its own for every circuit. The build runs it. Usage: write_code FILE
#include "CircuitText.h"
#include "engine/CodeWriter.h"

#include <cstdio>
#include <fstream>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: write_code FILE\n";
        return 2;
    }
    try {
        std::ofstream out(argv[1], std::ios::binary);
        engine::CodeWriter writer(out);
        for (const auto& circuit : circuits::kAll) {
            engine::Solver solver(engine::parseNetlist(circuit.text, circuits::kModels));
            solver.prepare(48000.0);  // the lists are the same at every rate
            writer.add(circuit.name, solver);
        }
        writer.finish();
        out.close();
        if (out)
            return 0;
        std::cerr << "cannot write " << argv[1] << "\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
    }
    std::remove(argv[1]);  // or the next build would take half a file for a whole one
    return 1;
}
