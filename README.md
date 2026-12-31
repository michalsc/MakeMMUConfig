# MakeMMUConfig

Command line tool for AmigaOS which writes an `MMU-Configuration` template for Thomas Richter's
[MMULib](https://aminet.net/package/util/libs/MMULib) on [Emu68](https://github.com/michalsc/Emu68).

The mmu.library sets up the memory of the exec memory list, the chipset, the ROM and the AutoConfig boards by itself.
Everything else the 68k reaches on Emu68 is unknown to it and becomes invalid as soon as its tables are active: the
peripherals of the Raspberry Pi, the PCIe window, the RTG and camera buffers, CMA and the VideoCore memory. Their
places depend on the Pi model, the size of the PCIe window, the memory and the settings in `config.txt`. The tool reads
them from `devicetree.resource` and writes one `SetCacheMode` line for each.

Needs AmigaOS 2.04 or newer and Emu68 with the 68040 MMU allowed (`dtoverlay=m68k,mmu` in `config.txt`). Without it
the output starts with a warning.

## Usage

Write a new template and look at it first:

    MakeMMUConfig TO=RAM:MMU-Configuration
    Ed RAM:MMU-Configuration
    Copy RAM:MMU-Configuration ENVARC:

Or bring an existing file up to date, for example after a change in `config.txt`:

    MakeMMUConfig UPDATE

| Option | Meaning |
|---|---|
| `TO` | file to write, the console if left out. With `UPDATE` the file to update, `ENVARC:MMU-Configuration` if left out |
| `SECTION` | only the Emu68 part, without the header and `ClearTTx`, to append it to another file, e.g. the output of `BuildMMUConfig.rexx` |
| `UPDATE` | update an existing file, see below |

### UPDATE

The Emu68 part of the file starts with the line `; --- Emu68 section` and ends with `; --- end of Emu68 section ---`.
`UPDATE` replaces everything from the first of these lines to the second and keeps the rest of the file as it is. Put
lines of your own before or after the section, never inside it.

- A file without the section, for example one written by `BuildMMUConfig.rexx`, gets it added at the end. It has to be
  the end: of two lines for the same area the later one wins, and an older line would undo the Emu68 one.
- A missing file is written as a whole template.
- If only one of the two lines is there, or one of them twice, nothing is changed and the return code is 10.

The new text goes to a file with `.new` appended to its name first, and only then does the old file get renamed with
`.bak` appended. `SetCacheMode` lines outside the section which set up an area of the section are listed on the
console, with the information whether they come before the section (and are overridden by it) or after it (and
override it). The return code is 5 then.

mmu.library reads the file when it starts, so the change takes effect with the next boot.

## Sources

| Area | Where it comes from | Mode written |
|---|---|---|
| Peripherals, Pi 3 and 4 | `ranges` of `/soc` and `/scb`, only the entries Emu68 moved into its window at 0x80000000 and above | `valid cacheinhibit iospace` |
| Peripherals, Pi 5 | `ranges` of `/soc@…` and `/emu68/bcm2712-mmio` | `valid cacheinhibit iospace` |
| PCIe window | `emu68,pci-mmio-virt` and `-size` of the node `pcie0` in `/aliases`, on the Pi 5 `bar-virt` of `/emu68/bcm2712-pcie1` | `valid cacheinhibit iospace` |
| RTG frame buffer | `vc4-mem` of `/emu68` | `valid cacheinhibit nonserial imprecise` |
| Camera buffer | `unicam-mem` of `/emu68` | `valid cacheinhibit noio` |
| CMA | `reg` of `/emu68/cma…` | `valid cacheinhibit noio` |
| VideoCore memory, Pi 3 and 4 | mailbox tag 0x00010006 through `mailbox.resource` | `valid cacheinhibit nonserial imprecise` |
| PowerPC boot stack and ROM | 0xffef0000, 1 MB, if `/emu68` has `enable-ppc`. The 68k uses the stack for the first handshake with the PowerPC | `valid cacheinhibit` |
| Kickstart ROM larger than 512K | 0xe00000 and 0xf00000 (512K each) and 0xa80000 (1MB), where Emu68 maps such ROMs. An area is set up if a resident module of exec lies in it, otherwise the line is written as a comment. The areas are not read: on some machines 0xa00000-0xbfffff are mirrors of the CIAs | `valid copyback rom` |
| ROM board of Emu68 | always, as `For 28019 2 SetCacheMode {base} {size} valid copyback rom`: the virtual Zorro III board with the ROM modules and the device tree, which Emu68 maps read only | `valid copyback rom` |
| RAM | `/memory`, written as comments only: exec has it, so mmu.library sets it up | – |

Emu68 ignores the cache modes of pages at the moment. The modes fit the memory anyway, and `IOSPACE` keeps MuForce
from reading registers. Areas which overlap, or which are in the exec memory list, get a warning in the output.

## Not covered

- Small fixed mappings which Emu68 makes outside of the windows above and does not publish in the device tree (Pi 5:
  timer, SDHCI, GIO_AON, V3D, fan controller and a few others).
- Buffers which Emu68 maps after boot (Pi 5 display buffer).

The output lists them as a reminder. Add lines by hand if a driver needs them.

## Build

Needs CMake 3.14, m68k-amigaos-gcc with NDK and `sfdc`.

    git clone --recurse-submodules <address of this repository>
    cmake -S MakeMMUConfig -B build -DCMAKE_TOOLCHAIN_FILE=<your m68k-amigaos toolchain file>
    cmake --build build

## License

Mozilla Public License 2.0, see [LICENSE](LICENSE). The program was written with the help of AI (Claude).
