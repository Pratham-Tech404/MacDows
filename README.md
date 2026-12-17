# MacDows

**Apple Silicon macOS compatibility research for Windows.**

MacDows is an independent, from-scratch project. It is separate from MacWin and does not use Stela or iDroid as a codebase.

## Current status

The native Windows shell can select an IPSW and inspect its ZIP central directory using miniz. It reports archive entries and identifies common restore assets such as `BuildManifest.plist`, `Restore.plist`, kernel caches, device trees, bootloader files, and firmware.

**This is an archive inspector, not a macOS emulator.** It does not extract files, execute guest code, or boot macOS.

## Architecture

- **Desktop application:** native Win32/C++20 interface.
- **Image inspection:** read-only IPSW ZIP metadata inspection.
- **Guest CPU:** initial A64 decoder and single-step interpreter for NOP, MOVN/MOVZ/MOVK, logical shifted-register operations, ADD/SUB immediate, B/BL, and RET. No guest memory or boot loop exists yet.
- **Virtual platform:** planned guest memory, firmware, and device interfaces.
- **Graphics:** planned guest graphics abstraction and host translation path.
- **Runtime:** planned coordination of CPU, memory, devices, storage, and diagnostics.

## Build

Requirements:
- Windows 10/11 x64
- Visual Studio 2022 with the C++ desktop workload
- CMake 3.24+
- Git available on PATH (CMake FetchContent retrieves miniz 3.0.2)

From a Visual Studio Developer PowerShell:

```powershell
cmake -S . -B build
cmake --build build --config Release
.\build\Release\MacDows.exe
```

The first configure downloads the pinned miniz dependency. The inspector reads the ZIP central directory only; it does not decompress archive entries. The portable IPSW inspection library, initial A64 decoder, and synthetic tests can also be built on Linux. The native desktop application is Windows-only.

## Project principles

1. Original implementation; no copied Stela or iDroid code.
2. Keep the Windows application separate from the emulation core.
3. Make limitations visible instead of claiming unsupported compatibility.
4. Treat restore images as untrusted input and inspect them read-only.
5. Add automated tests before integrating complex subsystems.

## Legal and compatibility note

Apple restore images and macOS are Apple's software. This project does not grant rights to Apple's software, firmware, trademarks, or restore images. Compatibility and licensing questions require separate review.

## License

License selection is pending.
