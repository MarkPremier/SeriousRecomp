# Native Linux build

Serious Sam also builds as a native Linux program from the same source as the
Windows one. It draws with the runtime's Vulkan renderer (Microsoft's DirectX
Shader Compiler compiles its shaders) and uses SDL2 for the window, sound and
controllers.

Status (2026-12-31): new. It has been run only on Ubuntu 24.04 under WSL with a
software Vulkan driver, without sound output: the boot movies, the menus, the
import of a disc image and a few minutes of one level work. It has not been
tried on a real graphics card, a Steam Deck, or with a controller, mouse or
speakers.

## Playing

Needs a 64-bit Linux with glibc 2.38 or newer (Ubuntu 24.04, Fedora 39,
Debian 13 or later), a Vulkan 1.3 driver, SDL2 and OpenSSL 3. On Ubuntu or
Debian:

```sh
sudo apt install libsdl2-2.0-0 libssl3 mesa-vulkan-drivers
```

Extract the release, put the disc image of your USA copy (`.iso` or `.xiso`)
beside `play.sh`, and start `play.sh`. The image is extracted once into a
`game` folder there (about 1.8 GB). With files you have already extracted,
name their folder instead; it is not remembered, so name it each time:

```sh
./play.sh "/path/to/Serious Sam (USA)"
```

Settings are kept in `serious_sam_settings.ini` beside the program, saves in
the game folder, compiled shaders in `~/.cache/xboxrecomp/shadercache`. Each
run writes `serious_sam_log.txt`; please send it with a report.

Controls, PC Settings and Cheats are as in README.md. The differences:
Vulkan is the only renderer, and NVIDIA DLAA is not available (Temporal is).

## Building

The toolkit and the generated C are the same as for Windows (README.md,
"Setup"); generate the C on either system from your own copy of the disc.
Packages (Ubuntu 24.04):

```sh
sudo apt install build-essential cmake pkg-config libsdl2-dev libssl-dev \
    libvulkan-dev spirv-headers meson ninja-build glslang-tools
```

Extract Microsoft's Linux release of DirectX Shader Compiler v1.8.2505.1 into
`../deps/dxc`. The renderer is written in Direct3D's types, so the build also
needs the headers of DXVK-native v3.2, installed to `../deps/native`; none of
its libraries is linked.

```sh
meson setup ../deps/build-dxvk ../deps/dxvk --buildtype release --prefix "$PWD/../deps/native"
ninja -C ../deps/build-dxvk install
tools/package_linux.sh 0.2.0
```

That builds `build/linux-release` and packs `dist/SeriousRecomp-linux-x86_64-v0.2.0.tar.gz`
(`XBOXRECOMP_DIR`, `DEPS`, `OUT`, `DIST` and `JOBS` change where and how).
