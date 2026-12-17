#include "macdows/ipsw/ipsw_inspector.hpp"
#include "macdows/cpu/arm64_decoder.hpp"
#include "macdows/cpu/arm64_executor.hpp"

#include <miniz.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void Require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

std::filesystem::path CreateFixtureArchive() {
    mz_zip_archive writer{};
    mz_zip_zero_struct(&writer);

    Require(
        mz_zip_writer_init_heap(&writer, 0, 1024),
        "Could not initialize in-memory ZIP writer."
    );

    const std::string manifest = "<?xml version=\"1.0\"?><plist/>";
    const std::string restore = "<?xml version=\"1.0\"?><plist/>";
    const std::string kernel = "synthetic-kernel-entry";
    const std::string deviceTree = "synthetic-device-tree";
    const std::string sep = "synthetic-sep-firmware";

    Require(mz_zip_writer_add_mem(
        &writer, "BuildManifest.plist", manifest.data(),
        manifest.size(), MZ_DEFAULT_COMPRESSION), "Could not add manifest.");
    Require(mz_zip_writer_add_mem(
        &writer, "Restore.plist", restore.data(),
        restore.size(), MZ_DEFAULT_COMPRESSION), "Could not add restore metadata.");
    Require(mz_zip_writer_add_mem(
        &writer, "kernelcache.release", kernel.data(),
        kernel.size(), MZ_DEFAULT_COMPRESSION), "Could not add kernel cache.");
    Require(mz_zip_writer_add_mem(
        &writer, "DeviceTree.test", deviceTree.data(),
        deviceTree.size(), MZ_DEFAULT_COMPRESSION), "Could not add device tree.");
    Require(mz_zip_writer_add_mem(
        &writer, "Firmware/sep-firmware.test", sep.data(),
        sep.size(), MZ_DEFAULT_COMPRESSION), "Could not add SEP firmware.");

    void* archiveBytes = nullptr;
    size_t archiveSize = 0;
    Require(
        mz_zip_writer_finalize_heap_archive(&writer, &archiveBytes, &archiveSize),
        "Could not finalize test ZIP archive."
    );
    mz_zip_writer_end(&writer);

    const auto path = std::filesystem::temp_directory_path() /
        "macdows-inspector-fixture.ipsw";

    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        Require(output.good(), "Could not create test IPSW file.");
        output.write(
            static_cast<const char*>(archiveBytes),
            static_cast<std::streamsize>(archiveSize)
        );
        Require(output.good(), "Could not write test IPSW file.");
    }

    mz_free(archiveBytes);
    return path;
}

void TestValidArchive() {
    const auto fixture = CreateFixtureArchive();

    macdows::ipsw::Inspection inspection;
    std::string error;
    const bool ok = macdows::ipsw::Inspect(fixture, inspection, error);

    std::error_code ignored;
    std::filesystem::remove(fixture, ignored);

    Require(ok, "Inspector rejected a valid synthetic archive.");
    Require(error.empty(), "Valid archive returned an error.");
    Require(inspection.entryCount == 5, "Unexpected archive entry count.");
    Require(inspection.hasBuildManifest, "BuildManifest.plist was not detected.");
    Require(inspection.hasRestoreMetadata, "Restore.plist was not detected.");
    Require(
        inspection.totalUncompressedBytes > 0,
        "Uncompressed size was not accumulated."
    );

    bool foundKernel = false;
    bool foundDeviceTree = false;
    bool foundSep = false;

    for (const auto& entry : inspection.entries) {
        foundKernel |= entry.kind == macdows::ipsw::EntryKind::KernelCache;
        foundDeviceTree |= entry.kind == macdows::ipsw::EntryKind::DeviceTree;
        foundSep |= entry.kind == macdows::ipsw::EntryKind::SepFirmware;
    }

    Require(foundKernel, "Kernel cache entry was not classified.");
    Require(foundDeviceTree, "Device tree entry was not classified.");
    Require(foundSep, "SEP firmware entry was not classified.");
}

