#include "macdows/cpu/arm64_executor.hpp"

namespace macdows::cpu {
namespace {

std::uint64_t WidthMask(bool is64Bit) {
    return is64Bit ? UINT64_MAX : 0xFFFFFFFFULL;
}

std::uint64_t SignBit(bool is64Bit) {
    return is64Bit ? (1ULL << 63) : (1ULL << 31);
}

std::uint64_t ReadAddSubSource(const CpuState& state, std::uint8_t reg) {
    return reg == 31 ? state.sp : state.x[reg];
}

void WriteAddSubDestination(
    CpuState& state,
    std::uint8_t reg,
    std::uint64_t value,
    bool is64Bit,
    bool setFlags
) {
    value &= WidthMask(is64Bit);

    if (reg == 31) {
        // With S=1, register 31 is the zero register. Otherwise it is SP/WSP.
        if (!setFlags) {
            state.sp = value;
        }
        return;
    }

    state.x[reg] = value;
}

void SetArithmeticFlags(
    CpuState& state,
    std::uint64_t lhs,
    std::uint64_t rhs,
    std::uint64_t result,
    bool is64Bit,
    bool isSub
) {
    const std::uint64_t mask = WidthMask(is64Bit);
    const std::uint64_t sign = SignBit(is64Bit);

    lhs &= mask;
    rhs &= mask;
    result &= mask;

    state.n = (result & sign) != 0;
    state.z = result == 0;

    if (isSub) {
        state.c = lhs >= rhs; // AArch64 C is set when subtraction has no borrow.
        state.v = ((lhs ^ rhs) & (lhs ^ result) & sign) != 0;
    } else {
        state.c = is64Bit ? (result < lhs) : ((lhs + rhs) > mask);
        state.v = (~(lhs ^ rhs) & (lhs ^ result) & sign) != 0;
    }
}

} // namespace

StepResult Step(CpuState& state, std::uint32_t instructionWord) {
    StepResult result;
    result.instruction = DecodeA64(instructionWord);

    const auto& decoded = result.instruction;

    switch (decoded.opcode) {
    case Opcode::Nop:
        state.pc += 4;
        result.status = StepStatus::Executed;
        return result;

    case Opcode::AddImmediate:
    case Opcode::SubImmediate: {
        const bool isSub = decoded.opcode == Opcode::SubImmediate;
        const std::uint64_t mask = WidthMask(decoded.is64Bit);
        const std::uint64_t lhs =
            ReadAddSubSource(state, decoded.rn) & mask;
        const std::uint64_t rhs =
            (static_cast<std::uint64_t>(decoded.immediate) << decoded.shift) & mask;
        const std::uint64_t value = isSub ? (lhs - rhs) : (lhs + rhs);
        const std::uint64_t finalValue = value & mask;

        WriteAddSubDestination(
            state,
            decoded.rd,
            finalValue,
            decoded.is64Bit,
            decoded.setFlags
        );

        if (decoded.setFlags) {
            SetArithmeticFlags(
                state, lhs, rhs, finalValue, decoded.is64Bit, isSub
            );
        }

        state.pc += 4;
        result.status = StepStatus::Executed;
        return result;
    }


    case Opcode::MoveWide: {
        if (decoded.rd == 31) {
            // Move-wide instructions target the zero register when Rd is 31.
            state.pc += 4;
            result.status = StepStatus::Executed;
            return result;
        }

        const std::uint64_t mask = WidthMask(decoded.is64Bit);
        const std::uint64_t shiftedImmediate =
            static_cast<std::uint64_t>(decoded.immediate) << decoded.shift;
        std::uint64_t value = 0;

        switch (decoded.moveWideKind) {
        case MoveWideKind::MoveNot:
            value = ~shiftedImmediate & mask;
            break;

        case MoveWideKind::MoveZero:
            value = shiftedImmediate & mask;
            break;

        case MoveWideKind::MoveKeep: {
            const std::uint64_t fieldMask = 0xFFFFULL << decoded.shift;
            value = (state.x[decoded.rd] & mask & ~fieldMask) |
                (shiftedImmediate & mask);
            break;
        }
        }

        state.x[decoded.rd] = value & mask;
        state.pc += 4;
        result.status = StepStatus::Executed;
        return result;
    }

    case Opcode::Branch:
        state.pc += static_cast<std::uint64_t>(decoded.branchOffset);
        result.status = StepStatus::Executed;
        return result;

    case Opcode::BranchLink:
        state.x[30] = state.pc + 4;
        state.pc += static_cast<std::uint64_t>(decoded.branchOffset);
        result.status = StepStatus::Executed;
        return result;

    case Opcode::Return:
        if (decoded.rn >= state.x.size()) {
            return result;
        }
        state.pc = state.x[decoded.rn];
        result.status = StepStatus::Executed;
        return result;

    case Opcode::Unknown:
        return result;
    }

    return result;
}

} // namespace macdows::cpu
