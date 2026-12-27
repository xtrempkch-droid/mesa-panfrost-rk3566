# Guia de atualização para versões futuras do Mesa

Este repositório guarda os patches **por versão do Mesa** em
`patches/mesa-<versão>/`. O `scripts/apply.sh` detecta a versão do Mesa pela
linha `project('mesa', ... version : 'X.Y.Z' ...)` do `meson.build` e aplica
o diretório correspondente. Para uma versão nova, o trabalho é:

1. criar `patches/mesa-<nova>/` com os patches adaptados e o `mesa3d.hash`;
2. regerar os SPIR-V pré-compilados do `libpan` **se** os `.cl` mudaram;
3. atualizar a versão/hash no Buildroot do GIOCHI-SYSTEM;
4. buildar e rodar o checklist de `docs/validacao.md`.

Nada disso é específico da v7 do Mesa 26: os pontos de conflito e como
resolver cada um estão abaixo.

## 1. Baixar a versão nova e testar a aplicação

```bash
VER=26.4.0   # exemplo
curl -LO https://archive.mesa3d.org/mesa-$VER.tar.xz
sha256sum mesa-$VER.tar.xz && sha512sum mesa-$VER.tar.xz
tar -xJf mesa-$VER.tar.xz
```

Copie os patches da versão anterior e teste em dry-run **sem** editar ainda:

```bash
cp -a patches/mesa-26.3.3 patches/mesa-$VER
for p in patches/mesa-$VER/*.patch; do
    echo "== $p"
    patch -p1 --dry-run -d mesa-$VER < "$p" || echo "CONFLITO em $p"
done
```

(Ou, se a árvore for um clone git: `git -C mesa-$VER apply --check ../patches/mesa-$VER/*.patch`.)

## 2. Onde cada patch costuma conflitar e como resolver

### 0001 — GL 3.3 padrão na v7 (`pan_screen.c`)

Procurar em `src/gallium/drivers/panfrost/pan_screen.c`:

```c
bool is_gl3 = dev->debug & PAN_DBG_GL3;
```

- **Se o upstream já tiver `dev->arch == 7` na condição** (ou removido o gate
  de GL3), **descarte o patch 0001** — não é mais necessário.
- **Se a linha/about mudou de lugar**, reaplique a mesma ideia:
  `bool is_gl3 = (dev->debug & PAN_DBG_GL3) || dev->arch == 7;`
- A constante `PAN_DBG_GL3` pode ter sido renomeada; confira o enum de debug
  em `pan_screen.h` / `pan_device.h`.

### 0002 — fallback de CPU para timestamp queries

Conferir em `src/gallium/drivers/panfrost/pan_screen.c` os campos de caps:

```c
caps->query_time_elapsed = caps->query_timestamp = ... ;
```

e em `pan_context.c` os `case PIPE_QUERY_TIMESTAMP`, `PIPE_QUERY_TIME_ELAPSED`
e `PIPE_QUERY_TIMESTAMP_DISJOINT`. O patch introduz
`pan_has_gpu_timestamps()` em `pan_device.h` e usa `os_time_get_nano()` nos
pontos em que o upstream emitia `panfrost_emit_write_timestamp` /
`pan_kmod_query_timestamp`.

- **Se o kernel mínimo do projeto passar a fornecer
  `DRM_PANFROST_PARAM_SYSTEM_TIMESTAMP_FREQUENCY`** (UAPI mais novo que o
  1.2.0 do kernel 6.12), o `gpu_can_query_timestamp` do kernel fica verdadeiro
  e o Mesa expõe `ARB_timer_query` sozinho: o patch 0002 pode ser
  **removido** (ou mantido, que ele fica inativo — `pan_has_gpu_timestamps()`
  retorna true e o caminho de GPU é usado).
- Se o upstream refatorar as query functions para `struct pipe_query` com
  outra estrutura (ex.: `query->start`/`query->end` mudou de tipo), adapte os
  blocos `if (!pan_has_gpu_timestamps(dev)) { … }`.
