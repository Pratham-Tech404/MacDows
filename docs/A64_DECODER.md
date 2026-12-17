# A64 decoder scope

The first CPU milestone is an instruction decoder, not an emulator. It converts a 32-bit A64 instruction word into a typed description. It does not execute instructions, model exceptions, access guest memory, or implement a JIT.

## Implemented encodings

- NOP
- ADD (immediate)
- SUB (immediate)
- B (immediate)
- BL (immediate)
- RET

For the supported instructions, the decoder exposes the relevant registers, operand width, immediate value, shift amount, flag-setting bit, and branch displacement.

## Decoder contract

- A64 instructions are fixed-width 32-bit words.
- Branch displacements are returned as signed byte offsets relative to the current instruction address.
- Register fields are decoded as encoded. Special architectural meanings such as register 31 as SP or ZR must be applied by the execution layer according to the instruction.
- Unrecognized encodings return `Opcode::Unknown`. The decoder must never guess.

## Next decoder work

1. MOVZ, MOVN, and MOVK.
2. Logical immediate and shifted-register operations.
3. Conditional branches and compare-and-branch.
4. Load/store addressing modes.
5. Unit tests from independently verified instruction encodings.

A decoded instruction is not automatically a supported guest instruction. Execution semantics and architectural state are separate milestones.
