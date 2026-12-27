# Sondas de validação

Programas mínimos em C, sem dependência além de `<EGL/egl.h>`/`<vulkan/vulkan.h>`,
para provar no aparelho que o driver faz o que anuncia (shader + draw + leitura
de volta). Todos offscreen (EGL surfaceless/PBuffer, render passes sem surface),
então rodam com o launcher no ar (não pedem DRM master).

| Arquivo | O que testa | Sucesso |
| --- | --- | --- |
| `gl_ver_probe.c` | pede contexto GL 3.2 Core via EGL, imprime `GL_VERSION`, GLSL e conta extensões; confere as 16 extensões obrigatórias de 3.2/3.3 | `GL_VERSION = 3.3 (Core Profile) Mesa 26.3.3`, `extensoes=184`, `16/16` |
| `gl33_test.c` | desenha triângulo/quad em FBO RGBA8 no contexto Core, lê o pixel de volta | `RESULTADO GL 3.3 Core: PASS` |
| `gl33_features.c` | `ARB_shader_bit_encoding`, `ARB_vertex_type_2_10_10_10_rev`, `ARB_draw_elements_base_vertex`, `gl_ClipDistance`, `ARB_depth_clamp`, `ARB_texture_rgb10_a2ui` (RT inteiro) e `ARB_timer_query` | `RESUMO: 0 falhas` |
| `vk_info_probe.c` | imprime `apiVersion`, extensões e as features relevantes (`descriptorIndexing`, `partiallyBound`, `UpdateAfterBind`, `shaderFloat16`, `samplerFilterMinmax`, `transformFeedback`, `customBorderColorWithoutFormat`, `provokingVertex`…) | informativo (comparar com `docs/validacao.md`) |
| `vk_v7_test.c` | array de descriptors runtime indexado por push constant (índices 0..3) e `shaderFloat16`, lendo pixel de volta | `RESULTADO v7 features: features=OK, 0 falha(s)` |
| `vk_di_test.c` | `descriptorBindingUpdateAfterBind` + `partiallyBound`: `vkUpdateDescriptorSets` depois de `vkCmdBeginCommandBuffer`, array com buraco | `RESULTADO descriptor indexing (update-after-bind + partially-bound): PASS` |
| `vk_prov_test.c` | `vkCmdSetProvokingVertexModeEXT` `FIRST` e `LAST` via `VK_EXT_extended_dynamic_state3` | `RESULTADO provoking vertex: PASS` |
| `vk_tri_test.c` | pipeline gráfico Vulkan 1.3 com `VK_KHR_dynamic_rendering` + `VK_KHR_synchronization2` e draw | `RESULTADO Vulkan 1.3 (dynamic rendering + sync2 + draw): PASS` |

Os headers `*_shaders*.h` / `tri_sv.h` são os shaders (SPIR-V em arrays C)
usados pelas sondas Vulkan; `di_shaders.h`, `prov_shaders.h`, `v7_shaders_pc.h`
e `tri_sv.h` são incluídos com caminho relativo pelo `.c` correspondente.

## Compilar

Com o toolchain cruzado do Buildroot (sysroot do aparelho com EGL/GLES/Vulkan):

```bash
WORK=$HOME/.cache/giochi-system/work/powkiddy-x55/build
CC=$WORK/host/bin/aarch64-buildroot-linux-gnu-gcc

for t in gl_ver_probe gl33_test gl33_features; do
    $CC -O2 -o "$t" "$t.c" -lEGL -lGLESv2
done
for t in vk_info_probe vk_v7_test vk_di_test vk_prov_test vk_tri_test; do
    $CC -O2 -o "$t" "$t.c" -lvulkan
done
```

O `vulkan-probe` (enumeração/clear/render pass) está no GIOCHI-SYSTEM em
`scripts/vulkan-probe.c` + `scripts/vulkan-probe.sh`.

## Rodar no aparelho

```bash
scp gl_ver_probe gl33_test gl33_features \
    vk_info_probe vk_v7_test vk_di_test vk_prov_test vk_tri_test \
    root@<ip>:/tmp/tools/
ssh root@<ip> 'cd /tmp/tools && for t in gl_ver_probe gl33_test gl33_features \
    vk_info_probe vk_v7_test vk_di_test vk_prov_test vk_tri_test; do \
    echo "== $t"; ./$t; done'
```

Os resultados esperados no X55 (Mesa 26.3.3, Mali-G52, Bifrost v7) e o
checklist completo estão em [`../docs/validacao.md`](../docs/validacao.md).
