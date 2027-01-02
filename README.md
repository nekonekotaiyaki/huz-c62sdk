# huz-c62sdk

[日本語](./README_jp.md)

Software Development Kit for Huz on HuC62 chipset Emulation System

This repository holds what goes into your game: the parts you link, the headers, and sample games.

This is an unofficial project made by fans. It is not affiliated with, endorsed by, or supported by the rights holders of the original hardware and software. Company and product names belong to their respective owners. No original ROM, SDK binary or manual is included.

## Repositories
| Repository | Contents | License |
|---|---|---|
| [huz-c62emu](https://github.com/nekonekotaiyaki/huz-c62emu) | The emulator, `huz` | GPLv3 or later |
| [huz-c62manip](https://github.com/nekonekotaiyaki/huz-c62manip) | GUI application for settings and launching | GPLv3 or later |
| [huz-c62env](https://github.com/nekonekotaiyaki/huz-c62env) | ROMs, configuration templates, and `make_huz.sh`, which collects everything | GPLv3 or later |
| [huz-c62dev](https://github.com/nekonekotaiyaki/huz-c62dev) | Development tools (compiler, assembler, linker, debugger) | GPLv3 or later |
| **huz-c62sdk** | Libraries, headers and sample games that go into your game | zlib |
| [huz-c62tool](https://github.com/nekonekotaiyaki/huz-c62tool) | Image, audio and movie converters, and the CD image builder | GPLv3 or later |

To play or to write a game, start from [huz-c62env](https://github.com/nekonekotaiyaki/huz-c62env): its `make_huz.sh` collects the output of every repository into one `huz/` folder that is ready to use.

## Contents
- `src/startup/` Startup code (`startup.s`) and the stack (`stack.s`)
- `src/lib/` Driver library (`huz.a`)
- `src/pio/`, `src/fsys/` Libraries that call the BIOS in the ROM (`pio.a`, `fsys.a`)
- `include/huz/` Headers of the libraries
- `samples/cat/` Sample game "The Cat and the Fish" (猫と魚)
- `samples/c62/` 3D sample game "C62"
- `samples/save/` Save and load sample "A Cat's Stroll" (猫のおさんぽ)
- `samples/movie/` Movie streaming from CD-ROM, with a bootable disc image
- `samples/book/` Loading from CD-ROM to main memory while the screen keeps moving, "The Locomotive Picture Book" (機関車の絵本)
- `samples/map/` Displaying files made with huz-ace, "The Town by the Railway" (線路のある町)
- `samples/psg/` Playing music made with huz-mml, with a small PSG driver (PSG で鳴らす)
- `samples/bg/` KING background effects, one per page (raster scrolling, rotation and zoom, a floor in perspective, a torch in the dark, and under water)
- `samples/fight/` Fighting game prototype "Smilodon vs. Moa" (スミロドン 対 モア): two large characters on two HuC6270s, swapping front and back
- `samples/x3d/` Sample of the extension library `huzx3d`: walk around a meadow as a 3D moa
- `tools/build.sh` Builds the SDK

Comments in the source and the headers are in Japanese.

## Building
```
bash tools/build.sh                   # makes _startup.o, _stack.o, huz.a, huzx3d.a, pio.a and fsys.a in build/lib/
```
`huzas`, `huzcc` and `huzlib` (huz-c62dev) must be on your PATH, or set the environment variables `HUZAS`, `HUZCC`, `HUZLIB`.

## Startup code
When linking, put `_startup.o` first, because a program runs from 0x8000.

The names are the same as `_startup.o` and `_stack.o` of the original SDK, so you only have to change the folder in your `LINKFILE`. There is no warning text and no ten second wait, and the instruction cache is enabled before `main` is called. The differences are listed at the top of `src/startup/startup.s`.

## Libraries
```
#include <huz/king.h>

huzcc game.c -lhuz
```

| Header | Chip | Prefix |
|---|---|---|
| `huz/nt.h` | HuC6261 (screen composition and palette) | `nt_` |
| `huz/sup.h` | HuC6270 (sprites and tiles) | `sup_` |
| `huz/king.h` | HuC6272 (KRAM, backgrounds, CD-ROM, data transfer) | `king_` |
| `huz/rainbow.h` | HuC6271 (movies and still pictures) | `rainbow_` |
| `huz/soundbox.h` | HuC6230 (PSG, ADPCM) | `soundbox_` |
| `huz/aurora.h` | HuC6273 (3D and sprites) | `aurora_` |
| `huz/kport.h` | K-PORT (pad, mouse, multitap) | `kport_` |
| `huz/timer.h` | Timer | `timer_` |
| `huz/irq.h` | Interrupts (the CPU and the interrupt controller) | `irq_` |
| `huz/cache.h` | Instruction cache of the CPU | `cache_` |

They are all in `huz.a`. Only what you use is linked, so the rest never makes your game bigger.

### Philosophy
This is the lowest layer, close to a driver. **The library carries out the procedures that the chips require; the application decides what things mean.**
- Procedure: write the register number and then the value, wait until there is room, fill in the length, and so on
- Meaning: which values to write, in what order, and when

So the library has none of the following. Wrappers that make things easier are the application's job.
- Initialization functions. The application decides the registers
- Internal variables, such as copies of written values
- Range checks

Registers and bits have names that make sense when read. The names used in the manuals are in `< >` in the comments of the headers.

If you use the same chip inside and outside an interrupt handler, the application must keep the handler from cutting in, because the number and the value are written separately.
The easy way is to wrap the outside part in `irq_disable` and `irq_restore`.

### Libraries that call the BIOS in the ROM
```
huzcc game.c -lhuz -lpio -lfsys
```

| Header | Library | Contents |
|---|---|---|
| `huz/pio.h` | `-lpio` | PIO: text output on the host's screen, and files on the host |
| `huz/fsys.h` | `-lfsys` | Files in the backup memory. How to use it is at the top of the header |

Function names, argument order, constants and structure layouts match the original libraries. Both just set a number and call the ROM.

Paths of `fsys_*` are `unsigned char *`. Passing a string literal directly gives a type warning when you raise the warning level of `huzcc` (`-W3`).

## Extension libraries
```
huzcc game.c -lhuzx3d -lhuz
```

These sit on top of the lowest layer, and you choose whether to use them. Unlike the lowest layer, they decide what things mean: they keep internal variables and have initialization functions.

| Header | Library | Contents |
|---|---|---|
| `huzx/huzx3d.h` | `-lhuzx3d` | Animated models on the HuC6273: materials, bones, animation controllers, camera and lights |

```
huzx3dInit(sHeap, sizeof(sHeap));
material = huzx3dCreateMaterial(gPicture, gColors);
model = huzx3dCreateModel(gModel);
huzx3dSetMaterial(model, 0, material);
ctrl = huzx3dCreateAnimController(model);
huzx3dPlayAnimation(ctrl, gWalk, HUZX3D_LOOP, 0);
for (;;) {
	huzx3dAdvance(ctrl, 1);
	huzx3dAddRenderOrder(model);
	huzx3dRender();
	huzx3dPresent();
}
```

Models and motions are converted from `.glb` files (made with Blender or similar) by `modelconv` of huz-c62tool. The colors of the materials are made with huz-AME. Triangles shared by two or more bones, such as those at a knee, are joined without gaps: the CPU moves their vertices while the HuC6273 is drawing. How to use the library is at the top of the header, and a working example is in `samples/x3d`.

It only handles the HuC6273 and the colors of the materials. The application decides the order of the screens and everything about the other chips.

## License

zlib License. See [`LICENSE`](./LICENSE) for the full text.

This is the same license as SDL2. You can distribute your games, paid or free, under any license. You need not publish their source or give credit in them (though credit makes us happy). Only when you distribute the source of the SDK, keep `LICENSE` and mark what you changed as changed.

The emulator, the ROMs and the development tools are in other repositories, under GPLv3 or later.

(C)2026 Huz Project

---
*This document is an English translation of [README_jp.md](./README_jp.md). In case of any discrepancy, the Japanese version takes precedence.*
