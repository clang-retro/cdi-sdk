# libcdi: display, controller, sound and streams

libcdi gives a C program the hardware of the CD-i: the video chip, the
controller, the audio processor, the CD drive and the Digital Video
Cartridge (MPEG). The API comes from the
[CD-i toolkit](https://github.com/mi16jamie-cmyk/cd-i-Toolkit) (MIT
license). A program for the toolkit compiles with clang and cdi-sdk
without changes.

The functions are in `libcdi.a`, which clang links by default. Include
`<cdi.h>`. The header gives the types `u8`, `u16`, `u32`, `s8`, `s16` and
`s32`.

Unlike the toolkit with GCC, you also have the C library (`printf`,
`malloc`, `<string.h>` and the rest) and C++.

## The frame loop

```c
#include <cdi.h>

int main(void)
{
    if (gfx_init())               /* the display and the controller */
        return 1;
    for (;;) {
        u16 pad = pad_read();     /* one time in each frame */
        /* Move things. */
        gfx_restore();            /* remove the last drawing in this buffer */
        /* Draw. */
        stream_feed();            /* if an MPEG stream plays */
        gfx_swap();               /* show the buffer at the next field */
    }
}
```

## Display

The display is plane A of the MCD212 video chip: 384 x 280 pixels, 256
colours (CLUT8), with two buffers. Colour 0 is transparent. The MPEG
picture or black shows through it.

| Function | Description |
|---|---|
| `int gfx_init(void)` | Sets up the display and the controller. Returns 0 if it is successful. |
| `u8 *gfx_back(void)` | Returns the buffer to draw into: `GFX_W` (384) x `GFX_H` (280) bytes, one colour number for each pixel. |
| `void gfx_swap(void)` | Shows the back buffer at the start of the next field (50 each second on PAL). Then it waits until the other buffer is free. |
| `void gfx_palette(const u32 *rgb, int first, int n)` | Sets the colours `first` to `first + n - 1` from `0x00RRGGBB` values. The chip uses 6 bits of each component. Colour 0 is always transparent. |
| `void gfx_background(const struct gfx_image *im, u8 colour)` | Sets the background that `gfx_restore` puts back: a colour, and a picture on it (or 0). |
| `void gfx_restore(void)` | Puts the background back in each box that this buffer got drawing in last time. Call it at the start of each frame. |
| `void gfx_clear(u8 colour)` | Fills all of the back buffer. |
| `void gfx_clear_both(u8 colour)` | Fills the two buffers. It swaps one time. |
| `void gfx_rect(x, y, w, h, colour)` | Draws a filled rectangle. |
| `void gfx_pixel(x, y, colour)` | Draws one pixel. |
| `void gfx_fill(x, y, w, h, colour)` | Fills a box fast, cut to the screen. `gfx_restore` does not know of it. Use it in programs that draw into `gfx_back()` themselves. |
| `void gfx_triangle(x0, y0, x1, y1, x2, y2, colour)` | Fills a triangle fast, cut to the screen. `gfx_restore` does not know of it. Two triangles that have an edge together do not leave a gap. |
| `void gfx_window(x, y, w, h)` | Cuts all drawing (but not labels) to this box. `gfx_window(0, 0, GFX_W, GFX_H)` removes the limit. |

The library keeps a list of the boxes that it draws into each buffer.
`gfx_restore()` paints the background again only in these boxes. Thus a
frame costs only the time for the things that move. You do not clear the
screen.

## Pictures and sprites

`mkgfx.py` makes a bank of pictures (refer to [Assets](assets.md)). A bank has
up to 255 colours for all its pictures.

```c
struct gfx_bank *bank = gfx_load_bank("GFX.BIN");
gfx_use_palette(bank);                        /* its colours to the display */
const struct gfx_image *ship = gfx_bank_image(bank, IMG_SHIP);
gfx_draw(ship, x, y);                         /* colour 0 is transparent */
gfx_draw_opaque(title, 0, 0);                 /* all the pixels */
```

