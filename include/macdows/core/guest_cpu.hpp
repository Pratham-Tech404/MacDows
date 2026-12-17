#pragma once

#include <cstdint>
#include <string>

namespace macdows::core {

enum class GuestArchitecture {
    Arm64
};

enum class HostArchitecture {
    X86_64
};

enum class GuestExitReason {
    BudgetExhausted,
    Halted,
    UnsupportedInstruction,
    MemoryFault,
    BackendFailure
};

struct GuestCpuConfig {
    std::uint64_t guestMemoryBytes = 2ULL * 1024ULL * 1024ULL * 1024ULL;
};

struct GuestCpuRunResult {
    GuestExitReason reason = GuestExitReason::BackendFailure;
    std::uint64_t instructionsExecuted = 0;
    std::uint64_t guestProgramCounter = 0;
    std::wstring diagnostic;
};

// Contract for a future ARM64 guest execution backend.
// This interface deliberately contains no pretend interpreter or JIT implementation.
class IGuestCpuBackend {
public:
    virtual ~IGuestCpuBackend() = default;

    virtual bool Initialize(
        const GuestCpuConfig& config,
        std::wstring& error
    ) = 0;

    virtual GuestCpuRunResult Run(
        std::uint64_t instructionBudget
    ) = 0;

    virtual void Reset() = 0;
};

} // namespace macdows::core
