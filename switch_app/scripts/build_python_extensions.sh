#!/usr/bin/env bash
set -euo pipefail

# Build/install optional embedded Python runtime & deps for devkitA64 (Switch).
# Intended to run inside `devkitpro/devkita64:latest` in GitHub Actions or Docker.
#
# Usage:
#   ./switch_app/scripts/build_python_extensions.sh [build_dir]

BUILD_DIR="${1:-/tmp/sshd_switch_python}"
PYTHON_VER="${PYTHON_VER:-3.12}"
PORTLIBS="${DEVKITPRO:-/opt/devkitpro}/portlibs/switch"

mkdir -p "$BUILD_DIR"

echo "[1/3] Checking devkitPro environment..."
if [ -z "${DEVKITPRO:-}" ] || [ ! -d "$DEVKITPRO/devkitA64" ]; then
  echo "ERROR: DEVKITPRO/devkitA64 not found." >&2
  exit 1
fi

echo "[2/3] Fetching nx-python/switch-libpython PKGBUILD..."
if [ ! -d "$BUILD_DIR/switch-libpython" ]; then
  git clone --depth 1 https://github.com/nx-python/switch-libpython.git "$BUILD_DIR/switch-libpython"
fi

if command -v dkp-makepkg >/dev/null 2>&1; then
  (
    cd "$BUILD_DIR/switch-libpython"
    dkp-makepkg -si --noconfirm
  )
else
  echo "WARN: dkp-makepkg not installed; skipping switch-libpython package build." >&2
fi

echo "[3/3] Staging pure-Python PyYAML (no C libyaml required)..."
if [ ! -d "$BUILD_DIR/pyyaml" ]; then
  git clone --depth 1 --branch 6.0.1 https://github.com/yaml/pyyaml.git "$BUILD_DIR/pyyaml"
fi
mkdir -p "$PORTLIBS/lib/python${PYTHON_VER}/site-packages"
cp -r "$BUILD_DIR/pyyaml/lib/yaml" "$PORTLIBS/lib/python${PYTHON_VER}/site-packages/"

echo "Done! Next steps for native extensions:"
echo "  - lz4: compile lz4/lib/lz4.c with aarch64-none-elf-gcc as a built-in module for lz4.block"
echo "  - nlzss11: compile gymnast86/nlzss11 C++ sources with aarch64-none-elf-g++ as a built-in module"
echo "Then build switch_app with: make -C switch_app WITH_SWITCH_PYTHON=1"
