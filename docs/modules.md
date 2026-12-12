# The program module format

`llvm-elf2os9` changes the ELF file from the linker into an OS-9/68K
program module. This page tells how. The OS-9 Technical Manual gives the
full module format.

## Addresses in the ELF file

The `os9.ld` script of the sysroot sets these addresses:

- The module starts at 0x10000000. The header is 0x48 bytes, so the code
  starts at 0x10000048. Constant data follows the code.
- The data area starts at address 0. The initialized data is first, then
  the bss.

`llvm-elf2os9` puts the sections at or above 0x10000000 in the module,
and the sections below it in the data area. Use `--module-base` to set
a different start address.

## The module

The module has these parts, in this sequence:

1. The header (0x48 bytes). The type is program (1), the language is
   68000 object code (1), and the module is reentrant.
2. The code and the constant data.
3. The initialized data: its offset in the data area (0), its size, and
   the bytes.
4. The initialized references. These are the offsets of the pointers in
   the initialized data. The first table has the pointers to the module.
   The second table has the pointers to the data area. The kernel adds
   the module address or the data area address to each pointer.
5. The module name.
6. The CRC (3 bytes).

The header gives the execution offset (`_start`), the data area size
(initialized data and bss) and the stack size. The kernel adds the
stack size and the parameter size to the data area size.

## Relocations

The linker keeps the relocations (`--emit-relocs`). `llvm-elf2os9`
examines each relocation:

- A 32-bit address in the initialized data becomes an initialized
  reference.
- A 32-bit address of the module in the code is an error, because the
  module must not change. A 32-bit address of the data area in the code
  is a constant offset, which is correct.
- A 16-bit address in the code must point to the data area. Its value
  must be in the range -32768 to 32767. It must not point to an
  undefined weak symbol.
- A PC-relative address must point to the same part (module or data
  area).

If you write assembly code, obey these rules. Read data with
`(sym-0x8000,%a6)`. Call functions with `jsr (sym@PLT,%pc)`, so that
the linker can add a thunk if the function is far. Get other addresses
in the module with `lea (L,%pc),%an` at label `L`, then
`adda.l #sym-L,%an`.

## Options

| Option | Use |
| --- | --- |
| `-o FILE` | The output file. |
| `--name NAME` | The module name. The default is the name of the output file. |
| `--stack N` | The stack size. The default is `__os9_stack_size`, or 8192. |
| `--edition N` | The module edition. The default is `__os9_edition`, or 1. |
| `--revision N` | The revision level of the module. The default is 0. |
| `--module-base ADDR` | The ELF address of the module. The default is 0x10000000. |
| `-v` | Show the sizes of the parts. |
