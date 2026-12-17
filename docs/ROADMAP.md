# Engineering roadmap

## Milestone 0.1: Windows application shell

- [x] Native Win32 window
- [x] IPSW file picker
- [x] Basic ZIP signature check
- [x] File-size reporting
- [x] Initial guest CPU backend interface
- [ ] Build and smoke-test on Windows x64

## Milestone 0.2: IPSW inspection

- [ ] Add a maintained ZIP-reading dependency
- [ ] Read the archive central directory safely
- [ ] Locate and report restore metadata
- [ ] Validate archive structure and report malformed entries
- [ ] Keep inspection read-only

## Milestone 0.3: CPU research prototype

- [ ] Document the required ARMv8-A instruction-set subset
- [ ] Implement a small, test-driven ARM64 decoder
- [ ] Add isolated instruction semantic tests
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
