# MacDows

**Apple Silicon macOS compatibility research for Windows.**

MacDows is an independent, from-scratch project. It is separate from MacWin and does not use Stela or iDroid as a codebase.

## Current status

The first milestone is a native Windows desktop shell that can select an IPSW file and perform basic file/container checks. This is not yet a macOS emulator and does not boot macOS.

## Planned architecture

- **Desktop application:** native Win32/C++20 interface.
- **Image inspection:** inspect IPSW container metadata and identify relevant restore assets.
- **Guest CPU:** research and implement an ARM64-to-x86-64 execution strategy.
- **Virtual platform:** define guest firmware and virtual device interfaces.
- **Graphics:** investigate a guest graphics abstraction and host translation path.
- **Runtime:** coordinate CPU, memory, devices, storage, and diagnostics.

Each subsystem will be developed and tested independently. No boot-chain or firmware modifications are part of the initial milestone.

## Build

Requirements:
- Windows 10/11 x64
- Visual Studio 2022 Build Tools or Visual Studio with the C++ desktop workload
- CMake 3.24+

From a Visual Studio Developer PowerShell:

```powershell
cmake -S . -B build
cmake --build build --config Release
.\build\Release\MacDows.exe
```

## Project principles

1. Original implementation; no copied Stela or iDroid code.
2. Keep the Windows application separate from the emulation core.
3. Make limitations visible instead of claiming unsupported compatibility.
4. Add automated tests before integrating complex subsystems.

## License

License selection is pending. Do not assume this project grants rights to Apple's software, firmware, trademarks, or restore images.
