#include "macdows/ipsw/ipsw_inspector.hpp"

#include <miniz.h>
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <limits>
#include <string_view>
#include <utility>

namespace macdows::ipsw {
namespace {

constexpr mz_uint kMaximumEntries = 250000;

std::string LowerAscii(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char ch) {
            if (ch >= 'A' && ch <= 'Z') {
                return static_cast<char>(ch - 'A' + 'a');
            }
            return static_cast<char>(ch);
        });
    return value;
}

EntryKind Classify(const std::string& archivePath) {
    const std::string path = LowerAscii(archivePath);

    if (path == "buildmanifest.plist" ||
        path.ends_with("/buildmanifest.plist")) {
        return EntryKind::BuildManifest;
    }

    if (path == "restore.plist" ||
        path.ends_with("/restore.plist")) {
        return EntryKind::RestoreMetadata;
    }

    if (path.find("kernelcache") != std::string::npos) {
        return EntryKind::KernelCache;
    }

    if (path.find("devicetree") != std::string::npos) {
        return EntryKind::DeviceTree;
    }

    if (path.find("iboot") != std::string::npos ||
        path.find("bootloader") != std::string::npos) {
        return EntryKind::Bootloader;
    }

    if (path.find("sep-firmware") != std::string::npos) {
        return EntryKind::SepFirmware;
    }

    if (path.starts_with("firmware/") ||
        path.find("/firmware/") != std::string::npos) {
        return EntryKind::Firmware;
    }

    return EntryKind::Other;
}

std::wstring ZipError(mz_zip_archive& archive) {
    const char* message = mz_zip_get_error_string(mz_zip_get_last_error(&archive));
    if (message == nullptr) {
        return L"Unknown ZIP parser error.";
    }

    const int required = MultiByteToWideChar(
        CP_UTF8, 0, message, -1, nullptr, 0
    );
    if (required <= 1) {
        return L"ZIP archive could not be read.";
    }

    std::wstring converted(static_cast<std::size_t>(required), L'\0');
    MultiByteToWideChar(
        CP_UTF8, 0, message, -1, converted.data(), required
    );
    converted.resize(static_cast<std::size_t>(required - 1));
    return converted;
}

} // namespace

const char* ToString(EntryKind kind) {
    switch (kind) {
    case EntryKind::BuildManifest: return "Build manifest";
    case EntryKind::RestoreMetadata: return "Restore metadata";
    case EntryKind::KernelCache: return "Kernel cache";
    case EntryKind::DeviceTree: return "Device tree";
    case EntryKind::Bootloader: return "Bootloader";
    case EntryKind::SepFirmware: return "SEP firmware";
    case EntryKind::Firmware: return "Firmware";
    case EntryKind::Other: return "Other";
    }
    return "Unknown";
}

bool Inspect(
    const std::filesystem::path& imagePath,
    Inspection& result,
    std::wstring& error
) {
    result = {};
    error.clear();

    FILE* file = nullptr;
    if (_wfopen_s(&file, imagePath.c_str(), L"rb") != 0 || file == nullptr) {
        error = L"Windows could not open the selected file.";
        return false;
    }

    mz_zip_archive archive{};
    mz_zip_zero_struct(&archive);

    if (!mz_zip_reader_init_cfile(&archive, file, 0, 0)) {
        error = L"Invalid or unsupported ZIP archive: " + ZipError(archive);
        std::fclose(file);
        return false;
    }

    bool success = true;
    const mz_uint count = mz_zip_reader_get_num_files(&archive);

    if (count > kMaximumEntries) {
        error = L"Archive contains more entries than the inspection limit allows.";
        success = false;
    } else {
        result.entryCount = static_cast<std::uint32_t>(count);
        result.isZip64 = mz_zip_is_zip64(&archive) != MZ_FALSE;
        result.archiveBytes = mz_zip_get_archive_size(&archive);
        result.entries.reserve(count);

        for (mz_uint index = 0; index < count; ++index) {
            mz_zip_archive_file_stat stat{};

            if (!mz_zip_reader_file_stat(&archive, index, &stat)) {
                error = L"Could not read ZIP central-directory entry " +
                    std::to_wstring(index) + L": " + ZipError(archive);
                success = false;
                break;
            }

            ArchiveEntry entry;
            entry.path = stat.m_filename;
            entry.compressedBytes = stat.m_comp_size;
            entry.uncompressedBytes = stat.m_uncomp_size;
            entry.isDirectory = stat.m_is_directory != MZ_FALSE;
            entry.isEncrypted = stat.m_is_encrypted != MZ_FALSE;
            entry.isSupported = stat.m_is_supported != MZ_FALSE;
            entry.kind = Classify(entry.path);

            if (!entry.isSupported) {
                ++result.unsupportedEntryCount;
            }

            if (entry.kind == EntryKind::BuildManifest) {
                result.hasBuildManifest = true;
            } else if (entry.kind == EntryKind::RestoreMetadata) {
                result.hasRestoreMetadata = true;
            }

            if (std::numeric_limits<std::uint64_t>::max() -
                    result.totalUncompressedBytes < entry.uncompressedBytes) {
                result.totalUncompressedBytes =
                    std::numeric_limits<std::uint64_t>::max();
            } else {
                result.totalUncompressedBytes += entry.uncompressedBytes;
            }

            result.entries.push_back(std::move(entry));
        }
    }

    mz_zip_reader_end(&archive);
    std::fclose(file);

    if (!success) {
        result = {};
        return false;
    }

    return true;
}

} // namespace macdows::ipsw
