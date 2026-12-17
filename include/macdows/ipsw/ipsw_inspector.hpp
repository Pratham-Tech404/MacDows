#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace macdows::ipsw {

enum class EntryKind {
    BuildManifest,
    RestoreMetadata,
    KernelCache,
    DeviceTree,
    Bootloader,
    SepFirmware,
    Firmware,
    Other
};

struct ArchiveEntry {
    std::string path;
    std::uint64_t compressedBytes = 0;
    std::uint64_t uncompressedBytes = 0;
    EntryKind kind = EntryKind::Other;
    bool isDirectory = false;
    bool isEncrypted = false;
    bool isSupported = true;
};

struct Inspection {
    std::uint64_t archiveBytes = 0;
    std::uint64_t totalUncompressedBytes = 0;
    std::uint32_t entryCount = 0;
    std::uint32_t unsupportedEntryCount = 0;
    bool isZip64 = false;
    bool hasBuildManifest = false;
    bool hasRestoreMetadata = false;
    std::vector<ArchiveEntry> entries;
};

// Reads only the ZIP central directory. It does not extract or execute archive contents.
bool Inspect(
    const std::filesystem::path& imagePath,
    Inspection& result,
    std::wstring& error
);

const char* ToString(EntryKind kind);

} // namespace macdows::ipsw