- `panfrost_get_timestamp()` é o fallback de `pipe_screen->get_timestamp`.

### 0003 — PanVK na v7

Dois arquivos:

1. `src/panfrost/vulkan/panvk_physical_device.c` — o `switch (arch)` do gate
   `PAN_I_WANT_A_BROKEN_VULKAN_DRIVER`. Se o `case 7:` já não estiver no grupo
   de baixo, **descarte** esta parte. Se o gate tiver mudado de função,
   procure por `PAN_I_WANT_A_BROKEN_VULKAN_DRIVER` no diretório
   `src/panfrost/vulkan/`.
2. `src/panfrost/vulkan/panvk_vX_physical_device.c` — as tabelas de features
   e propriedades. Confira com:

   ```bash
   grep -n "PAN_ARCH >= 9\|PAN_ARCH >= 10\|descriptorIndexing\|shaderFloat16\|UpdateAfterBind\|ProvokingVertex" \
       src/panfrost/vulkan/panvk_vX_physical_device.c
   ```

   O que o patch muda (e deve continuar mudando na v7):
   - `EXT_descriptor_indexing`, `descriptorIndexing`,
     `descriptorBinding*UpdateAfterBind`,
     `descriptorBindingUpdateUnusedWhilePending`,
     `descriptorBindingPartiallyBound`, `maxUpdateAfterBindDescriptorsInAllPools`
     e os `maxPerStage*`/`maxPerSet*`/`maxDescriptorSetUpdateAfterBind*`:
     de `PAN_ARCH >= 9` para `>= 7` (os limites `0` viram
     `PAN_ARCH >= 7 ? … : 0`);
   - `shaderFloat16`: de `PAN_ARCH >= 10` para `>= 7`;
   - `extendedDynamicState3ProvokingVertexMode`: `false` → `true`.

   O que **não** pode ser relaxado na v7:
   - `shader*ArrayNonUniformIndexing` continua `PAN_ARCH >= 9` (índice
     divergente por lane colapsa no lane 0 do quad na v7 — ver
     `docs/limitacoes.md`);
   - `samplerFilterMinmax` continua `PAN_ARCH >= 10`;
   - `customBorderColorWithoutFormat` continua fora da v7.

   Se o upstream mudar o nome de algum campo do struct de
   `VkPhysicalDeviceVulkan12Features`/`Properties`, o compilador aponta a
   linha — adapte o nome mantendo o `>= 7`.

### 0004 — build sem LLVM (libpan pré-compilado)

Conferir:

- `meson.build`: a lista `with_driver_using_cl` ainda contém
  `with_gallium_panfrost` / `with_panfrost_vk`? O `find_program('mesa_clc',
  native : true)` ainda está incondicional no bloco
  `if get_option('mesa-clc') == 'system'`?
- `src/compiler/spirv/meson.build`: a condição que constrói
  `prog_vtn_bindgen2` precisa incluir `with_any_panfrost` (senão o link do
  libpan não acha o gerador);
- `src/panfrost/libpan/meson.build`: o `custom_target` que chamava
  `prog_mesa_clc` precisa voltar a ser um `configure_file` copiando
  `prebuilt/libpan_v<ver>.spv`.

Se o upstream mudar a forma de gerar os SPIR-V (ex.: mover de `mesa_clc` para
outra ferramenta, ou incluir mais arquiteturas), é aqui que o patch conflita.
Ver a seção 3 para regerar os `.spv`.

## 3. Regerar os SPIR-V pré-compilados (`prebuilt/`)

Necessário **somente** se algum `.cl` de `src/panfrost/libpan/` mudou entre a
versão anterior e a nova (`libpan_copy.cl`, `query_pool.cl`, `draw_helper.cl`,
`indirect_dispatch.cl`), ou se a lista de arquiteturas do
`foreach ver : [...]` em `src/panfrost/libpan/meson.build` mudou.

