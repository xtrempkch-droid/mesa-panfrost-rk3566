#!/usr/bin/env bash
# ============================================================
# regen-libpan-spv.sh — regera prebuilt/libpan_v*.spv a partir do Mesa
# ============================================================
# Uso:
#   scripts/regen-libpan-spv.sh <árvore-do-mesa-limpa>
#
# Requisitos (no HOST, não é cross build): meson, ninja, clang/LLVM com
# llvm-config (o `mesa_clc` compila OpenCL C em SPIR-V usando o Clang), e
# libdrm com headers/pkg-config (para o Gallium panfrost do host).
#
# IMPORTANTE: rode numa árvore do Mesa **sem o patch 0004** (limpa). Com o
# 0004 aplicado o `src/panfrost/libpan/meson.build` deixa de gerar os .spv
# pelo mesa_clc e passa a copiá-los de prebuilt/, então não há o que regerar.
#
# O build temporário fica em <árvore>-libpan-build (ou em $LIBPAN_BUILD_DIR)
# e pode ser apagado depois.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

if [[ $# -ne 1 || "$1" == "-h" || "$1" == "--help" ]]; then
    sed -n '3,19p' "$0" | sed 's/^# \{0,1\}//'
    exit 0
fi

MESA_DIR="$(cd "$1" && pwd)"
if [[ ! -f "$MESA_DIR/meson.build" ]]; then
    echo "ERRO: $MESA_DIR não é uma árvore do Mesa (meson.build ausente)." >&2
    exit 2
fi

if grep -q "prebuilt/libpan_v" "$MESA_DIR/src/panfrost/libpan/meson.build"; then
    echo "ERRO: esta árvore já tem o patch 0004 aplicado (libpan usa prebuilt/)." >&2
    echo "      Rode este script numa árvore LIMPA do Mesa (sem patches)." >&2
    exit 2
fi

if [[ -f "$MESA_DIR/VERSION" ]]; then
    VERSION="$(tr -d '[:space:]' < "$MESA_DIR/VERSION")"
else
    VERSION="unknown"
fi

for tool in meson ninja; do
    command -v "$tool" >/dev/null 2>&1 || {
        echo "ERRO: $tool não encontrado no PATH." >&2
        exit 2
    }
done

if ! pkg-config --exists libdrm 2>/dev/null; then
    echo "ERRO: pkg-config não encontrou libdrm (instale libdrm-dev no host)." >&2
    echo "      O build nativo do Gallium panfrost precisa de xf86drm.h." >&2
    exit 2
fi

if ! pkg-config --exists libzstd 2>/dev/null; then
    echo "AVISO: libzstd não encontrado; use -Dzstd=disabled se o meson reclamar." >&2
fi

# Lista de arquiteturas do foreach em src/panfrost/libpan/meson.build
ARCHS="$(sed -n "s/.*foreach ver : \[\(.*\)\].*/\1/p" "$MESA_DIR/src/panfrost/libpan/meson.build" | tr -d "'," )"
if [[ -z "$ARCHS" ]]; then
    echo "ERRO: não consegui ler a lista de arquiteturas em src/panfrost/libpan/meson.build." >&2
    exit 2
fi

BUILD_DIR="${LIBPAN_BUILD_DIR:-$MESA_DIR/../mesa-$VERSION-libpan-build}"
echo "== Mesa $VERSION: $MESA_DIR"
echo "== build nativo em $BUILD_DIR"
echo "== arquiteturas: $ARCHS"

EXTRA_MESON_ARGS=()
if ! pkg-config --exists libzstd 2>/dev/null; then
    EXTRA_MESON_ARGS+=(-Dzstd=disabled)
fi
if ! pkg-config --exists libdisplay-info 2>/dev/null; then
    EXTRA_MESON_ARGS+=(-Ddisplay-info=disabled)
fi

meson setup "$BUILD_DIR" "$MESA_DIR" \
    --buildtype=release \
    -Dllvm=enabled \
    -Dmesa-clc=auto \
    -Dprecomp-compiler=auto \
    -Dinstall-mesa-clc=false \
    -Dinstall-precomp-compiler=false \
    -Dgallium-drivers=panfrost \
    -Dvulkan-drivers= \
    -Dtools=panfrost \
    -Dplatforms= \
    -Dglvnd=disabled \
    -Dglx=disabled \
    -Degl=disabled \
    -Dgbm=disabled \
    -Dgles1=disabled \
    -Dgles2=disabled \
    -Dgallium-extra-hud=false \
    -Dgallium-va=disabled \
    -Dmicrosoft-clc=disabled \
    -Dpanfrost-rust=false \
    -Dvalgrind=disabled \
    -Dlibunwind=disabled \
    -Dlmsensors=disabled \
    -Dvideo-codecs=all_free \
    "${EXTRA_MESON_ARGS[@]}"

TARGETS=()
for v in $ARCHS; do
    TARGETS+=("src/panfrost/libpan/libpan_v$v.spv")
done
ninja -C "$BUILD_DIR" "${TARGETS[@]}"

mkdir -p "$REPO_ROOT/prebuilt"
for v in $ARCHS; do
    src="$BUILD_DIR/src/panfrost/libpan/libpan_v$v.spv"
    if [[ ! -f "$src" ]]; then
        echo "ERRO: $src não foi gerado." >&2
        exit 1
    fi
    cp -a "$src" "$REPO_ROOT/prebuilt/libpan_v$v.spv"
    echo "-- prebuilt/libpan_v$v.spv ($(stat -c %s "$src") bytes)"
done

echo "OK: prebuilt/libpan_v*.spv atualizados a partir do Mesa $VERSION."
echo "    Confira o diff antes de commitar: os .spv mudam se os .cl mudaram."
