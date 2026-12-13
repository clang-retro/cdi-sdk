# CD-i hardware

This page tells how libcdi operates the CD-i hardware. The data comes
from the CD-i toolkit, and from tests in MAME (the `cdimono1` machine
with the VMPEG Digital Video Cartridge). The addresses are for the CD-i
210 family of players ("mono" players), which `cdimono1` emulates. These
data are not tested on a real player yet.

## Supervisor mode

The CD-i has no MMU. A program can read and write the vector table and
most hardware registers. The DMA unit of the 68070 (at `0x80004000`)
operates only in supervisor mode. Thus libcdi puts a line-A handler at
vector `0x28` (`lib/kit/linea.S`). An instruction word `0xA00n` in the
program then runs a function in supervisor mode:

| Word | Function |
|---|---|
| `0xA000` | Give the sectors of the ring to the MPEG decoders |
| `0xA001` | Reset the MPEG decoders |
| `0xA002` | Find the cartridge |

The handler keeps the registers, except d0, which gets the result. It
returns after the word. On the 68070, the stacked PC is at offset 2 of
the exception frame.

## Display (MCD212)

- **Display control program.** In each field, the video chip runs the
  ICA list of channel 1. Its address is at `0x400` (the two longs at
  `0x400` and `0x404`, one for each field parity), as the instruction
  `0x40000000 | (address & 0x7FFFF)`. The list of libcdi:

  | Instruction | Meaning |
  |---|---|
  | `C0040001` | Image coding: external video as backdrop, plane A CLUT8, plane B off |
  | `C1000001` | Transparency: plane A is transparent on the colour key |
  | `C4xxxxxx` | The colour key: `FC00FC`, which is colour 0 |
  | `DB00003F` | Weight of plane A |
  | `4xxxxxxx` | Continue at the path list |

  The path list has the colours, then `RELOAD VSR`
  (`0x50000000 | (address & 0x3FFFFF)`, the picture to show), then STOP
  (`0`).
- **Colours.** There are 4 banks of 64 colours. `C300000b` selects bank
  b. Then `0x80000000 | (i << 24) | 0xRRGGBB` sets colour i. The chip
  uses 6 bits of each component.
- **DCR1** (`0x4FFFF2`): `| 0x8200` sets the display and the ICA on.
  `& ~0x0100` sets the DCA (changes on each line) off. If the DCA is on,
  each line has a block of 64 bytes (16 instructions) at the DCA
  pointer. A STOP instruction goes to the next block.
- **CSR1R** (`0x4FFFF1`, read): bit 5 is the field parity. It changes
  after the last line of a field (50 times each second). Bit 7 is set
  when the display is active. `gfx_swap` writes the new VSR, then waits
  until bit 5 changes. Then the old picture is free.
- **Memory.** Display memory must come from `F$SRqCMem` with the type
  `0x80` (video bank 1). Each picture is 384 x 280 bytes.

## Controller

The pointer manager (`/ptr`) has the `I$GetStt` and `I$SetStt` code
`SS_PT` (`0x59`):

- `PT_Coord` (0) gives the buttons in d0 (bit 0 is button 1, bit 1 is
  button 2) and x:y in d1.
- `PT_Pos` (3) moves the pointer to d3 = x:y.

libcdi puts the pointer at (360, 240) after each movement.

## Sound effects (audio processor, /ap)

Use `I$SetStt` code `SS_SM` (`0x3B`) on a path to `/ap`, opened for read
and write:

| d2 | Call | Arguments | Result |
|---|---|---|---|
| 0 | `SM_Creat` | d3 = type (4 = level C mono), d4 = sound groups (18 for each 2304-byte sector) | d0 = identifier, a0 = its buffer. Fill the buffer with ADPCM sound groups. |
| 1 | `SM_Out` | d3 = identifier, a0 = status block | Plays the soundmap |
| 2 | `SM_Off` | d3 = identifier | Stops the soundmap |

## Real-time play (CD drive)

Use `I$SetStt` code `SS_Play` (`0x2D`) on an open file, with a0 = the
play control block (PCB):

