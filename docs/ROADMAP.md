# Engineering roadmap

## Milestone 0.1: Windows application shell

- [x] Native Win32 window
- [x] IPSW file picker
- [x] Initial guest CPU backend interface
- [ ] Build and smoke-test on Windows x64

## Milestone 0.2: Read-only IPSW inspection

- [x] Add a pinned ZIP-reading dependency (miniz 3.0.2)
- [x] Read the archive central directory
- [x] Identify BuildManifest.plist and Restore.plist
- [x] Classify common kernel, device-tree, bootloader, SEP, and firmware entries
- [x] Report ZIP64 and encrypted/unsupported entries
- [x] Keep inspection read-only; do not extract archive contents
- [x] Add synthetic archive tests
- [ ] Test against multiple real IPSW files on Windows
- [ ] Confirm Windows and Linux CI builds pass

## Milestone 0.3: CPU research prototype

- [x] Document the initial A64 decoder scope
- [x] Define a typed decoded-instruction structure
- [x] Implement initial decoding for NOP, ADD/SUB immediate, B/BL, and RET
- [x] Add isolated decoder tests
- [x] Add a minimal CPU state and single-step execution semantics for the supported subset
- [x] Expand decoder and interpreter coverage to MOVN, MOVZ, and MOVK
- [x] Add logical shifted-register operations (AND, ORR, EOR, ANDS) with LSL/LSR/ASR/ROR
- [ ] Expand coverage to conditional branches and load/store instructions
- [ ] Evaluate interpreter performance before considering JIT compilation

## Later milestones

- [ ] Guest physical memory model
- [ ] Exception and interrupt model
- [ ] Virtual platform and device interfaces
- [ ] Guest firmware research
- [ ] Graphics, storage, audio, networking, and input backends
- [ ] End-to-end compatibility testing

## Non-goals for the initial prototype

- No claim of booting macOS
- No firmware flashing or host boot-chain modification
- No disabling host security features
- No reuse of Stela or iDroid source code
