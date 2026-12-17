#include "macdows/cpu/arm64_decoder.hpp"

namespace macdows::cpu {
namespace {

std::int64_t SignExtend26(std::uint32_t value) {
    constexpr std::uint32_t signBit = 1u << 25;
    constexpr std::int64_t modulus = 1LL << 26;

    if ((value & signBit) != 0) {
        return static_cast<std::int64_t>(value) - modulus;
    }
    return static_cast<std::int64_t>(value);
}

} // namespace

DecodedInstruction DecodeA64(std::uint32_t instruction) {
    DecodedInstruction decoded;
    decoded.raw = instruction;

    if (instruction == 0xD503201Fu) {
        decoded.opcode = Opcode::Nop;
        return decoded;
    }

    // ADD/SUB (immediate), including the optional 12-bit shift.
    if ((instruction & 0x1F000000u) == 0x11000000u) {
        const bool isSub = ((instruction >> 30) & 1u) != 0;

        decoded.opcode = isSub ? Opcode::SubImmediate : Opcode::AddImmediate;
        decoded.is64Bit = ((instruction >> 31) & 1u) != 0;
        decoded.setFlags = ((instruction >> 29) & 1u) != 0;
        decoded.shift = ((instruction >> 22) & 1u) != 0 ? 12 : 0;
        decoded.immediate = static_cast<std::uint16_t>(
            (instruction >> 10) & 0x0FFFu
        );
        decoded.rn = static_cast<std::uint8_t>((instruction >> 5) & 0x1Fu);
        decoded.rd = static_cast<std::uint8_t>(instruction & 0x1Fu);
        return decoded;
    }

    // Unconditional immediate branch: B and BL.
    if ((instruction & 0x7C000000u) == 0x14000000u) {
        const bool link = ((instruction >> 31) & 1u) != 0;
        decoded.opcode = link ? Opcode::BranchLink : Opcode::Branch;
        decoded.branchOffset =
            SignExtend26(instruction & 0x03FFFFFFu) * 4;
        return decoded;
    }

    // RET Xn. The common RET X30 encoding is 0xD65F03C0.
    if ((instruction & 0xFFFFFC1Fu) == 0xD65F0000u) {
        decoded.opcode = Opcode::Return;
        decoded.rn = static_cast<std::uint8_t>((instruction >> 5) & 0x1Fu);
        return decoded;
    }

    return decoded;
}

} // namespace macdows::cpu
