#include "macdows/ipsw/ipsw_inspector.hpp"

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

} // namespace

int main() {
    try {
        TestValidArchive();
        TestInvalidArchive();
        std::cout << "MacDows IPSW inspector tests passed.\n";
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "Test failure: " << exception.what() << '\n';
        return 1;
    }
}