```bash
# precisa de um host com LLVM/Clang (clang, llvm-config), meson e ninja.
bash scripts/regen-libpan-spv.sh /caminho/mesa-<nova-versao>
```

O script ([`scripts/regen-libpan-spv.sh`](../scripts/regen-libpan-spv.sh)):
1. faz `meson setup` de um build **nativo** do Mesa (host) com
   `-Dllvm=enabled -Dmesa-clc=auto` (é o `mesa_clc` que compila OpenCL C em
   SPIR-V), `-Dgallium-drivers=panfrost -Dtools=panfrost -Dvulkan-drivers=`;
2. roda `ninja` nos alvos `src/panfrost/libpan/libpan_v<ver>.spv` de cada
   arquitetura;
3. copia os `.spv` para `prebuilt/` do repositório.

Atenção: esse build do Mesa **não** é o mesmo do target (que é sem LLVM). Os
`.spv` são idênticos em conteúdo semântico aos do build com LLVM; o build do
target só faz `configure_file(copy: true)` (patch 0004).

## 4. Criar o pacote da versão nova

```bash
mkdir -p patches/mesa-$VER
cp patches/mesa-26.3.3/0001-*.patch ... patches/mesa-$VER/   # adaptados
"$EDITOR" patches/mesa-$VER/README.md                         # índice/observações
```

O `mesa3d.hash` para a nova versão (usado pelo Buildroot; formato
`sha256  <hash>  mesa-$VER.tar.xz`):

```bash
sha256sum mesa-$VER.tar.xz
sha512sum mesa-$VER.tar.xz
sha256sum mesa-$VER/docs/license.rst
```

Escreva em `patches/mesa-$VER/mesa3d.hash`:

```text
# Mesa <VER> (mesa-<VER>.tar.xz) — tarball oficial de archive.mesa3d.org
sha256  <sha256 do tarball>  mesa-<VER>.tar.xz
sha512  <sha512 do tarball>  mesa-<VER>.tar.xz
# License (legal-info do Buildroot confere docs/license.rst)
sha256  <sha256 de docs/license.rst>  docs/license.rst
```

O `scripts/apply.sh` também usa o `mesa3d.hash`? Não: o `apply.sh` só aplica
os patches; o hash é lido pelo Buildroot. Guarde-o aqui por completude e
copie-o para a árvore do Buildroot no passo 5.

## 5. Atualizar o Buildroot do GIOCHI-SYSTEM

No repositório `GIOCHI-SYSTEM`:

1. `config/package-overrides.mk`:
   `override MESA3D_VERSION = <VER>` (a receita usa `=` e é incluída depois do
   override file, por isso o `override` é obrigatório).
2. Copie os patches para
   `buildroot-external/patches/mesa3d/<VER>/`:
   ```bash
   mkdir -p buildroot-external/patches/mesa3d/$VER
   cp ../mesa-panfrost-rk3566/patches/mesa-$VER/*.patch buildroot-external/patches/mesa3d/$VER/
   cp ../mesa-panfrost-rk3566/patches/mesa-$VER/mesa3d.hash buildroot-external/patches/mesa3d/$VER/
   ln -sf mesa3d.hash buildroot-external/patches/mesa3d/$VER/mesa3d-tools.hash
   ```
   O symlink `buildroot-external/patches/mesa3d-tools -> mesa3d` já faz o
   `host-mesa3d-tools` aplicar os mesmos patches; o `mesa3d-tools.hash` é o
   hash que o `host-mesa3d-tools` usa para validar o tarball compartilhado.
3. Se o tarball novo mudou de nome/URL, o `MESA3D_SOURCE` da receita usa
   `mesa-$(MESA3D_VERSION).tar.xz`, então nada a fazer além do hash.
