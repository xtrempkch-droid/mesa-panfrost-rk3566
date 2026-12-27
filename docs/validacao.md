# Validação no aparelho

Tudo abaixo foi medido no **Powkiddy X55** (Rockchip RK3566, Mali-G52 r1 MC1,
Bifrost v7) com os binários gerados pelo **próprio build do Buildroot 2025.02**
(`scripts/build-in-container.sh powkiddy-x55`), **sem nenhuma variável de
ambiente** (`PAN_MESA_DEBUG`, `PAN_I_WANT_A_BROKEN_VULKAN_DRIVER`,
`MESA_LOADER_DRIVER_OVERRIDE` etc. não foram usadas).

Ambiente do aparelho:

| Item | Valor |
| --- | --- |
| GPU | `Mali-G52 r1 MC1 (Panfrost)` — `arch == 7` |
| Kernel | Linux 6.12.0 (`panfrost` UAPI 1.2.0; `drm` 1.2.0 em `minor 1`) |
| Libc | glibc 2.41 |
| Mesa | 26.3.3 (`libgallium-26.3.3.so`, `libvulkan_panfrost.so`) |
| Loader Vulkan | `libvulkan.so.1` → `libvulkan.so.1.3.262` (Buildroot) |
| ICD | `/usr/share/vulkan/icd.d/panfrost_icd.cortex-a55.json` |
| Rootfs | Buildroot 2025.02, imagem `out/powkiddy-x55` |

## Como compilar as sondas

As sondas em [`tests/`](../tests/) usam só EGL/GLES e Vulkan e compilam com o
toolchain cruzado do Buildroot (o sysroot já tem os headers e as libs do
target). Exemplo com o work do GIOCHI-SYSTEM:

```bash
WORK=$HOME/.cache/giochi-system/work/powkiddy-x55/build
CC=$WORK/host/bin/aarch64-buildroot-linux-gnu-gcc

cd tests
for t in gl_ver_probe gl33_test gl33_features; do
    $CC -O2 -o "$t" "$t.c" -lEGL -lGLESv2
done
for t in vk_info_probe vk_v7_test vk_di_test vk_prov_test vk_tri_test; do
    $CC -O2 -o "$t" "$t.c" -lvulkan
done

ssh root@<ip> 'mkdir -p /tmp/tools'
scp gl_ver_probe gl33_test gl33_features \
    vk_info_probe vk_v7_test vk_di_test vk_prov_test vk_tri_test \
    root@<ip>:/tmp/tools/
ssh root@<ip> 'cd /tmp/tools && ./gl_ver_probe && ./gl33_test && ./gl33_features'
```

O `vulkan-probe` (enumeração, `vkCmdClearColorImage` e render pass
`loadOp=CLEAR` sem draw) vive no repositório GIOCHI-SYSTEM
(`scripts/vulkan-probe.c` + `scripts/vulkan-probe.sh`).

## Desktop OpenGL

```text
$ ./gl_ver_probe
GL_VERSION = 3.3 (Core Profile) Mesa 26.3.3
GLSL = 3.30
extensoes=184
```

```text
$ ./gl33_test
...
  GL_ARB_timer_query                         SIM
  GL_ARB_vertex_type_2_10_10_10_rev          SIM
  GL_EXT_texture_swizzle                     SIM
pixel = 64,128,191,255 (esperado 64,128,191,255) glGetError=0x0
RESULTADO GL 3.3 Core: PASS
```

```text
$ ./gl33_features
GL: 3.3 (Core Profile) Mesa 26.3.3 | Mali-G52 r1 MC1 (Panfrost)
  ARB_shader_bit_encoding (floatBitsToInt)   PASS
  ARB_vertex_type_2_10_10_10_rev             PASS
  ARB_draw_elements_base_vertex              PASS
  gl_ClipDistance (nir_lower_clip_fs)        PASS
  ARB_depth_clamp (fora do far plane)        PASS
  ARB_texture_rgb10_a2ui (RT integer)        PASS
    readback: 1 1023 512 3 err=0x0
    TIME_ELAPSED=221084 ns GL_TIMESTAMP=1134222887248 err=0x0
  ARB_timer_query (GL_TIME_ELAPSED/GL_TIMESTAMP) PASS
RESUMO: 0 falhas
```

O `TIME_ELAPSED` varia a cada execução (é uma medida real de tempo de CPU
entre `glBeginQuery`/`glEndQuery`); `GL_TIMESTAMP` é monotônico. O
`readback` do RT inteiro `R10G10B10A2_UINT` devolve exatamente os valores
escritos 1 / 1023 / 512 / 3.

