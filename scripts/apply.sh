#!/usr/bin/env bash
# ============================================================
# apply.sh — aplica o patch set de uma versão do Mesa a uma árvore limpa
# ============================================================
# Uso:
#   scripts/apply.sh [--dry-run] <diretório-do-mesa>
#   scripts/apply.sh --list
#
# Lê a versão do Mesa de <mesa>/VERSION (ou do `meson.build` em versões
# antigas), escolhe `patches/mesa-<versão>/`, copia `prebuilt/libpan_v*.spv`
# para `src/panfrost/libpan/prebuilt/` (necessário pelo patch 0004) e aplica
# os patches em ordem com `patch -p1`.
#
# Para uma versão do Mesa que ainda não tem patch set, veja
# docs/atualizando-mesa.md.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

ajuda() {
    sed -n '3,15p' "$0" | sed 's/^# \{0,1\}//'
}

if [[ $# -eq 0 || "$1" == "-h" || "$1" == "--help" ]]; then
    ajuda
    exit 0
fi

if [[ "$1" == "--list" ]]; then
    echo "Patch sets disponíveis:"
    for d in "$REPO_ROOT"/patches/mesa-*; do
        [[ -d "$d" ]] || continue
        echo "  $(basename "$d" .patch | sed 's/^mesa-/mesa /')  ->  $d"
    done
    exit 0
fi

DRY_RUN=0
if [[ "$1" == "--dry-run" ]]; then
    DRY_RUN=1
    shift
fi

MESA_DIR="${1:-}"
if [[ -z "$MESA_DIR" || ! -d "$MESA_DIR" ]]; then
    echo "ERRO: informe o diretório da árvore do Mesa (ex.: scripts/apply.sh mesa-26.3.3)" >&2
    exit 2
fi
MESA_DIR="$(cd "$MESA_DIR" && pwd)"

if [[ ! -f "$MESA_DIR/meson.build" ]]; then
    echo "ERRO: $MESA_DIR não parece uma árvore do Mesa (meson.build ausente)." >&2
    exit 2
fi

# Versão: Mesa 26.x tem arquivo VERSION; versões antigas declaram no meson.build.
if [[ -f "$MESA_DIR/VERSION" ]]; then
    VERSION="$(tr -d '[:space:]' < "$MESA_DIR/VERSION")"
else
    VERSION="$(sed -n "s/.*version[[:space:]]*:[[:space:]]*'\([0-9][0-9.]*\)'.*/\1/p" "$MESA_DIR/meson.build" | head -1)"
fi
if [[ -z "$VERSION" ]]; then
    echo "ERRO: não consegui detectar a versão do Mesa em $MESA_DIR." >&2
    exit 2
fi

PATCH_DIR="$REPO_ROOT/patches/mesa-$VERSION"
if [[ ! -d "$PATCH_DIR" ]]; then
    echo "ERRO: não há patch set para Mesa $VERSION ($PATCH_DIR)." >&2
    echo "      Veja docs/atualizando-mesa.md para criar patches/mesa-$VERSION." >&2
    exit 1
fi

shopt -s nullglob
PATCHES=("$PATCH_DIR"/0*.patch)
SPV=("$REPO_ROOT"/prebuilt/libpan_v*.spv)
shopt -u nullglob

if [[ ${#PATCHES[@]} -eq 0 ]]; then
    echo "ERRO: nenhum patch em $PATCH_DIR." >&2
    exit 1
fi
if [[ ${#SPV[@]} -eq 0 ]]; then
    echo "ERRO: nenhum SPIR-V em $REPO_ROOT/prebuilt (necessário pelo patch 0004)." >&2
    echo "      Regenere com scripts/regen-libpan-spv.sh <mesa-limpo>." >&2
    exit 1
fi

if [[ "$DRY_RUN" -eq 1 ]]; then
    echo "== dry-run: Mesa $VERSION em $MESA_DIR"
    echo "-- prebuilt/libpan_v*.spv -> src/panfrost/libpan/prebuilt/ (${#SPV[@]} arquivos)"
    for p in "${PATCHES[@]}"; do
        echo "-- $(basename "$p")"
        patch -p1 --dry-run -d "$MESA_DIR" < "$p"
    done
    echo "OK: dry-run passou."
    exit 0
fi

echo "== aplicando patch set do Mesa $VERSION em $MESA_DIR"
mkdir -p "$MESA_DIR/src/panfrost/libpan/prebuilt"
cp -a "${SPV[@]}" "$MESA_DIR/src/panfrost/libpan/prebuilt/"
echo "-- prebuilt/libpan_v*.spv copiados (${#SPV[@]})"
for p in "${PATCHES[@]}"; do
    echo "-- $(basename "$p")"
    patch -p1 -d "$MESA_DIR" < "$p"
done
echo "OK: Mesa $VERSION com os patches de $REPO_ROOT aplicados."
echo "    Próximo passo: build (README.md) e validação (docs/validacao.md)."
