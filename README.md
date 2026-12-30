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

    MakeMMUConfig TO=RAM:MMU-Configuration
    Ed RAM:MMU-Configuration
    Copy RAM:MMU-Configuration ENVARC:

| Option | Meaning |
|---|---|
| `TO` | file to write, the console if left out |
| `SECTION` | only the Emu68 part, without the header and `ClearTTx`, to append it to the output of `BuildMMUConfig.rexx` |

## Sources

| Area | Where it comes from | Mode written |
|---|---|---|
| Peripherals, Pi 3 and 4 | `ranges` of `/soc` and `/scb`, only the entries Emu68 moved into its window at 0x80000000 and above | `valid cacheinhibit io` |
| Peripherals, Pi 5 | `ranges` of `/soc@…` and `/emu68/bcm2712-mmio` | `valid cacheinhibit io` |
| PCIe window | `emu68,pci-mmio-virt` and `-size` of the node `pcie0` in `/aliases`, on the Pi 5 `bar-virt` of `/emu68/bcm2712-pcie1` | `valid cacheinhibit io` |
| RTG frame buffer | `vc4-mem` of `/emu68` | `valid writethrough noio` |
| Camera buffer | `unicam-mem` of `/emu68` | `valid cacheinhibit noio` |
| CMA | `reg` of `/emu68/cma…` | `valid cacheinhibit noio` |
| VideoCore memory, Pi 3 and 4 | mailbox tag 0x00010006 through `mailbox.resource` | `valid writethrough noio` |
| RAM | `/memory`, written as comments only: exec has it, so mmu.library sets it up | – |

Emu68 ignores the cache modes of pages at the moment. The modes fit the memory anyway, and the IO flag keeps MuForce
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
