# Arquitetura do fork: o que cada patch faz e por quê

Alvo: **Rockchip RK3566**, GPU **Mali-G52 r1 MC1** — arquitetura **Bifrost
v7** (`dev->arch == 7` no Panfrost; `PAN_ARCH == 7` no compilador Bifrost e no
PanVK). Base: **Mesa 26.3.3** (`mesa-26.3.3.tar.xz`). Kernel de referência:
**6.12** com `panfrost` UAPI **1.2.0** e glibc 2.41.

O Mesa 26.3.3 já traz compilador Bifrost, Gallium `panfrost` e PanVK
funcionais para a v7; o que os patches fazem é **destravar recursos que o
upstream mantém atrás de gates de maturidade** (GL 3.3 experimental, PanVK
"não conformante", descriptor indexing só em Valhall, `mesa_clc` exigindo
LLVM no host) e **preencher uma lacuna do kernel 6.12** (timestamps de GPU).

---

## 1. Patch 0001 — OpenGL 3.3 Core padrão na Bifrost v7

Arquivo: `src/gallium/drivers/panfrost/pan_screen.c`.

O Panfrost preenche `caps->glsl_feature_level = 140` (GLSL 1.40, GL 3.1) e
`caps->glsl_feature_level_compatibility = 140`. O caminho de GL 3.x existe,
mas vem desligado:

```c
-   /* Our GL 3.x implementation is WIP */
-   bool is_gl3 = dev->debug & PAN_DBG_GL3;
+   bool is_gl3 = (dev->debug & PAN_DBG_GL3) || dev->arch == 7;
```

`is_gl3` controla `caps->glsl_feature_level = 330` e os caps de shader; é o
que o `PAN_MESA_DEBUG=gl3` liga manualmente. No fork, a v7 (Mali-G52) passa a
ser GL 3.3 por padrão, **sem depender de variável de ambiente**.

Requisitos obrigatórios de `GL_VERSION_3_2` e `GL_VERSION_3_3`
(`src/mesa/main/version.c`, `src/mesa/state_tracker/st_extensions.c`) foram
auditados e todos os 16 estão presentes no driver na v7:

```text
GL_ARB_depth_clamp                      GL_ARB_draw_elements_base_vertex
GL_ARB_fragment_coord_conventions       GL_EXT_provoking_vertex
GL_ARB_seamless_cube_map                GL_ARB_sync
GL_ARB_texture_multisample              GL_EXT_vertex_array_bgra
GL_ARB_blend_func_extended              GL_ARB_explicit_attrib_location
GL_ARB_instanced_arrays                 GL_ARB_shader_bit_encoding
GL_ARB_texture_rgb10_a2ui               GL_ARB_timer_query
GL_ARB_vertex_type_2_10_10_10_rev       GL_EXT_texture_swizzle
```

O único que dependia do kernel era `GL_ARB_timer_query` (patch 0002).

## 2. Patch 0002 — fallback de CPU para timestamp queries

Arquivos: `src/gallium/drivers/panfrost/pan_device.h`,
`src/gallium/drivers/panfrost/pan_screen.c`,
`src/gallium/drivers/panfrost/pan_context.c`.

O `DRM_PANFROST_PARAM_SYSTEM_TIMESTAMP_FREQUENCY` (e
`gpu_can_query_timestamp`) **não existe no panfrost UAPI 1.2.0 do kernel
6.12**. Resultado no Mesa sem o patch:

- `caps->query_time_elapsed = caps->query_timestamp = false`;
- `ARB_timer_query` não é exposta;
- `_mesa_compute_version()` em `version.c` não fecha `ver_3_3` — o driver
  fica **preso em GL 3.1** mesmo com `PAN_MESA_DEBUG=gl3` (o `gl33` só
  anunciaria GLSL 3.30, mas o desktop GL continuaria 3.1).

O patch adiciona:

- `pan_has_gpu_timestamps(dev)` em `pan_device.h`: verdadeiro apenas quando o
  kernel informa `gpu_can_query_timestamp` e `timestamp_frequency != 0`;
- `caps->query_time_elapsed = caps->query_timestamp =
  pan_has_gpu_timestamps(dev) || dev->arch == 7`;
- `panfrost_get_timestamp()` usa `os_time_get_nano()` quando não há timestamp
  de GPU;
- em `pan_context.c`, os caminhos de `PIPE_QUERY_TIMESTAMP`,
  `PIPE_QUERY_TIME_ELAPSED` e `PIPE_QUERY_TIMESTAMP_DISJOINT` passam a usar
  `query->start`/`query->end` preenchidos por `os_time_get_nano()` (frequência
  reportada de 1 GHz = `UINT64_C(1000000000)`).

