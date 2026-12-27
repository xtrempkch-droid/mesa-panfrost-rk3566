# Patches para Mesa 26.3.3

Aplicados sobre **Mesa 26.3.3** (`mesa-26.3.3.tar.xz`, sha256
`36d5dd6f96244ceb3ab27e93cd20da63c8c57800151d032955d4d7adc81df025`),
compilados em cross-aarch64 com a toolchain do Buildroot 2025.02 do
GIOCHI-SYSTEM e validados no aparelho Powkiddy X55 (kernel 6.12.0, panfrost
UAPI 1.2.0, glibc 2.41).

O racional de cada patch está em
[`docs/arquitetura.md`](../../docs/arquitetura.md) e as medições em
[`docs/validacao.md`](../../docs/validacao.md).

## Índice

- `0001-panfrost-enable-gl33-on-bifrost-v7.patch`
  - `src/gallium/drivers/panfrost/pan_screen.c`: `is_gl3` passa a ser
    verdadeiro por padrão para `dev->arch == 7`
    (`(dev->debug & PAN_DBG_GL3) || dev->arch == 7`), expondo GL 3.2/3.3 Core
    e GLSL 3.30 sem `PAN_MESA_DEBUG=gl3`.
- `0002-panfrost-cpu-timestamp-fallback.patch`
  - O kernel 6.12 tem panfrost UAPI 1.2.0 e não fornece
    `DRM_PANFROST_PARAM_SYSTEM_TIMESTAMP_FREQUENCY`, então
    `gpu_can_query_timestamp` fica falso e o Mesa 26.3.3 não expõe
    `ARB_timer_query` — o que bloqueia `GL_VERSION_3_3` em
    `src/mesa/main/version.c`.
  - `pan_device.h`: helper `pan_has_gpu_timestamps()`.
  - `pan_screen.c`: `caps->query_time_elapsed = caps->query_timestamp =
    pan_has_gpu_timestamps(dev) || dev->arch == 7`; `panfrost_get_timestamp()`
    usa `os_time_get_nano()` quando não há timestamps de GPU do kernel.
  - `pan_context.c`: fallback de CPU para `PIPE_QUERY_TIMESTAMP`,
    `PIPE_QUERY_TIME_ELAPSED` e `PIPE_QUERY_TIMESTAMP_DISJOINT`
    (frequency = 1 GHz) quando `!pan_has_gpu_timestamps(dev)`.
- `0003-panvk-enable-v7-features.patch`
  - `panvk_physical_device.c`: `arch == 7` não exige mais
    `PAN_I_WANT_A_BROKEN_VULKAN_DRIVER` (o gate continua para v6/v11/v14).
  - `panvk_vX_physical_device.c`:
    - `VK_EXT_descriptor_indexing` + `descriptorIndexing = PAN_ARCH >= 7`;
    - `descriptorBinding*UpdateAfterBind`,
      `descriptorBindingUpdateUnusedWhilePending`,
      `descriptorBindingPartiallyBound` e os `max*UpdateAfterBind*`
      = `PAN_ARCH >= 7`;
    - `shaderFloat16 = PAN_ARCH >= 7` (FP16 suportado pelo Bifrost e testado);
    - `extendedDynamicState3ProvokingVertexMode = true` (testado FIRST/LAST);
    - bits `shader*ArrayNonUniformIndexing` passam a `PAN_ARCH >= 9` porque
      na v7 o índice não-uniforme divergente por lane colapsa para o primeiro
      lane do quad (testado: índice uniforme via push constant funciona;
      divergente por pixel não).
    - `customBorderColorWithoutFormat` e `samplerFilterMinmax` continuam fora
      da v7 (ver `docs/limitacoes.md`).
- `0004-build-without-llvm-prebuilt-libpan.patch`
  - Permite construir o Mesa 26.3.3 com `-Dllvm=disabled` (o Buildroot 2025.02
    não liga LLVM para o panfrost): usa os SPIR-V pré-compilados do libpan
    (`prebuilt/libpan_v*.spv`, copiados para
    `src/panfrost/libpan/prebuilt/`) em vez de chamar `mesa_clc` (que exige
    Clang/LLVM no host). `vtn_bindgen2` continua sendo gerado quando há
    panfrost; `panfrost_compile` idem.
  - Se os `.cl` do libpan mudarem, regere os `.spv` com
    `scripts/regen-libpan-spv.sh`.

## Resultado validado no X55 (sem variáveis de ambiente)

- Desktop GL: `3.3 (Core Profile) Mesa 26.3.3 | Mali-G52 r1 MC1 (Panfrost)`,
  GLSL 3.30, 184 extensões; todas as 16 extensões obrigatórias de 3.2/3.3
  presentes.
- GLES (`giochi-opengl --resumo`): `OpenGL ES 3.1 Mesa 26.3.3 | 44 PASS,
  0 FAIL, 2 SKIP` (SKIP = geometry shader e tessellation shader).
- Testes funcionais GL 3.3 (`gl33_features`): `ARB_shader_bit_encoding`,
  `ARB_vertex_type_2_10_10_10_rev`, `ARB_draw_elements_base_vertex`,
  `gl_ClipDistance`, `ARB_depth_clamp`, `ARB_texture_rgb10_a2ui` (RT inteiro
  R10G10A2UI lido de volta 1/1023/512/3) e `ARB_timer_query`
  (`GL_TIME_ELAPSED` ~221 µs, `GL_TIMESTAMP` monotônico) — 0 falhas.
- Vulkan (PanVK 26.3.3): `apiVersion=1.3.363`, 160 extensões;
  `descriptorIndexing=1`, `runtimeDescriptorArray=1`,
  `descriptorBindingVariableDescriptorCount=1`,
  `descriptorBindingPartiallyBound=1`, `descriptorBindingUpdateUnusedWhilePending=1`,
  `shaderFloat16=1`; `vk_v7_test`, `vk_di_test`, `vk_prov_test`,
  `vk_tri_test` e `vulkan-probe` (`--enum`, `--clear-img`, render pass
  `loadOp=CLEAR`) PASS.
- `giochi-selftest`: 46 PASS, 0 FAIL, 3 WARN pré-existentes
  (rede/bateria/relógio), 1 SKIP (kmscube porque o launcher detém o DRM
  master).
- `dmesg`: sem `JS_FAULT`/`DATA_INVALID_FAULT` do panfrost após os testes.
