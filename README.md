# XeniumOS 3.0.0

Based on the unnoficial release of XeniumOS 2.3.5 - with 4MB OpenXenium suport, 12 launch (BIOS) items, large hard drive fixes, the
PrometheOS FTP server, working skins, faster menus and a fix for the long wait on consoles
without a DVD drive.

That's the TLDR version, if you crave details, read below. 

AI disclosure: AI was used for research and some work. Testing was done by a human.

It is a binary patch: `build.py` takes the original 2.3.5 image and writes the new one.

## Changes since 2.3.5

### Flash and launch items

- **4MB support.** Adds user slots 5-12 on boards with the new VHDL and a 4MB top boot flash
  chip. 
- **12 launch items instead of 8**, so every 256K slot can have one. Applies to the launch
  menu, quick boot, the web interface and installing from a config file.
- **Safer flashing.** The bank is checked before anything is erased, erasing and writing
  time out instead of hanging, and a failed write no longer adds a launch item.
-  **Two wipe routines disabled.** 2.3.5 contains code that erases the bootloader and
  recovery, and code that erases the whole chip when it does not recognise the flash ID.
- **"Hard Disk" removed** from the new item dialog. It only showed a "disabled" message.

2MB boards and older CPLDs still work. They have slots 1-4 only, as before.

### Hard drive

- **No more 40 second wait without a DVD drive.** Opening a file browser, Format Partitions
  or Copy Partitions checks every drive letter. Eight of them (D and Q-W) belong to the
  second IDE device, and each one waited 5 seconds when nothing was connected. XeniumOS now
  checks whether the device reacts at all. If an adapter makes it look as if one is there,
  the wait is 5 seconds once. DVD drives are still detected; a second hard drive should be
  too, but that has not been tested.

- **Large hard drives work properly**, up to 2 TB:
  - The cluster size is read from the partition. 2.3.5 always assumed 16 KB, which could
    corrupt data on partitions over 256 GB or made with another cluster size.
  - Formatting uses 16 KB clusters up to 256 GB, 32 KB up to 512 GB, 64 KB up to 1 TB and
    128 KB above, like PrometheOS.
  - F and G come from the partition table if the drive has one. 2.3.5 ignored it: F always
    started at 8 GB, and G could only start at 137 GB.
  - LBA48 is used for every transfer that reaches the 137 GB boundary (sector 0x0FFFFFFF).
    2.3.5 used LBA28 there. If a drive rejected that, F, G, X, Y and Z were missing and the
    drive fell back to slow PIO mode.
  - The FAT size counts the Xbox's one reserved entry. Before, partitions of some exact sizes
    were read at the wrong offset.

### FTP

- **PrometheOS FTP server** instead of the original one. The user name, password and on/off
  setting are still the ones in XeniumOS. See "FTP server" below.

### Menus and appearance

- **Skins load at boot again.** 2.3.5 always started with the default one. Hold the left
  stick in while booting to skip the saved skin. With a skin set, boot takes about 0.6 s
  longer, or up to 4.5 s with no controller connected.
- **Faster menus.** 140 menu frames took 214 ms instead of 7618 ms in xemu.
- **Faster scrolling** when the d-pad is held: every 75 ms, after the first 175 ms.
- **Shorter welcome message** at a normal boot: 0.5 s instead of 3 s.
- **New default background.** The "4MB MK IV" badge only shows on a 4MB board (with updated VHDL and a
  4MB flash chip); every other board gets the same picture without it.


## Installing

**Back up your chip first.**

If you are using a 4MB flash, then use updated Xenium-Tools - https://github.com/n0tarman/Xenium-Tools