**Compatibilidade futura:** o fallback é condicional. Se um kernel mais novo
expor `SYSTEM_TIMESTAMP_FREQUENCY` (UAPI com suporte a timestamps de GPU), o
driver volta a usar os timestamps reais da GPU sozinho; o patch 0002 não
precisa ser removido para isso (e pode ser dispensado quando o kernel mínimo
do projeto passar a ter o suporte).

## 3. Patch 0003 — PanVK na Bifrost v7

Arquivos: `src/panfrost/vulkan/panvk_physical_device.c` e
`src/panfrost/vulkan/panvk_vX_physical_device.c`.

### Gate de "driver quebrado"

O PanVK se recusa a inicializar em `arch 6/7/11/14` sem
`PAN_I_WANT_A_BROKEN_VULKAN_DRIVER=1`:

```c
switch (arch) {
case 7:   /* Mali-G52: habilitado neste fork */
   break;
case 6:
case 11:
case 14:
   if (!os_get_option("PAN_I_WANT_A_BROKEN_VULKAN_DRIVER"))
      return vk_errorf(... VK_ERROR_INCOMPATIBLE_DRIVER ...);
}
```

O patch remove **somente** `case 7` do grupo; v6 (Mali-G31, R35S) continua
exigindo o override, e a arquitetura v6 não recebeu as features abaixo.

### Features novas na v7 (`panvk_vX_physical_device.c`)

| Feature / propriedade | Antes (upstream) | Depois no v7 | Por quê |
| --- | --- | --- | --- |
| `EXT_descriptor_indexing` | `PAN_ARCH >= 9` | `>= 7` | arrays de descriptors com índice **uniforme** (push constant) funcionam na v7; testado 0..3 |
| `descriptorIndexing` | `PAN_ARCH >= 9` | `>= 7` | idem |
| `descriptorBindingUniformBufferUpdateAfterBind` (e sampled/storage image, storage/uniform texel buffer) | `>= 9` | `>= 7` | o descriptor set da v7 vive em BO visível à GPU, com flush no `UpdateDescriptorSets`; testado com `vkUpdateDescriptorSets` depois de `vkCmdBeginCommandBuffer` |
| `descriptorBindingUpdateUnusedWhilePending` | `>= 9` | `>= 7` | depende do anterior |
| `descriptorBindingPartiallyBound` | `>= 9` | `>= 7` | testado com array de descriptors com buracos |
| `maxUpdateAfterBindDescriptorsInAllPools` e `max*UpdateAfterBind*` | `>= 9 ? … : 0` | `>= 7 ? … : 0` | limites coerentes com as features ligadas |
| `shaderFloat16` | `>= 10` | `>= 7` | FP16 é suportado pelo Bifrost; shader de teste lê 64,128,191,255 |
| `extendedDynamicState3ProvokingVertexMode` | `false` | `true` | provoking vertex FIRST/LAST dinâmico testado |

O que o patch **mantém fora** e por quê:

- `shader*ArrayNonUniformIndexing` continua `PAN_ARCH >= 9`. Medido na v7:
  índice não-uniforme divergente por lane em fragment shader **colapsa para o
  primeiro lane do quad** (ex.: índice calculado por `gl_FragCoord`). A
  indexação uniforme (via push constant/uniform) funciona. Expor o bit faria
  apps assumirem indexação divergente correta e renderizarem errado.
- `samplerFilterMinmax` continua `PAN_ARCH >= 10` — o descritor SAMPLER da v7
  não tem o campo `Reduction mode` (existe só no XML v10+).
- `customBorderColorWithoutFormat` continua `PAN_ARCH != 7` — a v7 usa
  reswizzle AFBC BGR no border color.

## 4. Patch 0004 — build sem LLVM com SPIR-V pré-compilados

Arquivos: `meson.build`, `src/compiler/spirv/meson.build`,
`src/panfrost/libpan/meson.build`.

O Buildroot 2025.02 constrói o `mesa3d` com `-Dllvm=disabled`
(`BR2_PACKAGE_MESA3D_GALLIUM_DRIVER_PANFROST` não depende de LLVM nessa
versão). O Mesa 26.3.3, porém, inclui `with_gallium_panfrost` e
`with_panfrost_vk` em `with_driver_using_cl`, o que:

1. exige `mesa_clc` (compilado com Clang/LLVM) no host;
2. usa o `mesa_clc` para compilar os `.cl` de `src/panfrost/libpan/`
   (`libpan_copy.cl`, `query_pool.cl`, `draw_helper.cl`,
   `indirect_dispatch.cl`) por arquitetura (v6..v14) em SPIR-V, que depois
   viram C via `vtn_bindgen2` e são compilados para Bifrost via
   `panfrost_compile`.