void TestInvalidArchive() {
    const auto path = std::filesystem::temp_directory_path() /
        "macdows-invalid-fixture.ipsw";

    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output << "this is not a ZIP archive";
    }

    macdows::ipsw::Inspection inspection;
    std::string error;
    const bool ok = macdows::ipsw::Inspect(path, inspection, error);

    std::error_code ignored;
    std::filesystem::remove(path, ignored);

    Require(!ok, "Inspector accepted a non-ZIP file.");
    Require(!error.empty(), "Invalid archive did not return a diagnostic.");
}

void TestA64Decoder() {
    using macdows::cpu::DecodeA64;
    using macdows::cpu::Opcode;

    const auto nop = DecodeA64(0xD503201Fu);
    Require(nop.opcode == Opcode::Nop, "NOP was not decoded.");

    const auto add = DecodeA64(0x91000420u); // ADD X0, X1, #1
    Require(add.opcode == Opcode::AddImmediate, "ADD immediate was not decoded.");
    Require(add.is64Bit, "64-bit ADD width was not preserved.");
    Require(add.rd == 0 && add.rn == 1, "ADD registers were decoded incorrectly.");
    Require(add.immediate == 1 && add.shift == 0, "ADD immediate was decoded incorrectly.");

    const auto sub = DecodeA64(0x51048C62u); // SUB W2, W3, #0x123
    Require(sub.opcode == Opcode::SubImmediate, "SUB immediate was not decoded.");
    Require(!sub.is64Bit, "32-bit SUB width was not preserved.");
    Require(sub.rd == 2 && sub.rn == 3, "SUB registers were decoded incorrectly.");
    Require(sub.immediate == 0x123, "SUB immediate value was decoded incorrectly.");

    const auto branch = DecodeA64(0x14000002u); // B +8
    Require(branch.opcode == Opcode::Branch, "B was not decoded.");
    Require(branch.branchOffset == 8, "Positive branch offset is incorrect.");

    const auto branchLink = DecodeA64(0x97FFFFFFu); // BL -4
    Require(branchLink.opcode == Opcode::BranchLink, "BL was not decoded.");
    Require(branchLink.branchOffset == -4, "Negative branch offset is incorrect.");

    const auto ret = DecodeA64(0xD65F03C0u); // RET X30
    Require(ret.opcode == Opcode::Return, "RET was not decoded.");
    Require(ret.rn == 30, "RET source register is incorrect.");


    const auto movz = DecodeA64(0xD2824680u); // MOVZ X0, #0x1234
    Require(movz.opcode == Opcode::MoveWide, "MOVZ was not decoded.");
    Require(movz.moveWideKind == macdows::cpu::MoveWideKind::MoveZero,
        "MOVZ operation kind is incorrect.");
    Require(movz.is64Bit && movz.rd == 0 && movz.immediate == 0x1234,
        "MOVZ operands are incorrect.");

    const auto movn = DecodeA64(0x92800001u); // MOVN X1, #0
    Require(movn.opcode == Opcode::MoveWide, "MOVN was not decoded.");
    Require(movn.moveWideKind == macdows::cpu::MoveWideKind::MoveNot,
        "MOVN operation kind is incorrect.");

    const auto movk = DecodeA64(0xF2B579A0u); // MOVK X0, #0xABCD, LSL #16
    Require(movk.opcode == Opcode::MoveWide, "MOVK was not decoded.");
    Require(movk.moveWideKind == macdows::cpu::MoveWideKind::MoveKeep,
        "MOVK operation kind is incorrect.");
    Require(movk.shift == 16 && movk.immediate == 0xABCD,
        "MOVK immediate shift or value is incorrect.");

    const auto invalidW = DecodeA64(0x72C00000u); // Reserved W-form halfword.
    Require(invalidW.opcode == Opcode::Unknown,
        "Reserved 32-bit MOV-wide halfword was accepted.");


    const auto andShifted = DecodeA64(0x8A020020u); // AND X0, X1, X2
    Require(andShifted.opcode == Opcode::LogicalShifted,
        "Logical shifted-register instruction was not decoded.");
    Require(andShifted.logicalKind == macdows::cpu::LogicalKind::And,
        "AND operation kind is incorrect.");
    Require(andShifted.rn == 1 && andShifted.rm == 2 && andShifted.rd == 0,
        "Logical shifted-register operands are incorrect.");

    const auto eorShifted = DecodeA64(0xCA021024u); // EOR X4, X1, X2, LSL #4
    Require(eorShifted.logicalKind == macdows::cpu::LogicalKind::Xor,
        "EOR operation kind is incorrect.");
    Require(eorShifted.shiftKind == macdows::cpu::ShiftKind::Lsl &&
        eorShifted.shift == 4, "LSL shift fields are incorrect.");

    const auto lsr = DecodeA64(0x8A421026u); // AND X6, X1, X2, LSR #4
    Require(lsr.shiftKind == macdows::cpu::ShiftKind::Lsr && lsr.shift == 4,
        "LSR shift fields are incorrect.");

    const auto asr = DecodeA64(0xAA8207E7u); // ORR X7, XZR, X2, ASR #1
    Require(asr.shiftKind == macdows::cpu::ShiftKind::Asr && asr.shift == 1,
        "ASR shift fields are incorrect.");

    const auto ror = DecodeA64(0xCAC223E8u); // EOR X8, XZR, X2, ROR #8
    Require(ror.shiftKind == macdows::cpu::ShiftKind::Ror && ror.shift == 8,
        "ROR shift fields are incorrect.");

    const auto invalidLogicalW = DecodeA64(0x0A028020u);
    Require(invalidLogicalW.opcode == Opcode::Unknown,
        "Out-of-range 32-bit logical shift was accepted.");

    const auto unknown = DecodeA64(0xFFFFFFFFu);
    Require(unknown.opcode == Opcode::Unknown, "Unknown instruction was misclassified.");
}

