#pragma once

#include "macdows/cpu/arm64_decoder.hpp"

#include <array>
#include <cstdint>

namespace macdows::cpu {

struct CpuState {
    std::array<std::uint64_t, 31> x{};
    std::uint64_t sp = 0;
    std::uint64_t pc = 0;
    bool n = false;
    bool z = false;
    bool c = false;
    bool v = false;
};

enum class StepStatus {
    Executed,
    UnsupportedInstruction
};

struct StepResult {
    StepStatus status = StepStatus::UnsupportedInstruction;
    DecodedInstruction instruction{};
};

// Executes one instruction from the currently supported, memory-free A64 subset.
// Load/store instructions and exception behavior are not implemented.
StepResult Step(CpuState& state, std::uint32_t instructionWord);

} // namespace macdows::cpu