4. Conferir opções de meson novas/removidas:
   ```bash
   grep -n "^-D\|filter-out\|MESA3D_CONF_OPTS" \
       buildroot-external/external.mk
   # e, no Mesa novo:
   grep -n "'mesa-clc'\|'precomp-compiler'\|'dri3'\|'gallium-vdpau'\|'osmesa'" \
       mesa-$VER/meson.options
   ```
   O bloco `MESA3D_CONF_OPTS := $(filter-out ...)` em `external.mk` remove
   opções que o Mesa 26.3.3 não aceita (`-Ddri3`, `-Dgallium-omx`,
   `-Dgallium-xa`, `-Dgallium-vdpau`, `-Dgallium-vc4-neon`,
   `-Dgallium-opencl`, `-Dosmesa`); ajuste a lista se o Mesa novo mexer
   nessas opções.
5. Se o `host-mesa3d-tools` (ou o build sem LLVM) quebrar em dependência nova,
   o erro aparece no `meson setup` do `host-mesa3d-tools-<VER>` e/ou do
   `mesa3d-<VER>` em `work/<device>/build.log`. Exemplos já resolvidos no
   Buildroot 2025.02: `host-python-pyyaml`, `host-libdrm-host`,
   `host-python-glslang` (Vulkan), `host-python-mako`, `host-bison`,
   `host-flex`, `host-zlib`, `host-expat`.
6. Rodar o build e a suíte do GIOCHI-SYSTEM:
   ```bash
   GIOCHI_SYSTEM_KEEP_WORK=1 bash scripts/build-in-container.sh powkiddy-x55
   node tests/run-all.mjs
   ```

## 6. Quando o upstream já resolveu (quando remover patches)

Antes de portar cada patch, confira se a versão nova já faz aquilo:

| Patch | Como conferir | Se já estiver resolvido |
| --- | --- | --- |
| 0001 GL 3.3 | `grep -n "is_gl3" src/gallium/drivers/panfrost/pan_screen.c` | descarte o 0001 |
| 0002 timestamps | `grep -rn "gpu_can_query_timestamp\|SYSTEM_TIMESTAMP_FREQUENCY" src/gallium/drivers/panfrost/ include/drm-uapi/panfrost_drm.h` e o kernel do aparelho | se o kernel expõe o parâmetro, o patch pode ser removido (ou mantido inativo) |
| 0003 PanVK gate | `grep -n "PAN_I_WANT_A_BROKEN_VULKAN_DRIVER" -B5 -A10 src/panfrost/vulkan/panvk_physical_device.c` | se `case 7:` já não está no gate, remova essa parte |
| 0003 features v7 | `grep -n "descriptorIndexing\|shaderFloat16\|ProvokingVertex" src/panfrost/vulkan/panvk_vX_physical_device.c` | se já estão `PAN_ARCH >= 7`/`true` para v7, remova as linhas correspondentes |
| 0004 sem LLVM | `grep -n "with_gallium_panfrost\|with_panfrost_vk\|prog_mesa_clc" meson.build` | se o `mesa_clc` deixou de ser exigido para panfrost ou se existe opção oficial, descarte |

Se **todos** os patches forem absorvidos pelo upstream numa versão, o
repositório pode ser aposentado; até lá, mantenha a pasta
`patches/mesa-<versão-anterior>/` intacta para reprodutibilidade (o build do
GIOCHI-SYSTEM fixa a versão, não usa a mais recente).

## 7. Validação obrigatória após o rebase

Seguir o checklist de [`docs/validacao.md`](validacao.md) no aparelho com a
imagem nova. Um patch "que aplicou limpo" não é prova de nada: o teste que
importa é o `vk_info_probe`/`gl33_features`/`vulkan-probe` no X55 e o
`dmesg` sem `JS_FAULT`/`DATA_INVALID_FAULT`.

## 8. Convenção de branches/tags deste repositório

- `main`: última versão suportada (hoje Mesa 26.3.3).
- Cada versão tem sua pasta `patches/mesa-<versão>/`; ao atualizar, **não**
  apague a pasta anterior — ela documenta o que funcionou e facilita voltar.
- Opcionalmente crie uma tag/release `mesa-<versão>` no GitHub com os
  binários/notas da validação daquela versão.
