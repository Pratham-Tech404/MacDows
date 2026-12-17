# A64 decoder scope

The first CPU milestone now includes a small interpreter for a deliberately limited instruction subset. The decoder converts a 32-bit A64 instruction word into a typed description; the single-step executor applies the supported semantics. It does not fetch instructions from guest memory, model exceptions, or implement a JIT.

## Implemented encodings

- NOP
- MOVN, MOVZ, MOVK (move-wide immediate)
- AND, ORR, EOR, ANDS (logical shifted-register)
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

1. Logical immediate and shifted-register operations.
1. Conditional branches and compare-and-branch.
2. Load/store addressing modes.
3. Unit tests from independently verified instruction encodings.

## Initial execution support

The single-step executor currently handles the implemented encodings above:

- NOP advances PC by four bytes.
- ADD/SUB immediate performs 32-bit or 64-bit arithmetic, including the optional immediate shift.
- MOVN, MOVZ, and MOVK implement 32-bit and 64-bit move-wide immediate operations.
- AND, ORR, EOR, and ANDS implement logical operations with LSL, LSR, ASR, or ROR applied to the second source register.
- ANDS updates N and Z from the result and clears C and V.
- ADD/SUB with flag-setting updates NZCV.
- B and BL apply signed PC-relative byte offsets; BL saves the next PC in X30.
- RET loads PC from its selected general-purpose register.

The initial CPU state contains X0-X30, SP, PC, and NZCV. Register 31 is interpreted according to the ADD/SUB-immediate encoding rules. Unknown instructions leave the state unchanged and return an unsupported status.

This is a unit-testable interpreter core, not a bootable guest CPU. It has no instruction fetch loop, memory subsystem, exception levels, interrupts, system registers, or load/store execution.
