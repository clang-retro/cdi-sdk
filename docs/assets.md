# Assets: pictures, sounds, streams and Bridge discs

The tools in `tools/` change usual files (PNG, WAV, video) into files
for [libcdi](libcdi.md). They come from the CD-i toolkit (MIT license).
They need Python 3, numpy and Pillow. `mksfx.py` and `mkstream.py` also
need ffmpeg. Use `--help` to see the options of a tool.

## Pictures: mkgfx.py

    python3 tools/mkgfx.py GFX.BIN --header gfx.h title.png level1.png sprites.png@32x32

- Each picture becomes an image. With `@WxH`, the tool cuts a sprite
  sheet into frames (`IMG_SPRITES_0`, `IMG_SPRITES_1` and so on).
- All the images use one palette of up to 255 colours. Pixels with an
  alpha value less than 128 become colour 0 (transparent).
- `--colours N` uses fewer colours. Then you can use the other colours in
  your program.
- A picture for the full screen is 384 x 280. A picture for
  `gfx_background` must have no transparent pixels.
- `--header` writes a C header with the `IMG_` names, `IMG_COUNT` and
  `GFX_COLOURS` (the number of colours that the bank uses).
- `--no-crop` keeps the transparent borders.

## Sound effects: mksfx.py

    python3 tools/mksfx.py SFX.BIN --header sfx.h laser.wav boom.wav pickup.wav

The tool changes each sound to ADPCM level C mono (18.9 kHz) at the same
loudness (`--peak`). A sound uses about 11K of memory for each second.
`--header` writes the `SFX_` names.

## Video and music: mkstream.py

| Contents | Command | Flags for `stream_play` |
|---|---|---|
| Video and music (cartridge) | `mkstream.py V.RTF --mpeg --video clip.mp4 [--audio music.wav]` | `STREAM_MPEG` |
| Music with sound effects (cartridge) | `mkstream.py M.RTF --mpeg --audio music.wav` | `STREAM_MPEG` |
| Music on all players | `mkstream.py M.RTF --adpcm --audio music.wav [--stereo] [--level B]` | `STREAM_ADPCM` |
| Video with ADPCM sound | `mkstream.py V.RTF --mpeg --adpcm --video clip.mp4` | `STREAM_MPEG \| STREAM_ADPCM` |

- MPEG video is 352 x 288 at 25 pictures each second, 1100 kbit/s
  (`--size`, `--fps`, `--vbitrate`). MPEG audio is 44.1 kHz stereo at
  224 kbit/s (`--abitrate`). If the tool tells you that sectors are
  late, use a lower `--vbitrate`.
- ADPCM sound uses one sector in 16 (level C mono), in 8 (level C stereo
  or level B mono) or in 4 (level B stereo).
- `--duration S` cuts the result to S seconds, or repeats the sound to
  fill it. `--volume` sets the gain.
- A stream uses 75 sectors (about 172K) for each second, whatever it
  contains.

The output is a file of records: 4 subheader bytes and 2324 data bytes
for each sector. The disc tools write it as real-time Form 2 sectors.

## CD-i Bridge discs: mkbridge.py

    python3 tools/mkbridge.py mygame MYGAME CDI_GAME.APP GFX.BIN SFX.BIN MUSIC.RTF

The tool writes `mygame.bin` and `mygame.cue` (Mode 2, 2352-byte
sectors) in the CD-i Bridge format: an ISO 9660 volume with CD-ROM XA
extensions. The first file is the program that the player starts. All
files go in the root directory. A program opens them by name, for
example `"GFX.BIN"`. Files with names that end in `.RTF` go on the disc
as real-time files.

`tools/mkcdi.py` makes discs in the CD-i format (a disc label and a
directory tree). It does not write real-time files yet. Use
`mkbridge.py` for programs that play streams.

## Patches: mkpatch.py

    python3 tools/mkpatch.py make  old.bin new.bin new.patch.gz
    python3 tools/mkpatch.py apply old.bin new.patch.gz new.bin

A patch holds only the sectors that are different. Use it to send a new
version of a large disc, or to give a port of a game without the data of
the game: each person makes the disc from their own copy.

## The font: mkfont.py

    python3 tools/mkfont.py lib/kit/font5x7.h

The font of libcdi is drawn as text in `mkfont.py`. Change the text and
run the tool to make the C table again.