| Function | Description |
|---|---|
| `struct gfx_bank *gfx_load_bank(const char *name)` | Loads a bank. Returns 0 if it cannot. |
| `void gfx_free_bank(struct gfx_bank *b)` | Gives back the memory of a bank. |
| `int gfx_bank_count(b)` | Returns the number of images. |
| `const u32 *gfx_bank_palette(b)` | Returns the 256 colours of the bank. |
| `const struct gfx_image *gfx_bank_image(b, i)` | Returns image `i`, or 0. |
| `void gfx_use_palette(b)` | Sets all 256 colours of the display from the bank. |
| `void gfx_draw(im, x, y)` | Draws an image. Colour 0 is transparent. |
| `void gfx_draw_opaque(im, x, y)` | Draws all the pixels of an image. |

`struct gfx_image` has `w` and `h` (the size after the crop), `full_w`
and `full_h` (the size of the initial picture), and `x` and `y` (the
position of the crop in it). `mkgfx.py` removes the transparent borders.
`gfx_draw` puts the image where the full picture goes.

## Text

The font has 5 x 7 pixels and the ASCII characters 32 to 126. At scale 1,
a character uses 6 x 8 pixels.

| Function | Description |
|---|---|
| `gfx_text(x, y, "text", colour, scale)` | Draws text. `gfx_restore` removes it in the next frame. |
| `gfx_label(slot, x, y, "text", colour, scale)` | Shows text that stays, for example a score. The library draws it only when it changes, or when other drawing was on it. There are 16 slots of 47 characters. Call it in each frame with the current text. |
| `gfx_label_clear(slot)` | Removes a label. |
| `gfx_text_width("text", scale)` | Returns the width in pixels. |
| `fmt_num(buf, n, digits)` | Writes a number as text, with zeros on the left up to `digits` (0 for no zeros). |

## The controller

| Function | Description |
|---|---|
| `int pad_init(void)` | Opens the pointer device. `gfx_init` calls it. |
| `u16 pad_read(void)` | Call it one time in each frame. Returns the bits that are on: `PAD_UP`, `PAD_DOWN`, `PAD_LEFT`, `PAD_RIGHT`, `PAD_B1`, `PAD_B2`, and `PAD_B12` for the two buttons together (or button 3). |
| `u16 pad_pressed(void)` | Returns the bits that came on at the last `pad_read`. |

The CD-i controller is a pointing device. After each read, the library
puts the pointer back in the centre. The movement since the last read
gives the directions. A direction stays on for some frames after the
last movement, so that a steady push does not flicker.

## Sound effects

```c
sfx_load("SFX.BIN");      /* a bank from mksfx.py, into the audio processor */
sfx_play(SFX_LASER);
sfx_stop();
```

One sound plays at a time. A new sound stops the sound that plays.

## Streams: video and music from the disc

A real-time file from `mkstream.py` plays from the disc while your
program runs. Real-time files must be on a CD-i Bridge disc
(`mkbridge.py`).