`out/XeniumOS_3.0.0.bin` is the release image: 2MB, for Xenium-Tools ("Write a Raw 2MB/4MB
Flash Dump") or xemu. It is for both 2MB and 4MB boards. Writing it whole erases slots 1-4 and
the settings. Slots 5-12 of a 4MB board are left alone.

For an external programmer on a 4MB chip, build the 4MB `_programmer.bin` image (see
"Building"). Writing that erases all 12 slots and the settings.

Going back to an 8-item version keeps the first 8 launch items. The other four are lost the
next time it saves its settings.

## Skins

Copy a skin folder to `E:\XeniumOS\Skins\` and pick it under "Choose Skin..." in the Xenium
settings. The included skin is `../skins/24K`. A skin folder contains:

- `backdrop.jpg` (or `.png`, `.gif`, `.bmp`, `.xpm`), 640x480
- `Skin.cfg`, one value per line, in this order:

| Line | Value | 24K |
|---|---|---|
| 1 | Dialog text colour | `FFF3D0` |
| 2 | Dialog colour | `2B2118` |
| 3 | Dialog frame colour | `8F6A1C` |
| 4 | Dialog selection colour | `8F6A1C` |
| 5 | Menu text colour | `FFF3D0` |
| 6 | Menu selection colour | `D4A017` |
| 7 | Menu background colour | `2E2113` |
| 8-9 | Menu X, Y | `80`, `153` |
| 10-11 | Menu width, height | `300`, `256` |
| 12 | Menu items shown | `8` |

## Known issues

- Without a partition table, G exists only if it is formatted and starts at 137 GB; otherwise F
  is the rest of the drive. If F was made to stop at 137 GB and G was never formatted, F is
  read with the wrong size: **do not write to it**.
- Partitions over 256 GB that 2.3.5 formatted have 16 KB clusters, which is too small. Back
  them up and format them again.
- Drives over 2 TB are not supported - this needs to be confirmed, i was not able to confirm nor test (HDD prices are too damn high!)
- A table entry for F or G that overlaps the system partitions or runs past the end of the
  drive is ignored, so that drive letter is missing.
- Format Partition lists G on every drive over 137 GB, even if there is no G.

## Testing

On a real console (16 December 2026), with F at 119.31 GB and G at 107 GB, partitioned with
XBPartitioner:

- F and G show up with the same files in XeniumOS, PrometheOS and Cerbios recovery.
- About 3.4 GB copied to G by FTP, across the 137 GB boundary, and read back with Cerbios
  recovery: all SHA-256 hashes match. After formatting G in XeniumOS, another 1.9 GB across
  the boundary also matched.
- F, C, E and the partition table were not affected.
- FTP: several transfers at once in both directions, with the network cable unplugged for a
  few seconds: hashes match.


## Building

Needs Python 3, and gcc and binutils with 32-bit x86 support.

    ./build.sh [XeniumOS_2.3.5.bin] [output file]

This writes one image, `out/XeniumOS_3.0.0.bin`: 2MB, with the FTP server and the large hard
drive fixes. Without arguments it uses `XeniumOS_2.3.5.bin` in this folder.

For the matching 4MB to use with an external programmer, call `build.py` directly. It writes
`XeniumOS_3.0.0_4MB_FTP_LBA.bin` (the same as the release image) and
`XeniumOS_3.0.0_4MB_FTP_LBA_programmer.bin`:

    FTP=1 LBA=1 python3 build.py <XeniumOS_2.3.5.bin> <out_dir>

Without `FTP=1` the original FTP server stays. Without `LBA=1` the large hard drive fixes are
left out: do not use such an image to write to or format F or G on a large or custom
partitioned drive.

To change the default background (the two pictures may only differ in the badge corner, x from
480 and y 16-127; elsewhere the first one is used):

    python3 make_background.py ../014_Physical_background.jpg ../xeniumos-extracted/xeniumos-extracted/blue/014_Physical_background.jpg

`build.py` refuses any other input image (it checks the SHA-256).
`DEFS=-DNO_UI python3 build.py ...` leaves out the faster menus and scrolling; `-DBENCH` adds a fade benchmark.

| File | Contents |
|---|---|
| `patch4mb.c` | Flash writing, slots, launch item settings |
| `stubs.S` | Boot-time installer, hooks, and the table of all patches, including script text |
| `items.S` | Launch items 8-11 |
| `ide.S` | Second IDE device check |
| `ui.S` | Faster drawing |
| `lba.S` | Large hard drive fixes (`LBA=1`) |
| `ftp.c`, `ftp.ld` | FTP server (`FTP=1`) |
| `build.sh` | Builds the release image |
| `background.jpg` | Default background with the 4MB badge, 640x480, made by `make_background.py` |
| `background_2mb.bin` | The JPEG blocks that remove the badge on other boards, made by `make_background.py`. At most 23288 bytes together with `background.jpg` |
| `make_background.py` | Makes both from a picture with and one without the badge (needs Pillow) |
| `tests/sim.c` | Runs the patched code against a simulated CPLD and flash |

The code sits in unused space behind two web pages: `FlashForm.asp` (476 bytes free) and
`default.asp` (888 bytes free). It is installed in memory at every boot.

## FTP server

`ftp.c` is ported from PrometheOS `ftpServer.cpp` and replaces the original server.

- Passive ports are 6000-6999. Up to 8 connections at once.
- Different from PrometheOS: `RMD` only removes empty folders, and `SYST` is answered.
- The code is in flash at 0x1F8000 (was unused). The loader copies 16 KB more to RAM, and
  `install` puts the code over the old server. If the data is missing or damaged, the old
  server stays.

## CPLD update
- https://github.com/n0tarman/OpenXenium has the CPLD code for 4MB support

## Disclaimer and credits
- I am NOT the creator of XeniumOS - that's Team Xodus, shout out to them for their hard work many years ago and any one else who was involved. Shoutout to Ryzee119 for his work the OpenXenium. Apolgies if i missed anyone. 

