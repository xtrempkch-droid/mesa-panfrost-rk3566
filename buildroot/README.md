# Integração de referência no Buildroot 2025.02 (GIOCHI-SYSTEM)

Esta pasta guarda os trechos que fazem o Buildroot 2025.02 construir o
**Mesa 26.3.3** com os patches deste repositório e o PanVK na Bifrost v7. A
árvore [`GIOCHI-SYSTEM`](https://github.com/xtrempkch-droid/GIOCHI-SYSTEM) já
contém tudo isso aplicado (commits `cf05e43` e seguintes); os arquivos aqui
são a referência isolada para quem quiser replicar em outro br2-external.

**No GIOCHI-SYSTEM este é o modo ALFA (opt-in, 27/12/2026).** Tudo o que está
aqui mora atrás de `BR2_PACKAGE_MESA3D_GIOCHI_ALPHA=y`
(`config/mesa-alpha.fragment`, ligado por `GIOCHI_WITH_MESA_ALPHA=1`):
`Config.in`, `package-overrides.mk` e `external.mk` são gateados pelo mesmo
`ifeq`. Sem o símbolo, o build padrão usa o Mesa 24.0.9 do Buildroot 2025.02.
Os símbolos abaixo ficam em `buildroot-external/Config.in` (o
`BR2_PACKAGE_MESA3D_VULKAN_DRIVER_PANFROST` tem `depends on
BR2_PACKAGE_MESA3D_GIOCHI_ALPHA`, e é pedido no
`device/<aparelho>/mesa-alpha.fragment`, **não** no defconfig).

## Arquivos

| Arquivo | Onde vai no br2-external | Papel |
| --- | --- | --- |
| [`Config.in.fragment`](Config.in.fragment) | `Config.in` (menu próprio) | símbolo `BR2_PACKAGE_MESA3D_VULKAN_DRIVER_PANFROST` (`select BR2_PACKAGE_MESA3D_VULKAN_DRIVER` + `select BR2_PACKAGE_VULKAN_LOADER`) |
| [`external.mk.fragment`](external.mk.fragment) | `external.mk` (incluído DEPOIS das receitas) | `override MESA3D_PKGDIR` para diretório vazio, `patsubst swrast,softpipe`, `filter-out` das opções de meson removidas no 26.3.3, `-Dmicrosoft-clc/display-info/panfrost-rust`, `-Dmesa-clc=system -Dprecomp-compiler=system`, `host-python-pyyaml`, pré-requisitos explícitos do `.stamp_configured`, hook de pré-extract dos SPIR-V e inclusão dos dois pacotes host |
| [`package/mesa3d-tools/mesa3d-tools.mk`](package/mesa3d-tools/mesa3d-tools.mk) | `package/mesa3d-tools/` | `host-mesa3d-tools`: constrói `vtn_bindgen2` e `panfrost_compile` no host **sem LLVM** |
| [`package/libdrm-host/`](package/libdrm-host/) | `package/libdrm-host/` | `host-libdrm-host`: o Buildroot 2025.02 não tem `host-libdrm` e `pan_kmod.c` inclui `xf86drm.h` sem condicional; reusa o tarball `libdrm-2.4.124` do pacote de target |

Além disso, no `config/package-overrides.mk` (incluído ANTES das receitas) vai,
dentro de `ifeq ($(BR2_PACKAGE_MESA3D_GIOCHI_ALPHA),y)`:

```make
override MESA3D_VERSION = 26.3.3
override WAYLAND_PROTOCOLS_VERSION = 1.49   # Mesa 26.3.3 com a plataforma wayland
```

e no patch do pacote (BR2_GLOBAL_PATCH_DIR):

```text
buildroot-external/patches/mesa3d/26.3.3/{0001..0004}-*.patch
buildroot-external/patches/mesa3d/26.3.3/mesa3d.hash
buildroot-external/patches/mesa3d/26.3.3/mesa3d-tools.hash   (symlink para mesa3d.hash)
buildroot-external/patches/mesa3d-tools -> mesa3d            (symlink)
```

os SPIR-V em `buildroot-external/mesa3d/prebuilt/libpan_v*.spv`, e nos
fragmentos alfa dos aparelhos com `arch == 7` (X55, X35H),
`device/<aparelho>/mesa-alpha.fragment`:

```text
BR2_PACKAGE_MESA3D_VULKAN_DRIVER_PANFROST=y
```

O R35S (Mali-G31, `arch 6`) não liga o símbolo de propósito.

## Armadilhas medidas (Buildroot 2025.02)

1. **Ordem de build:** `MESA3D_DEPENDENCIES += host-mesa3d-tools` no
   `external.mk` aparece no `make -p`, mas o
   `$(2)_TARGET_CONFIGURE: | $(2)_FINAL_DEPENDENCIES` (`pkg-generic.mk:933`) já
   foi expandido quando `package/mesa3d/mesa3d.mk` foi lido. Sem
   `$(MESA3D_DIR)/.stamp_configured: | host-mesa3d-tools host-python-pyyaml`
   o meson do mesa3d morre com `Program vtn_bindgen2 found: NO`.
2. **Patches da receita antiga:** `package/mesa3d` do 2025.02 aplica 4 patches
   do Mesa 24.0.9 (LIBCLC, vc4, rand_xor, uClibc) e o `patch` morre em
   "No file to patch" no 26.3.3. O `override MESA3D_PKGDIR` para um diretório
   vazio faz os patches virem só do `BR2_GLOBAL_PATCH_DIR`.
3. **`swrast` virou `softpipe`** em `src/gallium/drivers/`; o
   `MESA3D_GALLIUM_DRIVERS-y` precisa do `patsubst swrast,softpipe` **antes**
   do `filter-out` que congela `MESA3D_CONF_OPTS` com `:=`.
4. **`--buildtype` duplicado:** o `host-meson-package` já passa
   `--buildtype=release`; não repita `-Dbuildtype=release` no
   `HOST_MESA3D_TOOLS_CONF_OPTS`.
5. **`-Dgallium-drivers=panfrost` no build de host** é obrigatório: sem
   gallium o `src/compiler/nir` entra em `with_nir_headers_only` e o link dos
   tools falha.
6. **`mesa-clc`/`precomp-compiler`**: no host use `auto` (constrói os
   binários); no cross use `system` (procura `vtn_bindgen2` e
   `panfrost_compile` no `PATH`, que o Buildroot põe em `host/bin`).
7. **PyYAML**: o `meson.build` do Mesa 26 exige `import yaml`
   (`u_format_parse.py`), daí `host-python-pyyaml`.
8. **hash do host-mesa3d-tools**: o `pkg-patch-hash-dirs` procura
   `mesa3d-tools.hash` ao lado dos patches do pacote; o symlink para
   `mesa3d.hash` resolve (mesmo tarball, `HOST_MESA3D_TOOLS_DL_SUBDIR = mesa3d`).

## Validar o build

```bash
GIOCHI_SYSTEM_KEEP_WORK=1 bash scripts/build-in-container.sh powkiddy-x55
# deve terminar com rc=0 e gerar out/powkiddy-x55/rootfs.ext4 etc.
```

Depois do build, o `target/usr/lib` deve conter `libgallium-26.3.3.so`,
`libvulkan_panfrost.so`, `libvulkan.so.1.3.262`, `gbm/dri_gbm.so` e o
`target/usr/share/vulkan/icd.d/panfrost_icd.cortex-a55.json`.
