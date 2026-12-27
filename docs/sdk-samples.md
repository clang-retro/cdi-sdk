# Screen savers from a Win32 SDK

`tools/build-sdk-savers.sh` builds the OpenGL screen saver Flower Box
(`SCRSAVE/FLWBOX`) of a Win32 SDK for the CD-i. You must supply the SDK
(the Windows NT 3.51 or the Windows 95 SDK). cdi-sdk does not contain
the files of the SDK, and it does not download them. Do not distribute
the result unless the license of your SDK lets you.

The savers menu of `examples/kit/savers` has our own Flower Box. That
version is fast. The SDK version shows the original code, but it is very
slow on the CD-i (refer to [Speed](#speed)).

## How to build it

You must have a copy of [softgl](https://github.com/clang-retro/softgl).

```sh
CC=path/to/clang-retro/bin/clang tools/build-sdk-savers.sh \
  --sdk path/to/your/sdk --softgl path/to/softgl --out out
```

The script does these steps:

1. It finds the folder `SCRSAVE/FLWBOX` in the SDK (in upper or lower
   case).
2. It copies the C files and the headers into `out/src`. It changes the
   file names to lower case, the line ends to LF, and `\` to `/` in the
   `#include` paths.
3. It builds softgl for the CD-i with `-Os` into `out/softgl`.
4. It compiles the saver with the CD-i common layer and links
   `out/CDI_FLWBOX.APP`.
5. It makes the CD-i Bridge disc `out/flwbox.bin` and `out/flwbox.cue`.

Run the disc in MAME as [Running programs](running.md) tells. Push a
button to stop the saver.

## The CD-i common layer

The screen savers of the SDK use the code of the `SCRSAVE/COMMON`
folder. On the CD-i, `sdk-samples/sscdi.c` replaces that code. The
headers in `sdk-samples/include` replace the Windows headers that the
saver includes (`windows.h`, `commctrl.h`, `scrnsave.h`, `sscommon.h`,
`gl/gl.h`, `gl/glu.h` and `gl/glaux.h`). We wrote these files. They
contain only the parts that the saver uses.

The common layer does these steps:

1. It calls `ss_Init` of the saver. The saver gives its settings.
2. It gets the size of the floating window from the saver. It makes a
   softgl context and a 32-bit frame of that size.
3. It calls the init function of the saver.
4. For each frame, it calls the update function of the saver. Then it
   changes the frame to the colours of the screen (a 6 x 6 x 6 colour
   cube with an ordered dither) and shows it at the position of the
   floating window. The window moves and bounces at the edges of the
   screen.
5. A button stops the program.

The CD-i has no dialog boxes. Thus the configuration dialog of the saver
does nothing. The saver reads its settings from the registry. On the
CD-i, `SSCDI_SETTINGS` gives the settings as pairs of a name and a
value. The default is `{1005,2},{1007,10}`: the smallest complexity
(1005) and the smallest size (1007). For example, this setting gives the
checks pattern (1006 = 500) and a larger size:

```sh
SSCDI_SETTINGS="{1005,2},{1007,30},{1006,500}" tools/build-sdk-savers.sh ...
```

The numbers are the `IDS_CONFIG_...` values in `RSRC.H` of the sample.

## Speed

The saver calculates in `float`. The 68070 has no floating-point unit,
and softgl does the lighting and the depth test for each vertex and
each pixel. In MAME, one frame takes these times:

| Settings | Window | Time for each frame |
| --- | --- | --- |
| Complexity 2, size 10 (the default of this script) | 99 x 99 | 8 seconds |
| Complexity 4, size 55 | 174 x 174 | 30 seconds |

The program has about 470K of code. A larger program does not load into
the memory of the player.

## Debugging

Compile `sscdi.c` with `-DSSCDI_DEBUG` to write messages to the
standard error output: the size of the window, the end of the init
function, and the time for each 8 frames.