## GLES (`giochi-opengl`)

```text
$ giochi-opengl --resumo
OpenGL ES 3.1 Mesa 26.3.3 | Mali-G52 r1 MC1 (Panfrost) | 44 PASS, 0 FAIL, 2 SKIP | ausentes: Geometry shader; Tessellation shader;
```

O `giochi-opengl` é a sonda de 46 tecnologias do GIOCHI-SYSTEM. Os 2 SKIP são
só geometry e tessellation (o hardware não os tem). O timer query
(`EXT_disjoint_timer_query`), que era SKIP no Mesa 24.0.9, passou a PASS com o
fallback de CPU do patch 0002.

## Vulkan (PanVK 1.3)

```text
$ ./vk_info_probe
  apiVersion=1.3.363 driverVersion=0x6803003 vendor=0x13b5 device=0x74021000 type=1
extensions: 160
  ...
  1.2: descriptorIndexing=1 scalarBlockLayout=1 timelineSemaphore=1 bufferDeviceAddress=1 vulkanMemoryModel=1
  EDS3: depthClamp=1 samples=1 sampleMask=1 alphaToCoverage=1 logicOp=1 colorBlendEnable=1 colorBlendEq=1 colorWriteMask=1 depthClipEnable=1 lineRaster=1 provokingVertex=1
  transformFeedback=0 geometryStreams=0
  customBorderColors=1 customBorderColorWithoutFormat=0
  1.2 samplerFilterMinmax=0 descriptorBindingPartiallyBound=1 runtimeDescriptorArray=1 descriptorBindingVariableDescriptorCount=1
  1.2 shaderBufferInt64Atomics=0 shaderSharedInt64Atomics=0 shaderFloat16=1 drawIndirectCount=0
```

Extensões relevantes presentes (160 no total): `VK_KHR_dynamic_rendering`,
`VK_KHR_dynamic_rendering_local_read`, `VK_KHR_synchronization2`,
`VK_KHR_swapchain`, `VK_KHR_maintenance5`, `VK_KHR_vertex_attribute_divisor`,
`VK_EXT_extended_dynamic_state` 1/2/3, `VK_EXT_vertex_input_dynamic_state`,
`VK_EXT_primitive_topology_list_restart`, `VK_EXT_custom_border_color`,
`VK_EXT_descriptor_indexing`, `VK_EXT_provoking_vertex`,
`VK_EXT_depth_clip_control`, `VK_EXT_depth_clip_enable`,
`VK_KHR_shader_float16_int8`, `VK_EXT_4444_formats`,
`VK_EXT_color_write_enable`, `VK_EXT_line_rasterization`,
`VK_KHR_shader_draw_parameters`, `VK_KHR_pipeline_library`,
`VK_EXT_graphics_pipeline_library`, `VK_EXT_index_type_uint8`,
`VK_KHR_index_type_uint8`, `VK_KHR_shader_integer_dot_product`.

Ausentes de propósito na v7: `VK_EXT_transform_feedback`,
`VK_EXT_sampler_filter_minmax`; e o bit `customBorderColorWithoutFormat`
é `0` (ver [`limitacoes.md`](limitacoes.md)).

### Testes funcionais Vulkan

```text
$ ./vk_v7_test
  descriptor array idx=0 via push constant: pixel=255,0,0,255 esperado=255,0,0,255 -> PASS
  descriptor array idx=1 via push constant: pixel=0,255,0,255 esperado=0,255,0,255 -> PASS
  descriptor array idx=2 via push constant: pixel=0,0,255,255 esperado=0,0,255,255 -> PASS
  descriptor array idx=3 via push constant: pixel=255,255,0,255 esperado=255,255,0,255 -> PASS
  shaderFloat16: pixel=64,128,191,255 esperado=64,128,191,255 -> PASS
RESULTADO v7 features: features=OK, 0 falha(s)

$ ./vk_di_test
descriptorIndexing=1 sampledImgUAB=1 updateUnused=1 partiallyBound=1 varCount=1
  round 0 (idx=0): pixel=255,0,0,255 esperado=255,0,0,255 -> PASS
  round 1 (idx=0): pixel=0,255,0,255 esperado=0,255,0,255 -> PASS
  round 2 (idx=1): pixel=0,0,255,255 esperado=0,0,255,255 -> PASS
RESULTADO descriptor indexing (update-after-bind + partially-bound): PASS

$ ./vk_prov_test
feat: provingVertexLast=1 extendedDynamicState3ProvokingVertexMode=1
  provoking FIRST: pixel=255,0,0,255 esperado=255,0,0,255 -> PASS
  provoking LAST: pixel=0,0,255,255 esperado=0,0,255,255 -> PASS
RESULTADO provoking vertex: PASS

$ ./vk_tri_test
WARNING: panvk is not a conformant Vulkan implementation, testing use only.
device: Mali-G52 r1 MC1 (api 1.3.363)
pixel(32,32) = 64,128,191,255 (esperado 64,128,191,255)
RESULTADO Vulkan 1.3 (dynamic rendering + sync2 + draw): PASS
```