O patch faz o build **sem `mesa_clc`**:

- `with_driver_using_cl` deixa de listar panfrost/PanVK;
- `prog_mesa_clc = find_program('mesa_clc')` só é exigido se
  `with_driver_using_cl` ou `with_gallium_rusticl`;
- `src/compiler/spirv/meson.build`: `with_any_panfrost` passa a construir
  `vtn_bindgen2` (que não precisa de LLVM);
- `src/panfrost/libpan/meson.build`: troca o `custom_target` que chamava
  `mesa_clc` por `configure_file(input: 'prebuilt/libpan_v<ver>.spv', copy: true)`.

Os SPIR-V ficam versionados em [`prebuilt/`](../prebuilt/) e são copiados pelo
`scripts/apply.sh` para `src/panfrost/libpan/prebuilt/`. Eles vêm do próprio
`mesa_clc` do Mesa 26.3.3 sobre os `.cl` dessa versão. **Se os `.cl` mudarem
numa versão futura do Mesa, regenere-os** — veja
[`atualizando-mesa.md`](atualizando-mesa.md) e
[`scripts/regen-libpan-spv.sh`](../scripts/regen-libpan-spv.sh).

O que ainda é construído no host: `vtn_bindgen2` e `panfrost_compile` (ambos
sem LLVM). No GIOCHI-SYSTEM isso é o pacote `host-mesa3d-tools`; como o
Buildroot 2025.02 não tem `host-libdrm` e `pan_kmod.c` inclui `xf86drm.h` sem
condicional, o repositório também traz `host-libdrm-host`.

## 5. Integração Buildroot (referência)

Os arquivos de referência estão em [`buildroot/`](../buildroot/):

- `Config.in.fragment`: símbolo
  `BR2_PACKAGE_MESA3D_VULKAN_DRIVER_PANFROST` (`select
  BR2_PACKAGE_MESA3D_VULKAN_DRIVER` + `BR2_PACKAGE_VULKAN_LOADER`);
- `external.mk.fragment`: `override MESA3D_VERSION = 26.3.3` (em
  `config/package-overrides.mk` porque a receita usa `=` e é incluída depois),
  `override MESA3D_PKGDIR` para um diretório vazio, `patsubst swrast,softpipe`,
  `filter-out` das opções de meson removidas no 26.3.3, `-Dmesa-clc=system
  -Dprecomp-compiler=system`, `host-python-pyyaml` (Mesa 26 exige PyYAML) e
  pré-requisitos explícitos do `.stamp_configured`;
- `package/mesa3d-tools/mesa3d-tools.mk`: `host-mesa3d-tools`
  (`vtn_bindgen2` + `panfrost_compile` sem LLVM);
- `package/libdrm-host/`: `host-libdrm-host` (reusa o tarball
  `libdrm-2.4.124` do pacote de target).

Armadilhas medidas no build real do GIOCHI-SYSTEM (todas documentadas em
`AGENTS.md §12.109`):

1. `MESA3D_DEPENDENCIES += host-mesa3d-tools` no `external.mk` aparece no
   `make -p` mas **não cria ordem de build** (`FINAL_DEPENDENCIES` já foi
   expandido quando `mesa3d.mk` foi lido). É preciso
   `$(MESA3D_DIR)/.stamp_configured: | host-mesa3d-tools host-python-pyyaml`.
2. A receita `package/mesa3d` do Buildroot aplica 4 patches do Mesa 24.0.9
   (LIBCLC, vc4, rand_xor, uClibc) e o `patch` morre em "No file to patch" no
   26.3.3. Solução: `override MESA3D_PKGDIR` para um diretório vazio, deixando
   os patches só virem do `BR2_GLOBAL_PATCH_DIR` (`patches/mesa3d/26.3.3/`).
3. `meson setup` do `host-mesa3d-tools` já recebe `--buildtype=release` do
   `host-meson-package`; repetir `-Dbuildtype=release` aborta com "Got argument
   buildtype as both".
4. `-Dgallium-drivers=panfrost` é obrigatório no build de host (sem gallium o
   `src/compiler/nir` vira modo `with_nir_headers_only` e o link dos tools
   falha).
5. `-Dmesa-clc=auto`/`-Dprecomp-compiler=auto` no host: `system` procuraria os
   próprios binários no `PATH`; `auto` os constrói.

## 6. O que foi mantido igual ao upstream

- Formato dos patches `-p1` sem cabeçalho `git format-patch` (aplicam com
  `patch -p1` ou `git apply`).
- Nenhuma mudança em código de compilador Bifrost/NIR ou em formato de
  imagem: os patches só mexem em **caps/features**, **queries** e **meson**.
  Isso reduz muito o risco de regressão e facilita o rebase em versões
  futuras.
