---
hide:
  - navigation
---

# CD-i SDK

<!-- include README.md "" -->

```sh
clang --target=m68k-cdi -O2 hello.c -o hello
```

## Contents of the SDK

The SDK has these parts:

- The C library. This is [picolibc](https://github.com/clang-retro/picolibc)
  with an OS-9 layer (startup code, `malloc`, files, directories and
  time). The compiler-rt builtins are also in the sysroot. All of these
  are 68000 code.
- `<os9calls.h>`. This header has an inline function for each OS-9
  system call.
- `<os9.h>`. This header has the error codes, the `I$GetStt` and
  `I$SetStt` codes, the module header and the helper functions of
  `libcdi.a`.
- `<cdi.h>` and [libcdi](libcdi.md): the display, the controller, sound
  effects, and video and music from the disc. They come from the CD-i
  toolkit.
- Examples, and `os9run`, a small OS-9 emulator for tests.
- `mkcdi`, which makes CD-i disc images, and `cdi-mame-run`, which runs a
  program on CD-RTOS in MAME (with player ROMs that you supply).
- [Asset tools](assets.md) for pictures, sounds, streams, CD-i Bridge
  discs and patches.
- A [CD-i common layer](sdk-samples.md) for the OpenGL screen savers of
  a Win32 SDK of your own, over softgl.

## Supported targets

| Triple | System | Defines |
| --- | --- | --- |
| `m68k-cdi` | CD-RTOS on the Philips CD-i | `OSK`, `__OS9__`, `__CDI__`, `__CDRTOS__` |
| `m68k-cdrtos` | The same as `m68k-cdi` | The same as `m68k-cdi` |
| `m68k-os9` | OS-9/68K | `OSK`, `__OS9__` |

The two triples make the same code. They use different sysroots:
`m68k-cdi/` and `m68k-os9/`. The package has only the `m68k-cdi`
sysroot. For `m68k-os9`, use `--sysroot` with the path of that sysroot.