| Offset | Field | |
|---|---|---|
| 0 | `PCB_Stat` | word |
| 2 | `PCB_Sig` | word: the signal at the end of the play (libcdi uses none) |
| 4 | `PCB_Rec` | long: the records to play (`0x7FFFFFFF` = all) |
| 8 | `PCB_Chan` | long: the channel mask (1 = channel 0) |
| 12 | `PCB_AChan` | word: the audio channel mask. ADPCM sectors on these channels go to the audio processor. |
| 14 | `PCB_Video` | long |
| 18 | `PCB_Audio` | long |
| 22 | `PCB_Data` | long: the address of a pointer to the first play control list (PCL) cell |

Each PCL cell is 28 bytes. The driver sets bit 0 of `PCL_Ctrl` when it
has filled the buffer of the cell, and sends the signal of the cell.

| Offset | Field | |
|---|---|---|
| 0 | `PCL_Ctrl` | |
| 4 | `PCL_Sig` | word: the signal for each filled cell (libcdi uses none) |
| 6 | `PCL_Nxt` | the next cell |
| 10 | `PCL_Buf` | the buffer |
| 14 | `PCL_BufSz` | the size in sectors |
| 18 | `PCL_Err` | |
| 24 | `PCL_Cnt` | |

libcdi keeps a ring of 32 cells of one sector, and makes it empty from
its own loop. `SS_Abort` (`0x31`) stops the play.

## Digital Video Cartridge (MPEG)

The registers of the video decoder (words, except where the table tells
"long"):

| Address | Register | |
|---|---|---|
| `E04058` | Time code (long) | |
| `E0405E` | Status | bit 13 (`2000`) = ready for a sector |
| `E04060` | Interrupt enable | |
| `E04074` | Picture position on the screen (long) | y << 16 \| x |
| `E04078` | Decoder window (long) | lines << 16 \| width |
| `E0407C` | Window offset (long) | |
| `E040A4` | Pictures decoded | |
| `E040C0` | System command | |
| `E040C2` | Video command | |
| `E040C4` | Video stream | 0 to 15: the decoder takes only packets `0xE0` + n |

To reset the decoder, write the system commands `2000`, `0100` and
`1000`. Then set the window and the position, and write the video
command `0008`. When the decoder has 5 or more pictures, write the system
command `0008` and the video command `0420` to start the picture.

The registers of the audio decoder:

| Address | Register | |
|---|---|---|
| `E03000` | Command | `0001` = stop and make empty; `8000` = take a sector from the DMA |
| `E03008` | Stream | 0 = MPEG audio packets `0xC0` |
| `E0301C` | Interrupt enable | |

Each 2324-byte MPEG pack goes to a decoder through DMA channel 1 of the
68070:

| Register | Value |
|---|---|
| `CSR` (`80004040`) | `FF` (clear) |
| `MAC` (`8000404C`) | the buffer |
| `MTC` (`8000404A`) | 1162 words |
| `SCR` | `04` |
| `OCR` | `12` |
| `DCR` | `30` |
| `CCR` | `80` (start) |

Then the command `8000` goes to the video decoder (`E040C0`). It goes to
the audio decoder (`E03000`) if the stream identifier of the pack is
from `0xC0` to `0xDF`. The identifier comes after the pack header and the
system header (if there is one). Then wait for bit 7 of CSR (done).

The video decoder takes only the packets of its video stream. A Video CD
still picture is on stream `0xE1` or `0xE2`. Before the first pack of
another stream, write the stream number to `E040C4`.

If there is no cartridge, a read of `E0405E` causes a bus error. libcdi
catches it to find the cartridge.

MAME 0.264 (the version that the tests use) has the cartridge, but it does
not show the MPEG picture under plane A. Colour 0 then shows as magenta.
Its status register is always 0, so no sector goes to the decoder.

MAME from the master branch (December 2026) emulates the decoders of the
cartridge (`-dvc vmpeg`). With it, the picture and the sound play. The
status bit and the video stream register above come from tests with it.

## Bridge discs

`mkbridge.py` writes an ISO 9660 volume with CD-ROM XA extensions:

- Mode 2 sectors, Form 1 for usual files.
- The system identifier is `CD-RTOS CD-BRIDGE`.
- The application identifier is the file name of the program to start.
  The player starts it.

Real-time files are Form 2 sectors with a subheader: file 1, the
channel, the submode and the coding.

| Submode | Sector |
|---|---|
| `DATA \| FORM2 \| RT` | MPEG pack |
| `AUDIO \| FORM2 \| RT` | ADPCM sound. The coding byte: +1 = stereo, +4 = level C |
| channel 31 | Empty |

The last sector has `EOR | EOF`.
