// Program code of its own for one circuit. tools/write_code.cpp writes it during the build, from the lists that Solver
// would otherwise follow. It takes the same steps, without looking each one up, and that is several times faster.
#pragma once

#include "engine/Parts.h"

#include <cstdint>
#include <span>

namespace engine {

// What one sample works with. See Solver for what each list holds.
struct Step {
    const double *sourceWeights = nullptr, *dropWeights = nullptr, *outputWeights = nullptr;
    const double *live = nullptr, *early = nullptr, *inverse = nullptr;
    double *state = nullptr, *lastMemory = nullptr, *before = nullptr, *before2 = nullptr, *right = nullptr;
    Parts* parts = nullptr;
    bool held = false;  // is any op-amp at a limit?
    std::uint64_t passes = 0;
    double out = 0.0;
};

struct CircuitCode {
    std::uint64_t shape;  // of the lists it was written from. Solver only uses code whose shape is that of its own lists
    // Works out one whole sample. If it cannot, it returns false and has changed nothing but "passes" and the "last"
    // voltages in "parts".
    bool (*step)(Step&) noexcept;
};

std::span<const CircuitCode> allCircuitCode() noexcept;  // written during the build

}  // namespace engine
