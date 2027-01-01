#!/bin/bash
# Build a Linux release tarball.
#
#   tools/package_linux.sh 0.2.1
#
# Builds build/linux-release, which looks for its libraries beside the binary
# ($ORIGIN/lib), then packs dist/SeriousRecomp-linux-x86_64-v<version>.tar.gz:
#   serious_sam_recomp, lib/ (DXC, the shader compiler), play.sh, LINUX.md,
#   THIRD_PARTY.md and DXC's licenses.
# Needs DXVK's headers and dxc/ as LINUX.md describes (DEPS, default ../deps),
# and the toolkit (XBOXRECOMP_DIR, default ../xboxrecomp_ss).
set -euo pipefail

version="${1:?usage: tools/package_linux.sh <version>}"
repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
deps="$(cd "${DEPS:-$repo/../deps}" && pwd)"
toolkit="$(cd "${XBOXRECOMP_DIR:-$repo/../xboxrecomp_ss}" && pwd)"
out="${OUT:-$repo/build/linux-release}"
dist="${DIST:-$repo/dist}"
name="SeriousRecomp-linux-x86_64-v$version"
stage="$dist/$name"

if [ -e "$stage" ]; then
    echo "$stage already exists; remove it or pick another version" >&2
    exit 1
fi

prefix="$deps/native"
export PKG_CONFIG_PATH="$prefix/lib/pkgconfig:$prefix/lib/x86_64-linux-gnu/pkgconfig"
cmake -S "$repo" -B "$out" -DCMAKE_BUILD_TYPE=Release -DXBOXRECOMP_GPU_NATIVE=ON \
    -DXBOXRECOMP_DIR="$toolkit" -DXBOXRECOMP_DXC_DIR="$deps/dxc" -DCMAKE_SKIP_BUILD_RPATH=ON \
    -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON '-DCMAKE_INSTALL_RPATH=$ORIGIN/lib' >/dev/null
cmake --build "$out" --parallel "${JOBS:-$(nproc)}"

binary="$out/serious_sam_recomp"
if ! readelf -d "$binary" | grep -q 'RUNPATH.*\$ORIGIN/lib'; then
    echo "release binary does not look in \$ORIGIN/lib" >&2
    exit 1
fi

mkdir -p "$stage/lib" "$stage/licenses"
install -m 755 "$binary" "$stage/serious_sam_recomp"
install -m 755 "$deps/dxc/lib/libdxcompiler.so" "$stage/lib/libdxcompiler.so"
strip --strip-unneeded "$stage/serious_sam_recomp" "$stage/lib/libdxcompiler.so"
install -m 755 "$repo/tools/play.sh" "$stage/play.sh"
install -m 644 "$repo/LINUX.md" "$stage/LINUX.md"
for license in LLVM MS; do
    install -m 644 "$deps/dxc/LICENSE-$license.txt" "$stage/licenses/DXC-LICENSE-$license.txt"
done

cat > "$stage/THIRD_PARTY.md" <<EOF
# Third-party components

- DirectX Shader Compiler (Microsoft's Linux release), which compiles the
  Vulkan renderer's shaders: lib/libdxcompiler.so. Its licenses are
  licenses/DXC-LICENSE-LLVM.txt and licenses/DXC-LICENSE-MS.txt.
  Source: https://github.com/microsoft/DirectXShaderCompiler

The game data is not included: play needs your own copy of the disc.
EOF

tar -C "$dist" -czf "$dist/$name.tar.gz" "$name"
(cd "$dist" && sha256sum "$name.tar.gz" > "$name.tar.gz.sha256")
echo "$dist/$name.tar.gz"
cat "$dist/$name.tar.gz.sha256"