void TestA64Execution() {
    using macdows::cpu::CpuState;
    using macdows::cpu::Step;
    using macdows::cpu::StepStatus;

    CpuState state;
    state.pc = 0x1000;
    state.x[1] = 41;

    auto step = Step(state, 0x91000420u); // ADD X0, X1, #1
    Require(step.status == StepStatus::Executed, "ADD did not execute.");
    Require(state.x[0] == 42, "ADD produced an incorrect result.");
    Require(state.pc == 0x1004, "ADD did not advance PC by four bytes.");

    state.pc = 0x1100;
    state.x[3] = 0x200;
    step = Step(state, 0x51048C62u); // SUB W2, W3, #0x123
    Require(step.status == StepStatus::Executed, "SUB did not execute.");
    Require(state.x[2] == 0xDD, "32-bit SUB result or zero-extension is incorrect.");

    state.pc = 0x1200;
    state.x[1] = UINT64_MAX;
    step = Step(state, 0xB1000420u); // ADDS X0, X1, #1
    Require(step.status == StepStatus::Executed, "ADDS did not execute.");
    Require(state.x[0] == 0, "ADDS did not wrap to zero.");
    Require(state.z && state.c && !state.n && !state.v,
        "ADDS NZCV flags are incorrect for unsigned wraparound.");


    state.pc = 0x3000;
    step = Step(state, 0xD2824680u); // MOVZ X0, #0x1234
    Require(step.status == StepStatus::Executed, "MOVZ did not execute.");
    Require(state.x[0] == 0x1234, "MOVZ produced an incorrect value.");

    step = Step(state, 0xF2B579A0u); // MOVK X0, #0xABCD, LSL #16
    Require(step.status == StepStatus::Executed, "MOVK did not execute.");
    Require(state.x[0] == 0xABCD1234, "MOVK did not preserve untouched halfwords.");

    step = Step(state, 0x92800001u); // MOVN X1, #0
    Require(step.status == StepStatus::Executed, "MOVN did not execute.");
    Require(state.x[1] == UINT64_MAX, "MOVN did not invert the shifted immediate.");

    step = Step(state, 0x52BFFFE2u); // MOVZ W2, #0xFFFF, LSL #16
    Require(step.status == StepStatus::Executed, "32-bit MOVZ did not execute.");
    Require(state.x[2] == 0xFFFF0000ULL, "32-bit MOVZ did not zero-extend.");

    step = Step(state, 0x72824682u); // MOVK W2, #0x1234
    Require(step.status == StepStatus::Executed, "32-bit MOVK did not execute.");
    Require(state.x[2] == 0xFFFF1234ULL, "32-bit MOVK did not preserve the selected word.");


    state.pc = 0x4000;
    state.x[1] = 0xF0F0;
    state.x[2] = 0xFF00;
    step = Step(state, 0x8A020020u); // AND X0, X1, X2
    Require(step.status == StepStatus::Executed && state.x[0] == 0xF000,
        "AND shifted-register result is incorrect.");

    state.x[1] = 0xFFFF0000AAAA0000ULL;
    state.x[2] = 0xFF;
    step = Step(state, 0x2A020023u); // ORR W3, W1, W2
    Require(step.status == StepStatus::Executed &&
        state.x[3] == 0xAAAA00FFULL,
        "32-bit ORR result or zero-extension is incorrect.");

    state.x[1] = 0x10;
    state.x[2] = 0x3;
    step = Step(state, 0xCA021024u); // EOR X4, X1, X2, LSL #4
    Require(step.status == StepStatus::Executed && state.x[4] == 0x20,
        "EOR with LSL did not produce the expected result.");

    state.x[1] = UINT64_MAX;
    state.x[2] = 0xF0;
    step = Step(state, 0x8A421026u); // AND X6, X1, X2, LSR #4
    Require(step.status == StepStatus::Executed && state.x[6] == 0xF,
        "Logical right shift result is incorrect.");

    state.x[2] = 0x8000000000000000ULL;
    step = Step(state, 0xAA8207E7u); // ORR X7, XZR, X2, ASR #1
    Require(step.status == StepStatus::Executed &&
        state.x[7] == 0xC000000000000000ULL,
        "Arithmetic right shift did not preserve the sign bit.");

    state.x[2] = 0x0123456789ABCDEFULL;
    step = Step(state, 0xCAC223E8u); // EOR X8, XZR, X2, ROR #8
    Require(step.status == StepStatus::Executed &&
        state.x[8] == 0xEF0123456789ABCDULL,
        "Rotate right result is incorrect.");

    state.x[1] = 0xF0;
    state.x[2] = 0x0F;
    step = Step(state, 0xEA020025u); // ANDS X5, X1, X2
    Require(step.status == StepStatus::Executed && state.x[5] == 0,
        "ANDS result is incorrect.");
    Require(state.z && !state.n && !state.c && !state.v,
        "ANDS did not set logical NZCV flags correctly.");

    state.pc = 0x1300;
    step = Step(state, 0x14000002u); // B +8
    Require(step.status == StepStatus::Executed, "B did not execute.");
    Require(state.pc == 0x1308, "B target is incorrect.");

    state.pc = 0x2000;
    step = Step(state, 0x97FFFFFFu); // BL -4
    Require(step.status == StepStatus::Executed, "BL did not execute.");
    Require(state.pc == 0x1FFC, "BL target is incorrect.");
    Require(state.x[30] == 0x2004, "BL did not save the return address in X30.");

    state.x[30] = 0xABCDEF00;
    step = Step(state, 0xD65F03C0u); // RET X30
    Require(step.status == StepStatus::Executed, "RET did not execute.");
    Require(state.pc == 0xABCDEF00, "RET did not branch to X30.");

    const auto previousPc = state.pc;
    step = Step(state, 0xFFFFFFFFu);
    Require(step.status == StepStatus::UnsupportedInstruction,
        "Unknown instruction was incorrectly executed.");
    Require(state.pc == previousPc, "Unknown instruction changed the PC.");
}

} // namespace

int main() {
    try {
        TestValidArchive();
        TestInvalidArchive();
        TestA64Decoder();
        TestA64Execution();
        std::cout << "MacDows core tests passed.\n";
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "Test failure: " << exception.what() << '\n';
        return 1;
    }
}