| Function | Description |
|---|---|
| `int stream_play("NAME.RTF", flags)` | Starts the file at its start. `STREAM_MPEG` sends MPEG video and audio to the cartridge (if there is no cartridge, the library ignores this flag). `STREAM_ADPCM` sends ADPCM sound to the audio processor. A file can have the two. Returns 0 if it is successful. |
| `int stream_play_part(name, first, sectors, channels, flags)` | Starts a part of a file whose MPEG sectors have the video and the audio submodes, as on a Video CD. It plays the sectors from `first` (counted from 0) for `sectors` sectors (0: to the end of the file). It takes only the channels whose bits are set in `channels` (bit n = channel n). Video sectors go to a ring of 32 sectors and audio sectors to a ring of 16 sectors. Data sectors are not used. Add `STREAM_STILL` to `STREAM_MPEG` for a still picture: the picture shows when all of it has come (when `stream_ended` returns 1). It stays on the screen after `stream_stop`. Returns 0 if it is successful. |
| `void stream_feed(void)` | Gives the MPEG sectors that came from the disc to the cartridge. Call it in each frame while an MPEG stream plays. `gfx_swap` also feeds while it waits. The ring has 32 sectors (0.43 s), so a frame can use up to about 0.4 s. |
| `int stream_ended(void)` | Returns 1 when all of the file has played. |
| `void stream_stop(void)` | Stops the stream. |
| `void stream_window(x, y, w, h)` | Sets the position of the MPEG picture on the screen. The default is 352 x 280 at (16, 0). Call it before `stream_play`. |
| `u32 stream_timecode(void)` | Returns the time code of the MPEG picture (hours, minutes, seconds, pictures). |
| `u32 stream_sectors(void)` | Returns the number of MPEG sectors given to the cartridge. |
| `int cdi_has_mpeg(void)` | Returns 1 if the cartridge is in the player. |

The MPEG picture shows where plane A has colour 0. ADPCM streams and
sound effects use the same audio processor: when one starts, the other
stops. MPEG music on the cartridge plays together with sound effects.

## System

| Function | Description |
|---|---|
| `void *mem_alloc(u32 size)`, `mem_free(p, size)` | Memory from OS-9 (0 if there is not sufficient memory). Give the same size to `mem_free`. |
| `void *file_load("NAME", &size)`, `file_free(p, size)` | Reads all of a file into memory. |
| `u32 cdi_ticks(void)`, `cdi_tick_rate(void)` | The clock, usually 100 ticks each second. |
| `void cdi_sleep(u32 ticks)` | Sleeps. |
| `void cdi_exit(int status)` | Stops the program (it calls `exit`). The player goes back to its menu. |
| `void cdi_catch_crashes(void)` | For debugging. If the program crashes (bus error, address error, illegal instruction, division by zero and some others), the screen shows "THE PROGRAM CRASHED", the type and the address. It uses the colours 250 to 252. |

The player has about 1 MB of RAM. The display uses about 220K. Static
variables are in the data area, which has a maximum of 64K. Keep large
data in memory from `mem_alloc` or `file_load`.

## Speed

These times are from `examples/kit/bench` in MAME. MAME emulates the
speed of the 68070.

| Operation | Time |
|---|---|
| Fill of the full screen | 46 ms |
| Picture on the full screen | 83 ms |
| Sprite of 32 x 32 pixels | 2 ms |
| Rectangle of 100 x 40 pixels | 3 ms |
| 40 characters of text at scale 1 | 22 ms |

The fill and copy loops are in assembler (`lib/kit/blit.S`). The text
loop is in C and is slower than the same loop from GCC.

Thus:

- Do not draw the full screen again in each frame. Use `gfx_background`
  and `gfx_restore`.
- Use labels for text that stays.
- Do not use large multiplications and divisions in loops. The 68000 has
  only a 16-bit multiply. There is no floating-point unit: `float` works,
  but it is very slow.

## Examples

`examples/kit` has four examples. `examples/kit/build.sh` builds them
and their disc images.

- `hello`: text and a box that you move.
- `savers`: screen savers with a menu. Starfield, Polygons, Curves,
  Marquee, Pipes and Flower Box are our versions of the classic effects.
  Move up and down to select a saver, and push button 1 to start it.
  Push a button in a saver to go back to the menu. The savers draw into
  the back buffer directly, and remove what they drew two frames before.
  Flower Box is a cube with checks that turns. It changes to a ball, and
  its faces open out and close like a flower. It uses fixed-point values
  and `gfx_triangle`, and it shows about 3 frames each second.
- `rockrun`: Rock Run, a small game that uses all of the library.
  `make_assets.py` makes its pictures, sounds and video.
- `bench`: the times of the drawing functions.

Refer to [Running programs](running.md) to run them in MAME, and
[CD-i hardware](hardware.md) for how the library operates the hardware.
