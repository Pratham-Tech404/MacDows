#pragma once

#include <cstdint>

namespace macdows::cpu {

enum class Opcode {
    Unknown,
    Nop,
    AddImmediate,
    SubImmediate,
    Branch,
    BranchLink,
    Return
};

struct DecodedInstruction {
    Opcode opcode = Opcode::Unknown;
    std::uint32_t raw = 0;
    std::uint8_t rd = 0;
    std::uint8_t rn = 0;
    std::uint16_t immediate = 0;
    std::uint8_t shift = 0;
    std::int64_t branchOffset = 0;
    bool is64Bit = false;
    bool setFlags = false;
};

// Decodes a deliberately small A64 subset. Unknown encodings remain Unknown;
// this function never guesses at instruction semantics.
DecodedInstruction DecodeA64(std::uint32_t instruction);

} // namespace macdows::cpu