O `vk_di_test` exercita o caminho que motivou ligar `UpdateAfterBind` e
`partiallyBound` na v7: o descriptor set é atualizado com
`vkUpdateDescriptorSets` **depois** de `vkCmdBeginCommandBuffer` (com
`descriptorBindingPartiallyBound` e array de descriptors com buracos) e o
pixel lido de volta acompanha a troca. O round 2 usa o índice 1 do array
(rounds 0/1 usam o índice 0 antes e depois da atualização).

### `vulkan-probe`

```text
$ ./vulkan-probe --enum
devices: 1
  [0] Mali-G52 r1 MC1  api=1.3.363  driver=0x6803003  type=1
      queue[0] flags=0x7 count=1
      heap[0] 983 MiB flags=0x1

$ ./vulkan-probe --clear-img
vkCmdClearColorImage: pixel[0] = 64,128,191,255  (esperado 64,128,191,255)
RESULTADO clear-img: PASS

$ ./vulkan-probe                       # render pass loadOp=CLEAR sem draw
pixel[0] = 64,128,191,255  (esperado 64,128,191,255)
RESULTADO: PASS (panvk limpou 64x64 e o valor chegou ao host)
```

Observação: o render pass `loadOp=CLEAR` **sem draw** falhava no Mesa 24.0.9
(`0,0,0,0`) e **passa** no Mesa 26.3.3. O aviso
*"WARNING: panvk is not a conformant Vulkan implementation, testing use only"*
continua sendo impresso pelo upstream — o PanVK 26.3.3 ainda não passa 100% no
Khronos CTS.

## Sistema e estabilidade

- `giochi-selftest`: **PASS 46 · WARN 3 · FAIL 0 · SKIP 1** — os 3 WARN são
  pré-existentes (bateria ausente, relógio em 2017, rede) e o SKIP é o kmscube
  (o launcher detém o DRM master). O selftest inclui o `giochi-opengl`.
- `dmesg`: nenhum `JS_FAULT` / `DATA_INVALID_FAULT` / reset do panfrost após
  todos os testes; o boot mostra `panfrost fde60000.gpu: mali-g52 id 0x7402 …
  Features: L2:0x07110206 Shader:0x00000002 Tiler:0x00000209 Mem:0x1
  MMU:0x00002823 AS:0xff JS:0x7` e `Initialized panfrost 1.2.0`.
- Build do Buildroot (`scripts/build-in-container.sh powkiddy-x55`): `rc=0`,
  gera `out/powkiddy-x55/{rootfs.ext4, Image, rk3566-powkiddy-x55.dtb, …}`.
  A suíte do repositório (`node tests/run-all.mjs`) passa com **1077 PASS,
  0 FAIL, 1 SKIP** (o SKIP é o gate de LLVM, que só vale a partir do
  Buildroot 2025.08).

## Checklist para rodar depois de qualquer mudança

1. `gl_ver_probe` → `GL_VERSION` deve começar com `3.3 (Core Profile) Mesa …`
   e `GLSL = 3.30`.
2. `gl33_test` → `RESULTADO GL 3.3 Core: PASS`.
3. `gl33_features` → `RESUMO: 0 falhas` (inclui `ARB_timer_query`).
4. `giochi-opengl --resumo` → 0 FAIL; SKIP só em geometry/tessellation.
5. `vk_info_probe` → `apiVersion=1.3.x`, `descriptorIndexing=1`,
   `descriptorBindingPartiallyBound=1`, `shaderFloat16=1`,
   `samplerFilterMinmax=0`, `transformFeedback=0`.
6. `vk_v7_test`, `vk_di_test`, `vk_prov_test`, `vk_tri_test` → todos PASS.
7. `vulkan-probe` nos 3 modos → PASS (inclui o render pass sem draw).
8. `giochi-selftest` → 0 FAIL.
9. `dmesg | grep -iE 'JS_FAULT|DATA_INVALID_FAULT|panfrost.*fault'` → vazio.
