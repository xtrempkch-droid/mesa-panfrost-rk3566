# Mesa Panfrost/PanVK para Rockchip RK3566 (Mali-G52, Bifrost v7)

Patch set não-oficial sobre o **Mesa 26.3.3** que, na GPU **Mali-G52 r1**
(**Bifrost v7**, `arch == 7`) do **Rockchip RK3566**, destrava:

- **OpenGL 3.3 Core Profile** (GLSL 3.30) no driver Gallium `panfrost`, sem
  precisar de `PAN_MESA_DEBUG=gl3`;
- **PanVK (Vulkan 1.3)** funcional, sem `PAN_I_WANT_A_BROKEN_VULKAN_DRIVER`,
  com **descriptor indexing** (inclusive `update after bind` e
  `partiallyBound`), **shaderFloat16** e **provoking vertex dinâmico**;
- build do Mesa **sem LLVM** no host (`-Dllvm=disabled`), que é como o
  Buildroot 2025.02 constrói o `mesa3d` para o panfrost.

É o fork usado pelo sistema [GIOCHI-SYSTEM](https://github.com/xtrempkch-droid/GIOCHI-SYSTEM),
validado no aparelho **Powkiddy X55** (RK3566, kernel 6.12, DRM panfrost
UAPI 1.2.0, glibc 2.41). O histórico de medição e as limitações arquiteturais
estão neste repositório em [`docs/`](docs/).

> **Status no GIOCHI-SYSTEM: ALFA (opt-in).** O build padrão das imagens
> continua no **Mesa 24.0.9** do Buildroot 2025.02 — *"um novo driver com
> pouco uso pode travar o sistema e o torná-lo obsoleto; uma versão estável
> (padrão) e uma versão alfa (estável mas em fase de teste) deixa o sistema
> mais seguro"* (dono do projeto, 27/12/2026). Este fork entra com
> `GIOCHI_WITH_MESA_ALPHA=1` (`config/mesa-alpha.fragment` →
> `BR2_PACKAGE_MESA3D_GIOCHI_ALPHA=y`); sem a flag, nenhum override/ajuste
> deste repositório é aplicado. Ver `docs/gpu-drivers.md` §11 do GIOCHI-SYSTEM.

## Estado

| Item | Meta | Medido no X55 (Mesa 26.3.3) |
| --- | --- | --- |
| Versão do Mesa | 26.3.3 | `mesa-26.3.3.tar.xz` (sha256 `36d5dd6f…df025`) |
| Desktop GL | 3.3 Core | **`3.3 (Core Profile) Mesa 26.3.3`**, GLSL 3.30, 184 extensões |
| Extensões obrigatórias de 3.2/3.3 | 16/16 | 16/16 presentes |
| GLES (`giochi-opengl --resumo`) | — | `OpenGL ES 3.1 Mesa 26.3.3` · **44 PASS, 0 FAIL, 2 SKIP** (só GS/tess) |
| Vulkan | 1.3.x | **`apiVersion=1.3.363`**, 160 extensões, `Mali-G52 r1 MC1 (Panfrost)` |
| Testes funcionais GL 3.3 | — | `gl33_test`, `gl33_features`: **0 falhas** |
| Testes funcionais Vulkan | — | `vk_v7_test`, `vk_di_test`, `vk_prov_test`, `vk_tri_test`, `vulkan-probe`: **PASS** |
| Estabilidade | — | `dmesg` sem `JS_FAULT`/`DATA_INVALID_FAULT` do panfrost após os testes |
| Buildroot | 2025.02 | build completo de `powkiddy-x55` com `rc=0`; `node tests/run-all.mjs`: 1077 PASS, 0 FAIL, 1 SKIP |

O que **não** existe na Bifrost v7 (e não é "pendência", é hardware/upstream):
geometry shader, tessellation, `VK_EXT_transform_feedback`,
`VK_EXT_sampler_filter_minmax`, `customBorderColorWithoutFormat`,
`shader*ArrayNonUniformIndexing` divergente por lane e `drawIndirectCount`.
Detalhes e motivo em [`docs/limitacoes.md`](docs/limitacoes.md).

## Patches

Todos em [`patches/mesa-26.3.3/`](patches/mesa-26.3.3/):

| Patch | Arquivos | O que faz |
| --- | --- | --- |
| [`0001-panfrost-enable-gl33-on-bifrost-v7.patch`](patches/mesa-26.3.3/0001-panfrost-enable-gl33-on-bifrost-v7.patch) | `src/gallium/drivers/panfrost/pan_screen.c` | `is_gl3 = (dev->debug & PAN_DBG_GL3) \|\| dev->arch == 7`: OpenGL 3.2/3.3 Core e GLSL 3.30 por padrão na v7 |
| [`0002-panfrost-cpu-timestamp-fallback.patch`](patches/mesa-26.3.3/0002-panfrost-cpu-timestamp-fallback.patch) | `pan_device.h`, `pan_screen.c`, `pan_context.c` | kernel 6.12 (panfrost UAPI 1.2.0) não fornece `SYSTEM_TIMESTAMP_FREQUENCY`; sem `ARB_timer_query` o Mesa não expõe `GL_VERSION_3_3`. Fallback de CPU (`os_time_get_nano()`, 1 GHz) em `PIPE_QUERY_TIMESTAMP` / `TIME_ELAPSED` / `TIMESTAMP_DISJOINT` |
| [`0003-panvk-enable-v7-features.patch`](patches/mesa-26.3.3/0003-panvk-enable-v7-features.patch) | `panvk_physical_device.c`, `panvk_vX_physical_device.c` | remove o gate `PAN_I_WANT_A_BROKEN_VULKAN_DRIVER` **só para `arch == 7`**; habilita `VK_EXT_descriptor_indexing` + `descriptorIndexing` (com `descriptorBinding*UpdateAfterBind`, `UpdateUnusedWhilePending`, `PartiallyBound` e `max*UpdateAfterBind*`), `shaderFloat16` e `extendedDynamicState3ProvokingVertexMode`; mantém fora `shader*ArrayNonUniformIndexing` (`>= 9`) e `customBorderColorWithoutFormat` (v7 não suporta) |
| [`0004-build-without-llvm-prebuilt-libpan.patch`](patches/mesa-26.3.3/0004-build-without-llvm-prebuilt-libpan.patch) | `meson.build`, `src/compiler/spirv/meson.build`, `src/panfrost/libpan/meson.build` | usa SPIR-V pré-compilados do libpan (`prebuilt/libpan_v*.spv`) em vez de `mesa_clc`; permite `-Dllvm=disabled` no host |

O `mesa3d.hash` com sha256/sha512 do tarball e o hash de `docs/license.rst`
está em [`patches/mesa-26.3.3/mesa3d.hash`](patches/mesa-26.3.3/mesa3d.hash).

## Estrutura do repositório

```text
patches/mesa-26.3.3/   patches (formato -p1), hash do tarball e README por versão
prebuilt/              SPIR-V do libpan (6, 7, 9..14) usado pelo patch 0004
tests/                 sondas C de validação (GL 3.x e Vulkan) para rodar no aparelho
buildroot/             integração de referência no Buildroot 2025.02 / GIOCHI-SYSTEM
scripts/               apply.sh (aplica patches + prebuilt) e regen-libpan-spv.sh
docs/                  arquitetura, validação, limitações e guia de atualização do Mesa
```

## Aplicar em um Mesa 26.3.3 limpo

```bash
# a partir de um tarball oficial: https://archive.mesa3d.org/mesa-26.3.3.tar.xz
tar -xJf mesa-26.3.3.tar.xz
cd mesa-26.3.3
bash /caminho/para/mesa-panfrost-rk3566/scripts/apply.sh .
```

O script copia `prebuilt/libpan_v*.spv` para `src/panfrost/libpan/prebuilt/`
e aplica os patches com `patch -p1`. Ele confere a versão do Mesa pelo
`meson.build` e usa `patches/mesa-<versão>/` (veja
[`docs/atualizando-mesa.md`](docs/atualizando-mesa.md) para versões futuras).

## Build

### Dentro do GIOCHI-SYSTEM (Buildroot 2025.02) — modo ALFA

A integração pronta está em [`buildroot/`](buildroot/) e no repositório
GIOCHI-SYSTEM (`buildroot-external/`): o `config/mesa-alpha.fragment` (ligado
por `GIOCHI_WITH_MESA_ALPHA=1`) define `BR2_PACKAGE_MESA3D_GIOCHI_ALPHA=y`, e
é esse símbolo que destrava o bloco do 26.3.3: sobe `MESA3D_VERSION` para
26.3.3 (`override` dentro de `ifeq`), aplica os patches via
`BR2_GLOBAL_PATCH_DIR`, constrói `vtn_bindgen2` e `panfrost_compile` no host
sem LLVM (`host-mesa3d-tools` + `host-libdrm-host`) e liga
`BR2_PACKAGE_MESA3D_VULKAN_DRIVER_PANFROST=y` (no
`device/<aparelho>/mesa-alpha.fragment` dos aparelhos com `arch == 7`, X55 e
X35H). Sem a flag o build usa o **Mesa 24.0.9 estável** do Buildroot.

```bash
GIOCHI_WITH_MESA_ALPHA=1 bash scripts/build-device.sh powkiddy-x55   # no GIOCHI-SYSTEM
GIOCHI_WITH_MESA_ALPHA=1 bash scripts/build-in-container.sh powkiddy-x55
```

No CI do GIOCHI-SYSTEM o mesmo modo é o input `mesa_alpha: true` do
`workflow_dispatch` (o padrão é `false`, imagem estável).

### Cross build manual (sem Buildroot)

1. Construa os tools de host sem LLVM (uma vez):

```bash
meson setup host-build mesa-26.3.3 \
  -Dgallium-drivers=panfrost -Dvulkan-drivers= -Dtools=panfrost \
  -Dllvm=disabled -Dmesa-clc=auto -Dprecomp-compiler=auto \
  -Dplatforms= -Dglvnd=disabled -Dglx=disabled -Degl=disabled \
  -Dgbm=disabled -Dgles1=disabled -Dgles2=disabled \
  -Dgallium-extra-hud=false -Dpanfrost-rust=false
ninja -C host-build src/compiler/spirv/vtn_bindgen2 src/panfrost/clc/panfrost_compile
```

2. Cross build do Mesa usando esses tools:

```bash
PATH=$PWD/host-build/src/compiler/spirv:$PWD/host-build/src/panfrost/clc:$PATH \
meson setup cross-build mesa-26.3.3 --cross-file cross-aarch64.conf \
  -Dgallium-drivers=panfrost,softpipe -Dvulkan-drivers=panfrost \
  -Dllvm=disabled -Dgbm=enabled -Degl=enabled -Dgles1=enabled -Dgles2=enabled \
  -Dopengl=true -Dglx=disabled -Dglvnd=disabled \
  -Dmesa-clc=system -Dprecomp-compiler=system -Dpanfrost-rust=false \
  -Dmicrosoft-clc=disabled -Ddisplay-info=disabled
ninja -C cross-build \
  src/gallium/targets/dri/libgallium-26.3.3.so \
  src/panfrost/vulkan/libvulkan_panfrost.so
```

## Validar no aparelho

As sondas em [`tests/`](tests/) (veja [`tests/README.md`](tests/README.md))
são compiladas com o toolchain cruzado do Buildroot e copiadas para o
aparelho. O resultado esperado no X55 está em
[`docs/validacao.md`](docs/validacao.md):

```text
gl_ver_probe   -> GL_VERSION = 3.3 (Core Profile) Mesa 26.3.3 | GLSL = 3.30 | 184 extensões
gl33_test      -> RESULTADO GL 3.3 Core: PASS
gl33_features  -> RESUMO: 0 falhas
vk_v7_test     -> RESULTADO v7 features: features=OK, 0 falha(s)
vk_di_test     -> RESULTADO descriptor indexing (update-after-bind + partially-bound): PASS
vk_prov_test   -> RESULTADO provoking vertex: PASS
vk_tri_test    -> RESULTADO Vulkan 1.3 (dynamic rendering + sync2 + draw): PASS
vulkan-probe   -> devices: 1 (api 1.3.363) / clear-img PASS / render pass PASS
dmesg          -> sem JS_FAULT / DATA_INVALID_FAULT do panfrost
```

## Atualizando para versões futuras do Mesa

O passo a passo — onde cada patch costuma conflitar, como regerar os SPIR-V do
libpan, o que conferir para ver se o upstream já resolveu o problema e como
validar — está em [`docs/atualizando-mesa.md`](docs/atualizando-mesa.md).

## Documentação

- [`docs/arquitetura.md`](docs/arquitetura.md) — o que cada patch muda, por
  quê, e decisões de projeto (incluindo a integração Buildroot e suas
  armadilhas).
- [`docs/validacao.md`](docs/validacao.md) — medições no X55, sondas e
  checklist de validação.
- [`docs/limitacoes.md`](docs/limitacoes.md) — o que a Bifrost v7 não faz e o
  que faltaria para ter.
- [`docs/atualizando-mesa.md`](docs/atualizando-mesa.md) — guia de rebase para
  Mesa 26.x/27.x em diante.
- [`docs/roadmap.md`](docs/roadmap.md) — roadmap original (Panfrost GL 3.3+ e
  PanVK) que guiou o trabalho.

## Licença

Os patches derivam do código do Mesa (MIT) e são distribuídos sob a mesma
licença — veja [`LICENSE`](LICENSE). "Mesa" é marca do projeto Mesa 3D; este
não é um fork oficial do upstream.
