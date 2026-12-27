# Roadmaps Panfrost (OpenGL 3.3+) e PanVK (Vulkan) — Mali-G52 / Bifrost v7 (RK3566)

## 0. Base de verificação, versões e avisos importantes

- Todo o conteúdo abaixo foi conferido contra a árvore oficial do Mesa **main** (commit `0db4b3b3d66574bfe6e977f440b9d7c4c84e541e`, 2026-12-22) e contra os layouts de **Mesa 25.0.0** e **24.0.0** (quando a estrutura de arquivos mudou).
- **Mapa de layouts** (o seu fork pode estar em qualquer um dos dois):
  - Mesa ≤ 25.x: `panvk_physical_device.c` (`get_device_extensions`, `get_features`, `get_vk_version`, `get_device_properties`), `panvk_vX_cmd_draw.c`, `panvk_vX_descriptor_set.c`; em Mesa 24.0 o `pan_screen.c` usa `panfrost_get_param`/`panfrost_get_shader_param` com `PIPE_CAP_*`.
  - Mesa 26.x/main: `panvk_vX_physical_device.c` (`panvk_per_arch(get_physical_device_extensions)`, `panvk_per_arch(get_physical_device_features)`, `get_api_version`, `panvk_per_arch(get_physical_device_properties)`), `panvk_vX_cmd_draw.c`, `panvk_vX_descriptor_set.c`; `pan_screen.c` usa `struct pipe_caps`/`struct pipe_shader_caps` (`caps->glsl_feature_level`, `caps->query_timestamp`, etc.).
  - `src/poly/` (pipeline de geometria/tesselação por compute) **só existe a partir do Mesa 26.x/main**. Em Mesa 25.x ou anterior, ou se faz backport do `src/poly` + `poly/cl` + NIR intrinsics correspondentes, ou se implementa uma versão reduzida (ver Fase A3).
- **O Panfrost já tem um modo OpenGL 3.3 experimental**: em `src/gallium/drivers/panfrost/pan_screen.c` existe `PAN_DBG_GL3` (`PAN_MESA_DEBUG=gl3`, descrição "Enable experimental GL 3.x implementation, up to 3.3"). Ele muda `caps->glsl_feature_level` (e `glsl_feature_level_compatibility`) de `140` para `330`. O bloqueio padrão de 3.1 **não é uma extensão faltando**, é uma decisão de maturidade do upstream (`bool is_gl3 = dev->debug & PAN_DBG_GL3`). O trabalho do fork é: (1) tornar 3.3 default para `arch == 7` (e corrigir o que falhar); (2) fechar caps dependentes de kernel (`ARB_timer_query`) e formatos; (3) implementar Geometry Shaders de verdade (A3), porque GL 3.2 expõe GS e o Panfrost não preenche `pipe->create_gs_state`/`bind_gs_state`; (4) validar.
- **Geometry shaders em Mesa moderna**: `GL_ARB_geometry_shader4` **não existe mais** em `src/mesa/main/extensions_table.h` (não há string de extensão). GS no desktop é core a partir de `ctx->Version >= 32` (`_mesa_has_geometry_shaders()` em `src/mesa/main/context.h`); no ES aparece via `OES_geometry_shader`, habilitada em `st_extensions.c` somente se `(GLSLVersion >= 400 || ESSLVersion >= 310)` **e** `shader_caps[MESA_SHADER_GEOMETRY].max_instructions > 0` **e** `MaxGeometryShaderInvocations >= 32`. O `version.c` do Mesa **não** exige GS para calcular `ver_3_2` (relaxação histórica); por isso o `PAN_MESA_DEBUG=gl3` já anuncia 3.3 sem GS — mas qualquer app que compile um GS chama `pipe->create_gs_state` (ponteiro NULL no Panfrost) ou falha no backend Bifrost, que não tem estágio GS.
- **`MALI_JOB_TYPE_GEOMETRY` existe no ABI de jobs** (`src/panfrost/lib/pan_jc.h`, comentado como "unimplemented"), mas **não deve ser usado**: a Bifrost não tem GS de hardware; o caminho é compute (como o XFB do Panfrost já faz).
- **Não existe passe NIR genérico `nir_lower_geometry_shader`**. O que existe na árvore: `nir_lower_clip_vs/gs/fs/disable` (`src/compiler/nir/nir_lower_clip.c`), `nir_lower_xfb_to_stores` (`nir_lower_xfb_to_stores.c`), `nir_lower_gs_intrinsics` (`nir_lower_gs_intrinsics.c`, contador de vértices, uso de drivers com GS de software), `nir_lower_io_to_scalar`, `nir_lower_non_uniform_access`, `nir_gs_count_vertices_and_primitives`, e o pipeline novo `src/poly/nir/poly_nir_lower_gs.c` (ver A3).
- **Indirect draw na Bifrost v7 (JM)**: `PAN_GPU_SUPPORTS_DRAW_INDIRECT` é `(PAN_ARCH >= 10)` (`pan_cmdstream.h`); no v7 `panfrost_draw_indirect()` cai em `util_draw_indirect()` (leitura da estrutura na CPU) e `pan_jm.c:jm_launch_draw_indirect()` é `UNREACHABLE("draw indirect not implemented for jm")`. Isso é decisivo para A3 e B2/B3: **não conte com indirect draw de hardware no v7**; compute indirect dispatch (`PAN_GPU_SUPPORTS_DISPATCH_INDIRECT (PAN_ARCH >= 6)`) existe e é usado por `jm_launch_grid`.
- **Fonte de verdade dos símbolos**: os nomes abaixo são reais da árvore; ao colar seus arquivos, ajuste apenas assinaturas/versão (algumas funções mudaram de arquivo entre 24.x e 26.x).

---

## Tabela Resumo Comparativa (Complexidade × Impacto)

| # | Item | Roadmap/Fase | Arquivos principais | Complexidade | Impacto jogos/emuladores | Observação |
|---|------|--------------|---------------------|--------------|--------------------------|------------|
| 1 | Tornar GLSL 330/GL 3.3 default em `arch==7` | A1 | `pan_screen.c` (`PAN_DBG_GL3`, `glsl_feature_level`), `version.c`, `st_extensions.c` | Baixa | Alto | Upstream já tem `PAN_MESA_DEBUG=gl3`; é decisão de maturidade, não HW |
| 2 | `ARB_shader_bit_encoding` | A2 | `st_extensions.c`, backend Bifrost | Baixa | Médio | Já habilitada por `GLSLVersion >= 130`; validar bitcast no BiIR |
| 3 | `ARB_texture_rgb10_a2ui` | A2 | `pan_format.c`, `pan_screen.c`, `pan_blend_cso.c` | Baixa/Média | Médio | `R10G10B10A2_UINT` já existe em `pan_format.c`; validar RT inteiro |
| 4 | `ARB_vertex_type_2_10_10_10_rev` | A2 | `pan_format.c`, `pan_cmdstream.c` (`panfrost_emit_vertex_data`) | Baixa/Média | Médio | Formatos `R10G10B10A2_*` no vertex fetch |
| 5 | `ARB_timer_query` | A2 | `pan_screen.c`, `pan_context.c`, `pan_jm.c` (`jm_emit_write_timestamp`) | Média | Médio | Depende de `gpu_can_query_timestamp`/`timestamp_frequency` do kernel; em 24.x `PIPE_CAP_QUERY_TIMESTAMP` era `is_gl3` e `QUERY_TIME_ELAPSED` faltava |
| 6 | `ARB_seamless_cube_map` | A2 | `pan_screen.c`, `pan_cmdstream.c:235` (`cfg.seamless_cube_map`) | Baixa | Baixo/Médio | Já exposto; validar samplers |
| 7 | `ARB_depth_clamp` | A2 | `pan_cmdstream.c:897-899`, `pan_jm.c:737-738` | Baixa | Médio | `depth_clip_disable=true`; validar near/far |
| 8 | `ARB_draw_elements_base_vertex` | A2 | `extensions.c` (default), `pan_nir_lower_sysvals.c`, `pan_cmdstream.c:1422` | Baixa | Alto | Já habilitada por default; validar com IDVS/index bias |
| 9 | `gl_ClipDistance` / user clip planes | A2 | `st_atom_shader.c:361`, `st_program.c:748-775`, `pan_shader.c:152-153`, `pan_nir_collect_varyings.c:147` | Baixa/Média | Médio | `clip_planes=0` + `nir_lower_clip_vs/fs`; validar clip distances |
| 10 | Geometry Shaders (GS→compute) | A3 | `src/poly/nir/*`, `pan_shader.c`, `pan_cmdstream.c`, `pan_jm.c`, `pan_job.c`, `pan_screen.c` | Alta | Alto | Maior item do Roadmap A; `src/poly` (Mesa 26.x) já faz o lowering no PanVK CSF; falta o draw path Gallium no v7 |
| 11 | Pipeline de validação GL | A4 | build + `PAN_MESA_DEBUG`, `BIFROST_MESA_DEBUG`, piglit/dEQP | Baixa | Alto | Sem isso, cada fase vira tentativa e erro |
| 12 | API Vulkan 1.1/1.2/1.3 e relaxar gates `PAN_ARCH` no v7 | B1 | `panvk_vX_physical_device.c` (ou `panvk_physical_device.c` 25.x) | Média | Alto | Main já retorna 1.3 no v7; 25.x retorna 1.0 |
| 13 | `VK_EXT_extended_dynamic_state` 1/2/3 | B2 | `panvk_vX_physical_device.c`, `panvk_vX_cmd_draw.c`, `panvk_cmd_draw.h` | Média (backport do main) | Alto | Main já habilita quase tudo no v7; 25.x não tem a extensão |
| 14 | `VK_EXT_vertex_input_dynamic_state` | B2 | `panvk_vX_cmd_draw.c` (`CmdBindVertexBuffers2`), `jm/panvk_vX_cmd_draw.c` (`panvk_draw_emit_attrib`) | Média | Alto | `vk_vertex_input_state` já alimenta o emit de atributos no JM |
| 15 | `VK_EXT_primitive_topology_list_restart` | B2 | `panvk_vX_physical_device.c`, `panvk_vX_cmd_draw.c`, `pan_jm.c` | Baixa | Médio | Main já `true`; depende de `primitive_restart` |
| 16 | `VK_EXT_transform_feedback` | B2 | `panvk_vX_physical_device.c`, `panvk_vX_cmd_draw.c`, `src/poly/nir/poly_nir_lower_gs.c` (xfb), `libpan` | Alta | Alto | Main só anuncia `geometryShader` via drirc `panvk_enable_gs_xfb`; extensão XFB não está na tabela |
| 17 | `VK_EXT_custom_border_color` (without format) | B2 | `panvk_vX_sampler.c` (`panvk_afbc_reswizzle_border_color`), `panvk_vX_image_view.c`, `panvk_vX_physical_device.c` | Média | Médio | `customBorderColors=true`; `customBorderColorWithoutFormat=false` no v7 por causa do AFBC BGR |
| 18 | `VK_EXT_sampler_filter_minmax` | B2 | `panvk_vX_sampler.c`, `v7.xml` vs `v10.xml`, NIR lowering | Alta | Baixo/Médio | Descritor de sampler v7 não tem `Reduction mode` (só v10.xml); exigiria emular min/max em NIR |
| 19 | `VK_EXT_descriptor_indexing` (parcial) | B3 | `panvk_vX_descriptor_set.c`, `panvk_vX_cmd_desc_state.c`, `panvk_vX_shader.c` (`panvk_lower_non_uniform`), `panvk_descriptor_set_layout.h` | Alta | Alto | Gate `PAN_ARCH >= 9` por limites de software; non-uniform já implementado |
| 20 | Formatos comprimidos/profundidade e quirks v7 | B3 | `panvk_image.c`, `panvk_vX_image_view.c`, `panvk_vX_sampler.c`, `pan_format.c`, `pan_resource.c:567` | Média | Médio | AFBC mutável/BGR/Z32/S8 no v7; reswizzle de borda |
| 21 | `VK_KHR_dynamic_rendering` / `synchronization2` / API 1.3 | B3 | `panvk_vX_physical_device.c`, `panvk_vX_cmd_buffer.c`, `panvk_cmd_draw.h`, `panvk_queue.h` | Baixa/Média | Médio/Alto | Já `true` em main e 25.0; promover `apiVersion` e validar sync |
| 22 | Pipeline de validação Vulkan | B4 | `VK_ICD_FILENAMES`, validation layer, `vulkaninfo`, dEQP-VK, dmesg | Baixa | Alto | Idem A4 para VK |

---

# ROADMAP A — OpenGL 3.3+ Core no Panfrost (Bifrost v7)

## Fase A1 — Auditoria de Capabilities (`PIPE_CAP` / `nir_shader_compiler_options`)

### A1.1 Arquivos exatos a analisar/modificar

- `src/mesa/main/version.c` — função `_mesa_compute_version()`; variáveis `ver_3_1`, `ver_3_2`, `ver_3_3` (lista completa de extensões e versão GLSL exigidas).
- `src/mesa/state_tracker/st_extensions.c` — `st_init_extensions()`:
  - tabela `EXT_CAP(ext, cap)` (mapeia caps para extensões);
  - `rendertarget_mapping[]` e `vertex_mapping[]` (extensões derivadas de formatos do `pipe_screen`);
  - `MaxDualSourceDrawBuffers`, `MaxClipPlanes`, `MaxGeometryOutputVertices`, `MaxGeometryTotalOutputComponents`, `MaxGeometryShaderInvocations`, `MaxTessPatchComponents`;
  - gates de `OES_geometry_shader` e `ARB_tessellation_shader` (ver A1.4);
  - `consts->GLSLVersion = screen->caps.glsl_feature_level` (main) / `screen->get_param(screen, PIPE_CAP_GLSL_FEATURE_LEVEL)` (≤24.x).
- `src/mesa/main/extensions.c` — `_mesa_init_extensions()`: extensões ligadas por default (`ARB_draw_elements_base_vertex`, `ARB_explicit_attrib_location`, `ARB_fragment_coord_conventions`, `ARB_sync`, `EXT_provoking_vertex`, etc.).
- `src/gallium/drivers/panfrost/pan_screen.c`:
  - main/25.x: `panfrost_init_shader_caps()`, `panfrost_init_compute_caps()`, `panfrost_init_screen_caps()`, `panfrost_is_format_supported()`, `panfrost_get_param()` (ainda existe para parâmetros não migrados);
  - ≤24.x: `panfrost_get_param()`, `panfrost_get_shader_param()`;
  - flag `PAN_DBG_GL3` / opt `gl3` e `is_gl3` (linhas ~50 e ~681 no main);
  - `caps->glsl_feature_level` / `caps->glsl_feature_level_compatibility = is_gl3 ? 330 : 140`;
  - `caps->essl_feature_level = dev->arch >= 6 ? 320 : 310`;
  - `caps->clip_planes = 0`; `caps->max_render_targets = pan_get_max_cbufs(...)`; `caps->texture_multisample = true`; `caps->texture_swizzle = true`; `caps->seamless_cube_map = true`; `caps->depth_clip_disable = true`; `caps->vertex_element_instance_divisor = true`; `caps->stream_output_*`; `caps->query_timestamp`/`query_time_elapsed`; `caps->max_dual_source_render_targets = 1`; `caps->texture_query_lod = dev->arch >= 9` (não exigido por 3.3).
- `src/panfrost/compiler/pan_compiler.c` — `pan_get_nir_shader_compiler_options(arch, stage, merge_wg)` retorna `&bifrost_nir_options_v6` para `arch == 6/7` (definido em `bifrost_compile.h` via `DEFINE_OPTIONS(bifrost_nir_options_v6, 6, false)`); `pan_preprocess_nir()` (chama `bifrost_preprocess_nir` + `nir_lower_tex`); `pan_postprocess_nir()`.
- `src/panfrost/compiler/bifrost/bifrost_compile.h` (ou `src/panfrost/compiler/bifrost_compile.h` em árvores antigas) — `DEFINE_OPTIONS(bifrost_nir_options_v6, 6, false)`; `bifrost_compile_shader_nir`.
- `src/gallium/drivers/panfrost/pan_shader.c` — `panfrost_shader_compile()`, `panfrost_create_shader_state()`, `panfrost_shader_context_init()` (não registra `create_gs_state`/`bind_gs_state`), `panfrost_build_vs_key()`/`panfrost_build_fs_key()`/`panfrost_build_key()`.

### A1.2 Requisitos obrigatórios de GL 3.2 (segundo `version.c` + como `st_extensions.c`/Panfrost satisfazem)

`ver_3_2 = ver_3_1 && GLSLVersion >= 150 && ARB_depth_clamp && ARB_draw_elements_base_vertex && ARB_fragment_coord_conventions && EXT_provoking_vertex && ARB_seamless_cube_map && ARB_sync && ARB_texture_multisample && EXT_vertex_array_bgra`.

| Requisito GL 3.2 | Origem no Mesa/Panfrost (main) | Estado no v7 | Ação |
|---|---|---|---|
| GLSL 150 | `pan_screen.c`: `glsl_feature_level = is_gl3 ? 330 : 140`; `st_extensions.c` usa esse valor | **Bloqueado por default** (140). Com `PAN_MESA_DEBUG=gl3` → 330 | Tornar `glsl_feature_level >= 150` (idealmente 330) default para `arch==7` ou via driconf; validar piglit/dEQP |
| `ARB_depth_clamp` | `EXT_CAP(ARB_depth_clamp, depth_clip_disable)`; `caps->depth_clip_disable = true` em `pan_screen.c`; `pan_cmdstream.c` `panfrost_emit_rasterizer()` (`depth_cull_enable`, `depth_clamp_mode`); `pan_jm.c` `low_depth_cull`/`high_depth_cull` | OK (cap true) | Validar `spec@arb_depth_clamp` e `depth_clip_near==depth_clip_far` (assert em `pan_cmdstream.c:897`) |
| `ARB_draw_elements_base_vertex` | Default `true` em `_mesa_init_extensions()`; `pan_nir_lower_sysvals.c` trata `nir_intrinsic_load_base_vertex`; `pan_cmdstream.c:1422` (`uniforms[i].u[1] = batch->ctx->base_vertex`); `pan_jm.c:749-757` (`cfg.base_vertex_offset`) | OK | Validar com index bias e IDVS; conferir `ctx->base_vertex` em `panfrost_single_draw_direct` |
| `ARB_fragment_coord_conventions` | Default `true` em `extensions.c`; `caps->fs_coord_*` em `pan_screen.c` (pixel center inteiro no Bifrost) | OK | Validar `spec@arb_fragment_coord_conventions` |
| `EXT_provoking_vertex` | Default `true`; `first_provoking_vertex` em `pan_cmdstream.c:3568-3573` e `pan_jm.c:679-717` (`PRIMITIVE.first_provoking_vertex`) | OK | Validar `spec@ext_provoking_vertex` |
| `ARB_seamless_cube_map` | `EXT_CAP(..., seamless_cube_map)`; `caps->seamless_cube_map = true`; `pan_cmdstream.c:235` `cfg.seamless_cube_map = cso->seamless_cube_map` | OK | Validar `spec@arb_seamless_cube_map` |
| `ARB_sync` | Default `true` em `extensions.c`; fences em `pan_fence.c`/`pan_screen.c` (`native_fence_fd`) | OK | Validar `glx_arb_sync_control`? não; `spec@arb_sync` |
| `ARB_texture_multisample` | `EXT_CAP(..., texture_multisample)`; `caps->texture_multisample = true`; `panfrost_is_format_supported`/`get_max_msaa` | OK com 4x; `sample_count == 2` é rejeitado em `arch < 12` | Validar FBO MSAA 4x em RT/depth; dEQP-GLES3 MSAA |
| `EXT_vertex_array_bgra` | Formatos `B8G8R8A8_UNORM` como vertex buffer em `pan_format.c` + `panfrost_is_format_supported` (flag V) | Verificar bind `PIPE_BIND_VERTEX_BUFFER` no seu tree | Testar `GL_BGRA` em `glVertexAttribPointer`; adicionar flag V se faltar |

### A1.3 Requisitos obrigatórios de GL 3.3

`ver_3_3 = ver_3_2 && GLSLVersion >= 330 && ARB_blend_func_extended && ARB_explicit_attrib_location && ARB_instanced_arrays && ARB_shader_bit_encoding && ARB_texture_rgb10_a2ui && ARB_timer_query && ARB_vertex_type_2_10_10_10_rev && EXT_texture_swizzle`.

| Requisito GL 3.3 | Origem no Mesa/Panfrost (main) | Estado no v7 | Ação |
|---|---|---|---|
| GLSL 330 | `is_gl3 ? 330 : 140` | Bloqueado por default; OK com `gl3` | Default para `arch==7` + validação |
| `ARB_blend_func_extended` | `st_extensions.c`: `MaxDualSourceDrawBuffers` derivado de `screen->caps.max_dual_source_render_targets`; Panfrost = 1; backend Bifrost trata `dual_source_blend_index` (`bifrost_compile.c:819`); `pan_blend.c` tem dual source | OK em cap; validar blend shader/`pan_blend_cso.c` | Testar `glBindFragDataLocationIndexed` + blend shader dual source (v7 não usa blend shader? validar ambos os caminhos) |
| `ARB_explicit_attrib_location` | Default `true` em `extensions.c` | OK | Validar |
| `ARB_instanced_arrays` | `EXT_CAP(ARB_instanced_arrays, vertex_element_instance_divisor)`; `caps->vertex_element_instance_divisor = true` | OK | Validar divisor e base instance |
| `ARB_shader_bit_encoding` | `st_extensions.c:1323` liga com `GLSLVersion >= 130` e `NativeIntegers` | OK (auto) | Validar bitcast no backend Bifrost (A2) |
| `ARB_texture_rgb10_a2ui` | `rendertarget_mapping[]` em `st_extensions.c:793` exige `PIPE_FORMAT_R10G10B10A2_UINT` ou `B10G10R10A2_UINT` como RT; `pan_format.c` tem `FMT(R10G10B10A2_UINT, RGB10_A2UI, RGBA, L, VTR_IB)` (main) / `VTR_` (25.0) | OK se `panfrost_is_format_supported` reportar RT e `pan_blend_cso.c` não bloquear integer RT | Validar RT integer (sem blend); A2 |
| `ARB_timer_query` | `EXT_CAP(ARB_timer_query, query_timestamp)`; main: `caps->query_timestamp = caps->query_time_elapsed = gpu_can_query_timestamp && timestamp_frequency != 0`; 24.x: `PIPE_CAP_QUERY_TIMESTAMP = is_gl3`, `PIPE_CAP_QUERY_TIME_ELAPSED` default 0 | **Depende do kernel** (`gpu_can_query_timestamp`/`timestamp_frequency` em `pan_kmod_dev_props`) e de `PIPE_CAP_QUERY_TIME_ELAPSED` | Garantir ambos os caps (main já faz); se o kernel não der timestamp, expor `ARB_timer_query` exige fallback (timestamp sintético/CPU + fence) — decidir e documentar |
| `ARB_vertex_type_2_10_10_10_rev` | `vertex_mapping[]` em `st_extensions.c:1034` exige formatos `R10G10B10A2_*` (UNORM/SNORM/USCALED/SSCALED) e `B10G10R10A2_*` como vertex buffer; `pan_format.c` tem `R10G10B10A2_UNORM/SNORM/UINT` | OK se o bind V estiver presente e `pan_cmdstream.c` (`panfrost_emit_vertex_data`) converter | Validar formatos packed/scaled no vertex fetch; A2 |
| `EXT_texture_swizzle` | `EXT_CAP(EXT_texture_swizzle, texture_swizzle)`; `caps->texture_swizzle = true` | OK | Validar |

### A1.4 O que realmente bloqueia 3.1 → 3.2 → 3.3 (conclusão da auditoria)

1. **Bloqueio principal (3.1→3.2/3.3)**: `caps->glsl_feature_level = is_gl3 ? 330 : 140` em `pan_screen.c`. O default 140 fixa o teto em GL 3.1; `PAN_MESA_DEBUG=gl3` já libera 330 (e, portanto, 3.2 e 3.3 se as extensões derivadas passarem). **Não existe bloqueio de hardware para a string de versão 3.3.**
2. **Bloqueios de extensão (auditar no seu tree)**:
   - `ARB_timer_query`: no Mesa 24.x `PIPE_CAP_QUERY_TIMESTAMP` era `is_gl3`, mas `PIPE_CAP_QUERY_TIME_ELAPSED` não era exposto; no 25.x/main ambos vêm de `gpu_can_query_timestamp && timestamp_frequency != 0`. Verifique `pan_kmod_dev_props` no seu kernel/RK3566; se for 0, `ARB_timer_query` não sai sem emulação.
   - `ARB_texture_rgb10_a2ui`/`ARB_vertex_type_2_10_10_10_rev`: dependem de `pan_format.c` + `panfrost_is_format_supported` (flags V/R) + `pan_blend_cso.c`; se o seu tree não tiver `R10G10B10A2_UINT` com `R` ou os `*_SCALED` no vertex fetch, adicione (A2).
   - `ARB_texture_multisample`/`EXT_vertex_array_bgra`: conferir flags de formato e MSAA 4x.
3. **Bloqueio estrutural para apps 3.2/3.3**: **Geometry Shaders**. O `version.c` não exige GS, mas:
   - `panfrost_init_shader_caps()` itera `i <= MESA_SHADER_COMPUTE` com `switch` que só aceita VERTEX/FRAGMENT/COMPUTE e faz `default: continue`; `shader_caps[MESA_SHADER_GEOMETRY].max_instructions == 0`, `caps->max_geometry_output_vertices == 0`, `caps->max_geometry_total_output_components == 0` (embora `u_init_pipe_screen_caps` default `max_gs_invocations = 32`);
   - `panfrost_shader_context_init()` em `pan_shader.c` **não** registra `create_gs_state`/`bind_gs_state`; `st_program.c:574-575` chama `pipe->create_gs_state(pipe, state)` quando um GS é compilado;
   - `st_extensions.c` só liga `OES_geometry_shader` com `(GLSLVersion >= 400 || ESSLVersion >= 310)`, `shader_caps[GEOMETRY].max_instructions > 0` e `MaxGeometryShaderInvocations >= 32`; para GL 3.2 desktop o gate é `ctx->Version >= 32` via `_mesa_has_geometry_shaders()`.
   - `bifrost_compile`/NIR: o backend Bifrost não implementa estágio GS; `nir_lower_gs_intrinsics`/`emit_vertex` não têm lowering no backend. Solução: A3.
4. **Tesselação**: `ARB_tessellation_shader` exige `shader_caps[MESA_SHADER_TESS_CTRL].max_instructions > 0`; Panfrost não expõe. Não é necessário para 3.3 (fica para 4.0+); `PIPE_CAP_MAX_SHADER_PATCH_VARYINGS`/`max_shader_patch_varyings` permanece 0.
5. **`nir_shader_compiler_options`**: `pan_get_nir_shader_compiler_options` retorna `bifrost_nir_options_v6` para v7; não há opção de GS a habilitar — o lowering de GS deve ocorrer antes do backend (A3). Para A2, as opções já existentes (`lower_int64`, `lower_bit_size`, `lower_uniforms_to_ubo`, `scalarize_ddx`, etc.) não precisam mudar.

> Em resumo: **A1 é uma auditoria de confirmação**. Rode `PAN_MESA_DEBUG=gl3 glxinfo -B` e `glxinfo | grep -i "OpenGL version\|shading language\|extensions"`; compare com as duas tabelas; o que falhar será um dos itens de A2/A3.

---

## Fase A2 — Recursos "Low-Hanging Fruit"

Regra geral: para cada extensão, confirme com `glxinfo | grep -i <ext>` sob `PAN_MESA_DEBUG=gl3`; se já estiver exposta, o trabalho é **teste de conformidade** + correção de bug, não exposição.

### `ARB_shader_bit_encoding`
- **Arquivos**: `src/mesa/state_tracker/st_extensions.c` (linha ~1323, auto-liga com `GLSLVersion >= 130`), `src/panfrost/compiler/bifrost/bifrost_compile.c` (tratamento de `nir_op_bitcast`, `f2i`/`i2f`), `src/panfrost/compiler/bifrost/bifrost_nir.c` (preprocess).
- **Bloqueio**: nenhum de exposição; Bifrost é tipado (int/float em registradores 32-bit), `floatBitsToInt/intBitsToFloat` são bitcast (não conversão numérica), suportados por aliasing de registrador/MOV.
- **Solução**: manter auto-ligação; auditar que `nir_op_bitcast` não cai em caminho de conversão `F2I`/`I2F` e que constant folding preserva NaN/Inf. Se `nir_lower_bit_size`/`nir_lower_int64` alterarem bitcasts, garantir que `bir` mantenha a interpretação de tipo.
- **Riscos/validação**: risco baixo (semântica NaN/Inf). Testar `spec@arb_shader_bit_encoding` (piglit) e shaders GLSL 1.30/1.50 com `floatBitsToInt`, `intBitsToFloat`, `uintBitsToFloat`; inspecionar NIR/BiIR com `BIFROST_MESA_DEBUG=shaders,verbose`; `MESA_DEBUG=1` para erros GL; `dmesg` para falhas (não deve haver).

### `ARB_texture_rgb10_a2ui`
- **Arquivos**: `src/panfrost/lib/pan_format.c` (`FMT(R10G10B10A2_UINT, RGB10_A2UI, RGBA, L, VTR_IB)` no main; `VTR_` em 25.0), `src/gallium/drivers/panfrost/pan_screen.c` (`panfrost_is_format_supported`, `caps->max_render_targets`), `src/gallium/drivers/panfrost/pan_blend_cso.c`/`pan_blend.c` (blend em RT inteiro deve ser desabilitado/ignorado), `src/mesa/state_tracker/st_extensions.c` (`rendertarget_mapping[]`), `src/gallium/drivers/panfrost/pan_cmdstream.c` (descrição de RT/surface, leitura `usampler2D`).
- **Bloqueio**: o formato já existe com flags `VTR` (vertex/texture/render target) no `pan_format.c` main; o gate de `st_extensions.c` exige que `is_format_supported(R10G10B10A2_UINT, PIPE_BIND_RENDER_TARGET)` seja true. Em árvores antigas o bind `R` pode faltar; `pan_blend_cso.c` pode tentar blend shader em RT inteiro.
- **Solução**: garantir a flag `R` em `pan_format.c` para `R10G10B10A2_UINT` (e `B10G10R10A2_UINT` se existir); em `panfrost_create_blend_state`/`pan_blend_cso.c`, pular blend para formatos inteiros quando `util_format_is_pure_integer()`; não é necessário lowering NIR (o fetch `usampler2D`/`uvec4` é suportado pelo descritor de textura Bifrost; `ensure` de `nir_lower_...` não se aplica).
- **Riscos/validação**: conteúdo de RT inteiro sem blend; risco de corrupção se blend shader for gerado para formato inteiro; validar com `fbo` integer em piglit/dEQP (`dEQP-GLES3.functional.fbo.color.*` / `texture.integer`), `glClearBufferuiv`, `glBlitFramebuffer`; `PAN_MESA_DEBUG=perf` para avisos.

### `ARB_vertex_type_2_10_10_10_rev`
- **Arquivos**: `src/panfrost/lib/pan_format.c` (`R10G10B10A2_UNORM/SNORM/UINT`, `R10G10B10A2_USCALED/SSCALED` mapeados para `RGB10_A2_*`), `src/gallium/drivers/panfrost/pan_cmdstream.c` (`panfrost_emit_vertex_data`, `panfrost_emit_vertex_buffers`; conversão `GENX(pan_format_from_pipe_format)`), `pan_screen.c` (`is_format_supported` com bind `PIPE_BIND_VERTEX_BUFFER`), `src/gallium/drivers/panfrost/pan_context.c`/`pan_helpers.c` (state de vertex elements).
- **Bloqueio**: `vertex_mapping[]` de `st_extensions.c` exige os 8 formatos (`R10G10B10A2_*` e `B10G10R10A2_*`, UNORM/SNORM/USCALED/SSCALED) suportados como vertex buffer. O `pan_format.c` tem os `R10G10B10A2_*`; confirme `B10G10R10A2_*` e as variantes `*_SCALED` no seu tree.
- **Solução**: adicionar entradas `FMT(...)` faltantes em `pan_format.c` (mesmo hardware format com swizzle/flag apropriada; Bifrost não tem formato separado para `_SCALED`, o estado de vertex attribute trata normalização/escala — verifique `panfrost_emit_vertex_data` e `pan_format_from_pipe_format`); garantir bind `V`.
- **Riscos/validação**: descritor de atributo com formato errado gera leitura inválida (GPU fault) ou valores errados; validar com `spec@arb_vertex_type_2_10_10_10_rev` (piglit) e um shader que use `glVertexAttribPointer` com `GL_INT_2_10_10_10_REV`, `GL_UNSIGNED_INT_2_10_10_10_REV`, `normalized=GL_TRUE/FALSE`; `PAN_MESA_DEBUG=sync` + `dmesg`.

### `ARB_timer_query`
- **Arquivos**: `src/gallium/drivers/panfrost/pan_screen.c` (`caps->query_timestamp`, `caps->query_time_elapsed`, `caps->timer_resolution`; em 24.x `PIPE_CAP_QUERY_TIMESTAMP`/`PIPE_CAP_QUERY_TIME_ELAPSED`), `src/gallium/drivers/panfrost/pan_context.c` (`panfrost_create_query`, `panfrost_begin_query`, `panfrost_end_query`, `panfrost_get_query_result`, `panfrost_emit_write_timestamp`), `src/gallium/drivers/panfrost/pan_cmdstream.c` (`panfrost_emit_write_timestamp`), `src/gallium/drivers/panfrost/pan_jm.c` (`jm_emit_write_timestamp`, `MALI_WRITE_VALUE_TYPE_SYSTEM_TIMESTAMP`), `src/panfrost/lib/pan_props.c`/`pan_kmod` (`gpu_can_query_timestamp`, `timestamp_frequency`).
- **Bloqueio**: `EXT_CAP(ARB_timer_query, query_timestamp)`; no main exige `dev->kmod.dev->props.gpu_can_query_timestamp && timestamp_frequency != 0`; no Mesa 24.x `PIPE_CAP_QUERY_TIMESTAMP` retornava `is_gl3` e `PIPE_CAP_QUERY_TIME_ELAPSED` não era exposto. O kernel `panfrost` do RK3566 (JM) precisa reportar suporte a timestamp.
- **Solução**: garantir `query_timestamp` e `query_time_elapsed` ambos true (main: um único bloco; 24.x: adicionar `PIPE_CAP_QUERY_TIME_ELAPSED` + `PIPE_CAP_TIMER_RESOLUTION`). Emitir DOIS `WRITE_VALUE` com `SYSTEM_TIMESTAMP` para `GL_TIME_ELAPSED` (begin/end), como `jm_emit_write_timestamp` já faz; converter com `pan_gpu_time_to_ns` (ver `pan_screen.c` `get_timestamp`/`timer_resolution`). Se `gpu_can_query_timestamp == 0`: opção (a) manter a extensão não exposta (como upstream) e documentar; (b) emular com relógio de CPU + `panfrost_fence`/flush (resultado aproximado, custo de sync) — não recomendado para produção; (c) usar `WRITE_VALUE` com `SYSTEM_TIMESTAMP` se o hardware gerar o valor mesmo com a prop 0 (testar em `dmesg`/leitura de buffer).
- **Riscos/validação**: wrap de 64-bit, ordem dos `WRITE_VALUE` jobs dentro do batch (dependência com o draw), `PAN_MESA_DEBUG=sync` para isolar; validar `spec@arb_timer_query` e `spec@ext_timer_query` (piglit), comparando `GL_TIMESTAMP` com relógio monotônico; verificar `glGetQueryObjectui64v` e `GL_QUERY_COUNTER_BITS` (deve ser 64).
- **Nota**: `ARB_shader_clock` (GL 4.0) já é exposto no main via `caps->shader_clock = arch >= 6 && gpu_can_query_timestamp` — não confundir.

### `ARB_seamless_cube_map`
- **Arquivos**: `src/gallium/drivers/panfrost/pan_screen.c` (`caps->seamless_cube_map = true`, `caps->seamless_cube_map_per_texture = true`), `src/gallium/drivers/panfrost/pan_cmdstream.c:235` (`cfg.seamless_cube_map = cso->seamless_cube_map` na emissão do sampler desc), `st_extensions.c` (`EXT_CAP(ARB_seamless_cube_map, seamless_cube_map)`).
- **Bloqueio**: nenhum; já exposto. Em `panvk` a mesma coisa é `EXT_non_seamless_cube_map` (`panvk_vX_sampler.c:162`).
- **Solução**: nenhuma mudança de código; validar que samplers com `GL_TEXTURE_CUBE_MAP_SEAMLESS` alternado reemitem o descritor (`PAN_DIRTY_SAMPLER`/`PAN_DIRTY_STAGE_SAMPLER` em `pan_cmdstream.c`).
- **Riscos/validação**: baixo. Piglit `spec@arb_seamless_cube_map`; verificar `PAN_MESA_DEBUG=dirty` (reemite estado) não muda resultado.

### `ARB_depth_clamp`
- **Arquivos**: `src/gallium/drivers/panfrost/pan_cmdstream.c` (`panfrost_emit_rasterizer`, `panfrost_create_rasterizer_state`; `cfg.depth_cull_enable = rast->base.depth_clip_near` com `assert(depth_clip_near == depth_clip_far)`, `cfg.depth_clamp_mode = rast->base.depth_clamp ? ...`), `src/gallium/drivers/panfrost/pan_jm.c:737-738` (`cfg.low_depth_cull/high_depth_cull`), `pan_screen.c` (`caps->depth_clip_disable = true`, `caps->depth_clip_disable_separate = dev->arch < 9`), `st_extensions.c` (`EXT_CAP(ARB_depth_clamp, depth_clip_disable)`).
- **Bloqueio**: nenhum; já exposto (desde que `is_gl3`/GL 3.2).
- **Solução**: confirmar que `DepthClampEnable` do estado rasterizer mapeia para `MALI_DEPTH_CLAMP_MODE`/`depth_clamp_mode`; `assert` de near==far é coerente com GL (GL_DEPTH_CLAMP desliga ambos); não usar `depth_clip_separate` para GL.
- **Riscos/validação**: clamp incorreto gera z errado (teste de profundidade); validar `spec@arb_depth_clamp` (piglit) e `glEnable(GL_DEPTH_CLAMP)` com triângulos atravessando near/far; `PAN_MESA_DEBUG=sync` + `dmesg`.

### `ARB_draw_elements_base_vertex`
- **Arquivos**: `src/mesa/main/extensions.c` (default true), `src/gallium/drivers/panfrost/pan_nir_lower_sysvals.c` (`nir_intrinsic_load_base_vertex`), `src/gallium/drivers/panfrost/pan_cmdstream.c:1422` (`ctx->base_vertex` no bloco de sysvals), `pan_jm.c:749-757` (`cfg.base_vertex_offset` para index bias/start), `pan_context.c`/`pan_cmdstream.c` (`panfrost_single_draw_direct` ajusta `ctx->base_vertex = info->index_size ? draw->index_bias : 0`).
- **Bloqueio**: nenhum; extensão default no Mesa. Cuidado com a combinação `base_vertex` + `start` + IDVS no v7: `pan_jm.c` calcula `base_vertex_offset` para o hardware.
- **Solução**: nenhuma; validar `glDrawElementsBaseVertex` em draws indexados e não indexados, com `instance_id` e IDVS.
- **Riscos/validação**: offset duplicado (hardware + shader) se `base_vertex` for aplicado duas vezes; validar `spec@arb_draw_elements_base_vertex` e `spec@arb_base_instance` (alguns testes já aparecem em `panfrost-g52-fails.txt`! Ver `src/panfrost/ci/panfrost-g52-fails.txt`: `spec@arb_base_instance@arb_base_instance-drawarrays` falha — investigar antes de prometer GL 3.3 estável).

### `gl_ClipDistance` / clip planes (`nir_lower_clip_*`)
- **Arquivos**: `src/mesa/state_tracker/st_atom_shader.c:361/418` (`key.lower_ucp = st->ctx->Transform.ClipPlanesEnabled`), `src/mesa/state_tracker/st_program.c:748-775` (`lower_ucp()` → `nir_lower_clip_disable`, `nir_lower_clip_vs`, `nir_lower_clip_gs`), `src/gallium/drivers/panfrost/pan_shader.c:152-153` (`nir_lower_clip_fs(key->fs.clip_plane_enable, false, true)`), `pan_shader.c:328` (`key->clip_plane_enable = rast->clip_plane_enable`), `src/panfrost/compiler/pan_nir_collect_varyings.c:147-152` (trata `VARYING_SLOT_CLIP_DIST0/1` como varying mesmo com `sem.no_varying`), `pan_screen.c` (`caps->clip_planes = 0`), `st_extensions.c` (`consts->MaxClipPlanes = 8` quando `GLSLVersion >= 130` e `clip_planes <= 1`).
- **Bloqueio**: `caps->clip_planes = 0` é intencional: o state tracker faz lowering de user clip planes (`nir_lower_clip_vs` gera `gl_ClipDistance`) e o Panfrost faz o discard no FS (`nir_lower_clip_fs`). O varying layout precisa reservar slots para `CLIP_DIST0/1` (já tratado no `pan_nir_collect_varyings.c`); `VARYING_SLOT_CLIP_DIST1` cobre 8 floats (Bifrost suporta 8 planos).
- **Solução**: para GL 3.2/3.3, nenhuma mudança estrutural; validar:
  1. `glEnable(GL_CLIP_PLANEi)` (user clip planes) → `st_program.c lower_ucp` com `nir_lower_clip_vs` → varying → `nir_lower_clip_fs`;
  2. shader GLSL 1.50 escrevendo `gl_ClipDistance[i]` diretamente → `nir_lower_clip_disable` (zera planos desabilitados) no state tracker + `nir_lower_clip_fs` no Panfrost;
  3. com GS (A3): `nir_lower_clip_gs`/poly precisa preservar `clip_distance_array_size` no `poly_passthrough_gs_key` (campo já existe em `src/poly/nir/poly_nir.h`).
- **Riscos/validação**: `nir_opt_varyings` pode marcar outputs como `no_varying` (comentário em `pan_nir_collect_varyings.c:147` — já corrigido no main); se o seu tree for mais antigo, pode ser necessário backportar esse tratamento. Efeito colateral de performance: `nir_lower_clip_fs` introduz `discard` condicional, desabilitando early-Z (esperado; em 800x600 é aceitável). Validar com testes de clip distance do piglit (`spec@glsl-1.30@execution@clip-distance*` e `spec@arb_clip_control` não é necessário) e `MESA_DEBUG=1`; conferir `BIFROST_MESA_DEBUG=shaders` para ver `FRAG_RESULT` e sistema de varying.

---

## Fase A3 — Emulação de Geometry Shaders (`GS → compute` + draw)

### A3.1 Bloqueio atual no Bifrost v7

- Não há estágio GS no hardware Bifrost; o ISA Bifrost (`src/panfrost/compiler/bifrost/bifrost/ISA.xml`) não tem instruções de GS; o job `MALI_JOB_TYPE_GEOMETRY` (`pan_jc.h`) é "unimplemented".
- `panfrost_init_shader_caps()` não preenche `shader_caps[MESA_SHADER_GEOMETRY]`; `caps->max_geometry_output_vertices`/`max_geometry_total_output_components` = 0; `pan_shader.c` não implementa `create_gs_state`/`bind_gs_state`.
- `pan_screen.c` permite side effects (SSBO/image) apenas para `i != MESA_SHADER_VERTEX` (`allow_side_effects`), mas o loop nem inclui GS; GS com writes de memória precisa rodar como compute (o que a emulação naturalmente oferece).
- **Sem indirect draw de hardware no v7**: `PAN_GPU_SUPPORTS_DRAW_INDIRECT (PAN_ARCH >= 10)`; `panfrost_draw_indirect()` usa `util_draw_indirect()`; `jm_launch_draw_indirect()` é `UNREACHABLE`. O pipeline `src/poly` do PanVK CSF depende de indirect draw (`create_pre_gs()` gera um indirect draw; `POLY_GS_SHAPE_DYNAMIC_INDEXED` escreve `poly_geometry_params::draw` indireto). Portanto, no v7 o desenho deve ser **sem indirect HW** (shapes estáticos) ou com fallback CPU.

### A3.2 Arquitetura recomendada: usar `src/poly` (Mesa 26.x+/main)

O Mesa main já tem o pipeline de GS por compute em `src/poly/`, usado pelo PanVK (CSF/Valhall):

- `src/poly/nir/poly_nir_lower_gs.c`:
  - `poly_nir_lower_gs(gs, &gs_count, &gs_copy, &pre_gs, &gs_info)`;
  - baixa `nir_intrinsic_emit_vertex`/`end_primitive` para `nir_emit_primitive_poly`/`nir_select_vertex_poly` e para escrita de buffer de índices;
  - `lower_gs_inputs()` converte `load_per_vertex_input` em loads globais indexados por `global_invocation_id` (GS é dispatch `(primitivas_de_entrada, instâncias, 1)`);
  - `lower_gs_instancing()` transforma invocações em loop;
  - `nir_gs_count_vertices_and_primitives()` tenta determinar contagens estáticas; `optimize_static_topology()` escolhe um dos shapes de `enum poly_gs_shape` (`src/poly/geometry.h`):
    - `POLY_GS_SHAPE_DYNAMIC_INDEXED` — índice dinâmico em heap (requer indirect draw);
    - `POLY_GS_SHAPE_STATIC_INDEXED` — index buffer pequeno estático (`gs_info.topology[64]`), instância = primitiva de entrada;
    - `POLY_GS_SHAPE_STATIC_PER_PRIM` — strip não indexado por primitiva de entrada (instancing);
    - `POLY_GS_SHAPE_STATIC_PER_INSTANCE` — strip/fan por instância.
  - gera variantes: `gs` (main, compute), `gs_count` (compute de contagem/prefix sum), `gs_copy`/`rast` (VS de rasterização que lê os vértices GS do buffer global e os reescreve como `store_output`), `pre_gs` (compute 1x1x1 que prepara draw indireto/XFB/contadores). O VS de rasterização usa `poly_geometry_params`/`poly_vertex_params` (`src/poly/geometry.h`) e `nir_ro_to_rw_poly`/`poly_load_index_buffer`/`poly_load_per_vertex_input`.
- `src/poly/nir/poly_nir_lower_vs.c` — `poly_nir_lower_sw_vs()` (VS de software, input assembly), `poly_nir_lower_vs_before_gs()` (VS antes do GS vira compute prepass: `create_pre_gs`, store outputs no buffer).
- `src/poly/nir/poly_nir_passthrough_gs.c` — `poly_nir_passthrough_gs()` (GS passthrough para pipelines sem GS mas com GS ligado? usado por `panvk` para casar estágios).
- `src/poly/cl/geometry.cl` + `src/poly/cl/meson.build` (gera `libpoly.h` via `vtn_bindgen2`), `src/poly/geometry.h` — helpers host/device: `poly_geometry_params_init`, `poly_geometry_params_set_draw`, `poly_gs_rast_vertices`, `poly_gs_rast_instances`, `poly_gs_setup_indirect`, `poly_gs_setup_indirect_byte_count`, `poly_store_index`, `poly_write_strip`.
- `src/panfrost/libpan/geometry.cl` — kernels CL `panlib_unroll_restart`, `panlib_gs_setup_indirect` (`KERNEL(1)`) **guardados por `#if PAN_ARCH >= 10`**; `src/panfrost/libpan/draw_helper.cl` — `panlib_draw_indirect_helper`, `panlib_draw_indexed_indirect_helper`, usados pelo JM do PanVK para patchar descritores de draw em compute.
- Integração PanVK de referência (a portar/adaptar): `src/panfrost/vulkan/panvk_vX_shader.c` (caso `MESA_SHADER_GEOMETRY`, variantes `PANVK_GS_VARIANT_MAIN/COUNT/PRE/RAST` em `panvk_shader.h`), `src/panfrost/vulkan/csf/panvk_vX_cmd_draw.c` (`launch_gs()`, `cmd_init_poly_heap`, `panlib_gs_setup_indirect_struct`), `src/panfrost/vulkan/jm/panvk_vX_cmd_draw.c` (indirect draw com `panlib_draw_indirect_helper`/`panlib_draw_indexed_indirect_helper`, sem GS ainda).
- **Se o seu tree for < 26.0**: não existe `src/poly/`; o caminho realista é (a) atualizar a base do fork para Mesa 26.x/main (recomendado: você herda o poly + PanVK GS CSF + `PAN_MESA_DEBUG=gl3`), ou (b) backportar `src/poly/` + os intrínsecos NIR `*_poly` e suporte de compilador (trabalho grande e acoplado ao NIR). Uma implementação mínima própria (apenas GS com topologia estática, sem XFB/streams) é possível, mas deve reutilizar `poly_nir_lower_gs` para não reinventar semântica de GS.

### A3.3 Integração no Gallium Panfrost

1. **`pan_screen.c` — expor caps de GS**:
   - `panfrost_init_shader_caps()`: incluir `case MESA_SHADER_GEOMETRY:` no `switch` (hoje `default: continue`) preenchendo `max_instructions`, `max_alu_instructions`, `max_tex_instructions`, `max_tex_indirections`, `max_control_flow_depth`, `max_inputs`/`max_outputs` (v7: `max_inputs = 16`, `max_outputs = PIPE_MAX_ATTRIBS`), `max_const_buffers`, `max_shader_buffers`/`max_shader_images` (a emulação roda em compute; `allow_side_effects` deve ser true para GS), `max_texture_samplers`, `max_sampler_views`, `supported_irs` (`PIPE_SHADER_IR_NIR`);
   - `panfrost_init_screen_caps()`: `caps->max_geometry_output_vertices = 1024` (ou 256; ver `poly`/VK `maxGeometryOutputVertices=1024`), `caps->max_geometry_total_output_components = 1024` (ou 4096; mantenha coerente com `poly_nir_lower_gs` e `panvk_vX_physical_device.c:1470-1476`), `caps->max_gs_invocations` já default 32; **não** expor `max_shader_patch_varyings`/tess;
   - manter `glsl_feature_level = 330` (A1) para `_mesa_has_geometry_shaders()` ser true em GL 3.2+; `st_extensions.c` passará a ligar `OES_geometry_shader` quando `GLSLVersion >= 400` (se um dia subir para 4.0), e para desktop 3.2/3.3 o gate é `ctx->Version >= 32`.
2. **`pan_shader.c` — compilar GS em variantes**:
   - `panfrost_create_shader_state()`: aceitar `nir->info.stage == MESA_SHADER_GEOMETRY` (hoje o fluxo assume VS/FS/compute). Após `pan_preprocess_nir`/`nir_lower_io`, rodar `poly_nir_lower_gs(nir, &count, &copy, &pre, &so->gs_info)` (como `panvk_vX_shader.c:1729`), guardando os NIRs das variantes em `panfrost_uncompiled_shader` (novos campos, ex.: `struct panfrost_uncompiled_shader *gs_count/gs_pre/gs_rast`; ou `nir_shader *` + compilar sob demanda);
   - compilar `main`/`count`/`pre` como **compute** (`nir->info.stage = MESA_SHADER_COMPUTE`, `panfrost_shader_compile()` com `ctx->prog[...]` apropriado; idealmente uma nova variante `struct panfrost_compiled_shader *gs_main/...` em `panfrost_uncompiled_shader`, ao lado de `so->xfb`), com `pan_get_nir_shader_compiler_options(dev->arch, MESA_SHADER_COMPUTE, false)` → `bifrost_nir_options_v6`;
   - compilar `rast` (`copy`) como **VS** (`panfrost_shader_compile` com key VS, `inputs.no_idvs = true` para o VS de rasterização — como `panfrost_shader_compile` já faz para XFB com `has_transform_feedback_varyings`), porque ele lê os outputs GS via loads globais e emite `store_output` para o tiler;
   - `panfrost_shader_context_init()`: registrar `pctx->create_gs_state = panfrost_create_shader_state; pctx->delete_gs_state = panfrost_delete_shader_state; pctx->bind_gs_state = panfrost_bind_gs_state;` (novo `panfrost_bind_gs_state` em `pan_shader.c`, análogo a `panfrost_bind_vs_state`/`fs`); o `panfrost_build_key()`/`panfrost_build_fs_key` devem considerar o layout de varyings do GS (o FS consome do VS de rasterização via varying buffer, então o layout do FS é o do VS de rasterização; `pan_nir_collect_varyings`/`pan_varying_collect_formats` devem rodar sobre o NIR `rast`).
   - **NIR/IO**: `poly_nir_lower_gs` espera IO em `store_output`/`load_input`/`load_per_vertex_input` com semântica de varying (como no PanVK, que chama `nir_assign_io_var_locations` + `panvk_lower_nir_io` antes). No Gallium, `nir_lower_io` já foi rodado (`nir->info.io_lowered`); será necessário um wrapper que, para GS, faça `nir_lower_io_to_scalar` e preserve `load_per_vertex_input` com `io_semantics` (o `poly` já chama `nir_lower_io_to_scalar` para outputs; para inputs, ver `lower_gs_inputs` e `poly_load_per_vertex_input`). Teste unitário: compilar um GS trivial (pass-through) e inspecionar NIR com `BIFROST_MESA_DEBUG=shaders`.
   - **Sysvals/ponteiros**: as variantes compute/VS do `poly` leem `poly_vertex_params`/`poly_geometry_params` por ponteiro (`nir_load_vertex_param_buffer_poly`, `nir_load_geometry_param_buffer_poly`, `nir_intrinsic_load_..._poly`). No Gallium, adicione um evento em `pan_nir_lower_sysvals.c`/novo passe `pan_nir_lower_poly_sysvals` que troque esses intrinsics por loads de um endereço em push uniform/const (slot `PAN_UBO_SYSVALS` ou um push uniform dedicado), e em `pan_cmdstream.c` (`panfrost_emit_const_buf`) publique `gs_vertex_params`, `gs_geometry_params`, `gs_output_buffer` e `gs_count_buffer` por draw/batch. Onde o PanVK usa `nir_ro_to_rw_poly`/`nir_load_ro_sink_address_poly`, o Panfrost precisa do equivalente local (endereço global 64-bit, coerente com `pan_nir_lower_global_base`/`pan_nir_lower_mem_to_global`).
3. **`pan_context.h`/`pan_context.c`**:
   - arrays `prog[MESA_SHADER_STAGES]`/`uncompiled[MESA_SHADER_STAGES]` já têm slot para `MESA_SHADER_GEOMETRY`;
   - adicionar ao `panfrost_context` (ou a `panfrost_batch`) os BOs/estado de GS: `struct panfrost_bo *gs_output_bo`, `struct panfrost_bo *gs_count_bo`, `struct poly_geometry_params gs_params` (ou bloco de push uniforms), ponteiros das variantes compiladas; `PAN_DIRTY_*` para GS (o estado é emitido por draw; não precisa entrar no RSD do VS/FS).
4. **`pan_cmdstream.c` — caminho de draw**:
   - encaixe em `panfrost_single_draw_direct()` (e nos caminhos `panfrost_draw_indirect()`/`panfrost_multi_draw_direct()` quando existirem; no v7 `draw_indirect` é emulado na CPU por `util_draw_indirect`, o que simplifica), **antes** de `panfrost_update_state_3d()`/`JOBX(launch_draw)`:
     - detectar GS ativo (`ctx->uncompiled[MESA_SHADER_GEOMETRY]` não nulo / `ctx->prog[GEOMETRY]`);
     - calcular `input_primitives` (`u_decomposed_prims_for_vertices(info->mode, draw->count)` para não indexado; para indexado usar a contagem de índices/restart; para indireto, a contagem já foi lida na CPU no v7);
     - montar `poly_geometry_params`/`poly_vertex_params` (host: `poly_geometry_params_init/ set_draw`, `poly_vertex_params_init/ set_draw`); alocar `gs_output_bo` via `panfrost_batch_create_bo(batch, size, 0/ PAN_BO_INVISIBLE, MESA_SHADER_COMPUTE, "GS output")` com tamanho `input_primitives * max_indices * (16 bytes POS + varyings)` (ou o tamanho descrito por `poly`), `gs_count_bo` pequeno para contadores; garantir alinhamento 16/64 e zero-init se necessário (`panfrost_batch_create_bo` + `memset` ou `PAN_BO_INVISIBLE` + `panfrost_bo` zero);
     - emitir dispatch compute do GS: **reaproveitar o padrão `panfrost_launch_xfb`/`jm_launch_xfb`**: salvar `ctx->prog[MESA_SHADER_COMPUTE]`/`batch->rsd[...]`, apontar para a variante `gs_main`, emitir `panfrost_emit_compute_shader_meta(batch, ...)` + `JOBX(launch_gs)` (nova `pan_jm.h`/`pan_csf.h` `jm_launch_gs`/`csf_launch_gs`, ou usar `JOBX(launch_grid)` com `struct pipe_grid_info` preenchido: `block = {workgroup_size do NIR, 1?}`, `grid = {input_primitives, instance_count, 1}`, `indirect = NULL`; `jm_launch_grid()` já empacota `COMPUTE_JOB` e adiciona `MALI_JOB_TYPE_COMPUTE` com `barrier=true`), `batch->compute_count++`; restaurar o estado;
     - **ordem/dependência**: o job compute tem `barrier=true` (`pan_jc_add_job(..., true, ...)` em `jm_launch_grid`/`jm_launch_xfb`), o que serializa o job seguinte (vertex/tiler) — obrigatório para visibilidade do buffer de saída (ver `pan_jc.h`: vertices/tiler independentes sem dep explícita; barrier do compute garante a ordem);
     - substituir o VS ativo pelo `rast` (swap `ctx->prog[MESA_SHADER_VERTEX]` como `panfrost_launch_xfb` faz, e `panfrost_update_shader_state(batch, MESA_SHADER_VERTEX)`; o `rast` precisará de `no_idvs`), apontar os atributos do draw para o `gs_output_bo` (o VS `rast` lê via global loads usando o ponteiro em push uniform; não precisa de `panfrost_emit_vertex_data` para os atributos da aplicação — mas o tiler precisa do varying buffer/position buffer normalmente; chamar `panfrost_emit_vertex_data`/`panfrost_update_state_3d` com o draw modificado);
     - **contagem/instâncias do draw expandido**: use `poly_gs_rast_vertices(shape, max_indices, input_primitives, instance_count)` e `poly_gs_rast_instances(...)` (`src/poly/geometry.h`). Para `STATIC_INDEXED`, faça upload de `gs_info.topology` uma vez (no CSO) como index buffer e use `draw.index_size`/`index_bias`; para `STATIC_PER_PRIM`/`PER_INSTANCE`, use `MESA_PRIM_TRIANGLE_STRIP`/`LINE_STRIP`/`POINTS` com `instance_count` calculado; para `DYNAMIC_INDEXED`, ver A3.4;
     - chamar `JOBX(launch_draw)` com `info->mode = gs_info.mode` (topologia de saída) e o `pipe_draw_info`/`pipe_draw_start_count_bias` ajustados; manter `batch->draw_count++`; **não** chamar `panfrost_launch_xfb` para VS quando o GS tem XFB (ver A3.5).
   - **`pan_cmdstream.c` — descriptor emission no v7**: `panfrost_bi_emit_varying_descriptor(batch, ctx->padded_count * ctx->instance_count, points)` usa `ctx->padded_count`/`ctx->vertex_count` calculados por `panfrost_draw_get_vertex_count`; para GS, o "vertex count" do tiler é o número de vértices expandidos (por shape/instância), não o `draw->count` original. Ajuste `ctx->vertex_count`/`ctx->padded_count`/`ctx->instance_count` antes de `panfrost_bi_emit_varying_descriptor`, ou emita usando os valores expandidos. Cuidado com IDVS: o `rast` deve ser compilado com `no_idvs = true` (como XFB) para evitar conflito de dois shaders (posição/varying) lendo global memory; se quiser IDVS depois, é otimização.
5. **`pan_job.c` — batch e recursos**:
   - `panfrost_batch_create_bo()` já adiciona o BO ao batch (`panfrost_batch_add_bo`) e libera a referência; use-o para `gs_output_bo`/`gs_count_bo` (eles morrem com o batch). Alternativa: reutilizar um BO por batch (campo em `panfrost_batch`) para reduzir alocação; cuidado com tamanho variável entre draws (realocar se crescer);
   - `panfrost_batch_write_rsrc`/`panfrost_batch_read_rsrc` para BOs de recursos reais (SSBO/image/XFB) do GS; o `gs_output_bo` é privado do batch, mas o compute escreve e o VS lê (dependência garantida por barrier); se o GS escrever em recursos do usuário, marque write/read para sincronização entre batches (`panfrost_flush_writer`, `panfrost_flush_batches_accessing_rsrc`);
   - `batch->compute_count++` (como `panfrost_launch_xfb`), `batch->draw_count++` para o draw expandido; monitore o limite de jobs do JM (`pan_jc.h`/`pan_jm.c`: limite duro 65536 jobs por chain; cada GS+draw = 2+ jobs; `panfrost_draw_vbo` já tem heurística de split por `batch->draw_count`/`compute_count`);
   - `panfrost_batch_submit()` considera `batch->compute_count == 0` para pular batch (linha ~718); com GS compute, o batch será submetido mesmo sem draw (ex.: GS com side effects e `panfrost_batch_skip_rasterization`) — verifique `panfrost_batch_skip_rasterization`/`has_frag` para não descartar GS puro.
6. **XFB com GS**:
   - o caminho atual de XFB do Panfrost (`panfrost_launch_xfb` em `pan_cmdstream.c:3343`, `so->xfb` em `pan_shader.c:611`, `nir_lower_xfb_to_stores` em `pan_shader.c:129`) é para VS. Com GS, `poly_nir_lower_gs` já faz captura XFB (`gs->xfb_info`, `pre_gs`/`count`/`rast`, `poly_xfb_vertex_copy_in_strip` em `src/poly/cl/geometry.cl`); passe a usar esse caminho quando `gs` estiver ativo e **não** chame `panfrost_launch_xfb` para o VS. Ajuste `pan_shader.c` (`so->xfb` só para VS sem GS) e `pan_context.c` (`panfrost_set_stream_output_targets`/`create_stream_output_target`); valide com `GL_TRANSFORM_FEEDBACK` + GS (piglit `spec@arb_transform_feedback2`, `spec@arb_geometry_shader4`-like tests).

### A3.4 O problema do "Indirect Draw" no Bifrost v7 e as três estratégias

O pedido original era "compute + indirect draw". No v7 o indirect draw é emulado na CPU (`util_draw_indirect`) e `jm_launch_draw_indirect()` é `UNREACHABLE`. Estratégias, em ordem de recomendação:

1. **Shapes estáticos (preferido, sem indirect)**: `poly_nir_lower_gs` escolhe `STATIC_PER_PRIM`/`STATIC_INDEXED`/`STATIC_PER_INSTANCE` quando a topologia/contagem é estática (caso comum em GS de emuladores e apps: strips/listas com número fixo de vértices). O draw usa contagem fixa `poly_gs_rast_vertices` e instancing `poly_gs_rast_instances`; **não** há indirect draw. É o caminho que já funciona no CSF e o que deve ser o default no v7. Custo: se o GS emitir menos vértices que `max_vertices` em alguns casos, o GS main deve preencher os slots não usados com vértices degenerados/NaN (o `poly` já usa `NAN` para vertices de streams não rasterizados e primitivas dummy; verifique se, para `max_indices` fixo, o rasterizador não gera primitivas inválidas — se gerar, adicione um "mask/count" no `rast` VS para colapsar triângulos/linhas degeneradas).
2. **`DYNAMIC_INDEXED` com readback CPU**: o compute `gs_main`/`gs_count` escreve o índice e a contagem em `gs_count_bo`; após emitir o compute, force `panfrost_flush_batch`/submit + espera de fence (`panfrost_fence`/`screen->fence_finish`), mapeie `gs_count_bo` na CPU (`pipe_buffer_map_range`/`panfrost_bo` mmap) e emita um draw direto com a contagem lida (ou use `util_draw_indirect` com um buffer `pipe_draw_indirect_info` preenchido a partir da leitura). Vantagens: implementação simples e correta para topologias dinâmicas; desvantagem: stall CPU-GPU por draw (em 800x600 com poucos draws de GS é viável; em cenas com centenas de draws pode custar). Requer `panfrost_batch_submit`/flush interno e sincronização; cuidado com reuso do `gs_output_bo` e com `panfrost_batch_submit` reentrante.
3. **Indirect real/emulado na GPU**: no v10+ use `PAN_GPU_SUPPORTS_DRAW_INDIRECT` e `JOBX(launch_draw_indirect)` nativo (o `poly` já gera `poly_geometry_params::draw` no formato de `VkDrawIndirectCommand`); no v7, a única forma de evitar o readback é um **helper compute estilo `panlib_draw_indirect_helper`** (já usado no `jm/panvk_vX_cmd_draw.c`) que leia a contagem/índice do heap e **patcheie os descritores** `MALI_PRIMITIVE`/`MALI_DRAW` (ou `cfg.vertex_count`/`index_count`) antes do job de vertex/tiler. Isso exige que o draw descriptor do v7 seja gerado em memória e atualizado pelo compute com dependência (`pan_jc_add_job` com deps), e que o tiler job seja adicionado depois com dependência do helper; é a solução de maior desempenho, mas de maior complexidade e risco (coerência de cache, ordem de jobs, `MALI_JOB_TYPE_NOT_STARTED`/deps). Recomendação: implementar 1) e 2) primeiro; 3) apenas se o profiling em 800x600 mostrar que o stall de 2) é o gargalo.

### A3.5 Side effects, queries e invariantes

- `pan_screen.c`: com GS em compute, `allow_side_effects` deve ser true para GS (hoje o loop só inclui VS/FS/CS e `allow_side_effects = (i != MESA_SHADER_VERTEX)`); `max_shader_buffers`/`max_shader_images` para GS = 16/`PIPE_MAX_SHADER_IMAGES`, como em FS;
- queries de pipeline: `PIPE_STAT_QUERY_GS_INVOCATIONS`/`GS_PRIMITIVES`/`C_PRIMITIVES`/`C_INVOCATIONS`: `poly` `create_pre_gs()` já escreve esses contadores (`nir_load_stat_query_address_poly` com `PIPE_STAT_QUERY_GS_INVOCATIONS`, `GS_PRIMITIVES`, `C_PRIMITIVES`, `C_INVOCATIONS`); no Gallium, alimente os ponteiros de query (`panfrost_context`/`panfrost_query`) no bloco de parâmetros do GS; sem isso, `GL_PRIMITIVES_GENERATED`/`GL_GEOMETRY_SHADER_INVOCATIONS` ficam zerados (não corrigem o draw, mas testes de query falham);
- `discard`/`demote` no GS: não é permitido em GLSL GS (sem `discard`), ignore;
- side effects no VS antes de GS: `poly` usa `pre_gs`/`count`; o panfrost `allow_side_effects=false` para VS continua correto (o VS vira compute via `poly_nir_lower_vs_before_gs`, então pode ter side effects no compute — verifique se precisa liberar caps de SSBO/image para VS nesse caso ou manter a restrição e usar o `pre_gs` para side effects);
- `gl_PrimitiveID`/`gl_InvocationID`/`gl_Layer`/`gl_ViewportIndex`/`gl_ClipDistance`: `poly` cobre `primitive_id`, `invocation_id`, streams, clip/cull; `gl_Layer`/`gl_ViewportIndex` só se `ARB_shader_viewport_layer_array` for exposto (não é necessário para 3.2/3.3);
- mapeamento de `gl_PrimitiveID` de entrada/saída, `flatshade_first`/`provoking_vertex` (`nir_load_provoking_last`), `gl_PointSize` (default point size no `rast` VS): siga o que `poly` já faz no PanVK;
- `gl_ClipDistance` no GS: o `rast` VS carrega o clip distance do buffer GS e emite `store_output` com `VARYING_SLOT_CLIP_DIST0/1`; o FS do Panfrost chama `nir_lower_clip_fs` (A2) — valide a interação;
- `pan_nir_remove_xfb`/`nir_lower_xfb_to_stores`: não rode o lowering de XFB de VS em cima do `rast`/GS; deixe o `poly` tratar XFB.

### A3.6 Riscos e validação

- **GPU hangs / JS faults**: dependência de job errada (compute sem `barrier=true` antes do tiler), descritor de compute mal formado, BO fora do limite (`max_indices`/`vertices_out` maior que o buffer), `grid`/`block` incorretos (workgroup > `max_threads_per_wg`). Mitigação: comece com `PAN_MESA_DEBUG=sync` (aborta no primeiro job com fault e mostra `dmesg`), `PAN_MESA_DEBUG=cs` (checks de command stream), `BIFROST_MESA_DEBUG=noidvs,novalidate` só para triagem; aloque com folga e valide `vertices_out` ≤ `max_indices` no CSO.
- **Registradores Bifrost / spilling**: GS complexo compilado como compute pode estourar registradores e cair em spill (`bi_spill_ssa`/scratch); monitore `BIFROST_MESA_DEBUG=shaderdb,statsfull` e `BIFROST_MESA_DUMP_DIR`; se o spill for severo, reduza unrolling (`nir_opt_loop_unroll` no poly) ou force um workgroup menor (mais threads ⇒ menos regs/thread); `pan_max_threads_per_wg` limita o bloco.
- **IDVS / varying descriptor**: `pan_cmdstream.c` no v7 usa `panfrost_bi_emit_varying_descriptor`; o `rast` como VS com `no_idvs` evita split; se habilitar IDVS, garanta que posição e varying carreguem os mesmos valores do GS (o `rast` lê global memory e escreve position + varyings; o split IDVS pode duplicar loads e exigir `secondary_offset` — mais risco).
- **Memória/banda**: a 800x600 o fillrate/banda é folgado, mas GS expande vértices `input_prims × max_vertices` (ex.: 1M primitivas × 4 vértices × 64B = 256MB se exagerado); dimensione o BO por draw e reutilize por batch; monitore com `PAN_MESA_DEBUG=perf` e `panfrost_perfetto` (`src/gallium/drivers/panfrost/panfrost_perfetto.cc`); evite `DYNAMIC_INDEXED`+readback em cenas com muitos draws.
- **Validação**:
  - unitário: GS trivial `gl_Position` pass-through; GS que emite 3 vértices (`triangle_strip`), GS com `max_vertices` variável, GS com `EndPrimitive`, GS com `gl_PrimitiveID`, `gl_InvocationID`, `gl_ClipDistance`, XFB; comparar com `llvmpipe` (`LIBGL_ALWAYS_SOFTWARE=1`) via screenshot/`glReadPixels` (hash);
  - piglit: `piglit run gpu -t "geometry\|glsl-1.50\|glsl-3.30"` (filtros aproximados; os testes de GS em GLSL 1.50/3.30 estão no perfil `gpu`), além de `spec@arb_geometry_shader4` não existir mais; use `spec@oes_geometry_shader` (ES) e `shaders@glsl-1.50` (desktop);
  - dEQP: `deqp-gles31` módulo de geometry shaders (para OES_geometry_shader) e dEQP-GL (se disponível) com `GL_ARB_...`; `MESA_DEBUG=1` e `dmesg -w` durante os testes;
  - isolar falhas de compilação NIR→BiIR: `BIFROST_MESA_DEBUG=shaders,verbose` (dumpa NIR e BiIR antes/depois do schedule), `BIFROST_MESA_DEBUG=shaderdb,statsfull` (registradores, spills), `BIFROST_MESA_DUMP_DIR=/tmp/pan-dumps` (arquivos de dump, opção segura), `PAN_MESA_DEBUG=perf` (avisos de emulação), `PAN_MESA_DEBUG=sync` (fault attribution).

---

## Fase A4 — Pipeline de Validação e Diagnóstico OpenGL

### A4.1 Build e execução isolada

```sh
# build mínimo GL + VK para Panfrost (ajuste plataformas ao seu alvo)
meson setup build -Dgallium-drivers=panfrost -Dvulkan-drivers=panfrost \
  -Dplatforms=x11,wayland -Dglx=dri -Degl=enabled
ninja -C build

# forma mais limpa de rodar contra o build (configura LIBGL_DRIVERS_PATH, LD_LIBRARY_PATH etc.)
meson devenv -C build glxinfo -B
meson devenv -C build glxinfo | grep -E "OpenGL (core profile )?version|shading language version|OpenGL extensions"
```

- Equivalente manual (quando `meson devenv` não serve): `LIBGL_DRIVERS_PATH=$PWD/build/src/gallium/targets/dri` (o driver é `panfrost_dri.so`), `EGL_PLATFORM=surfaceless` para EGL sem display; `MESA_LOADER_DRIVER_OVERRIDE=panfrost` para forçar o driver em GLX/EGL; `MESA_GL_VERSION_OVERRIDE` **apenas** para forçar um teste de shader (nunca para validar a versão real).
- Desative caches de shader ao mudar o compilador: `MESA_SHADER_CACHE_DISABLE=true` (ou remova `~/.cache/mesa_shader_cache*`), `MESA_GLSL_CACHE_DISABLE=true` em árvores antigas.

### A4.2 Flags de depuração (nomes exatos)

- `PAN_MESA_DEBUG` (definido em `panfrost_debug_options[]` de `pan_screen.c`):
  - `gl3` — ativa GLSL 330/GL 3.x experimental (obrigatório nos testes de A1-A3);
  - `sync` — espera cada job e aborta em GPU fault (isola o job culpado);
  - `perf` — avisos de emulação/performance (`perf_debug`);
  - `dirty` — reemite todo estado (descarta bugs de dirty tracking);
  - `trace` — trace de command stream (perfetto/tracepoints);
  - `cs` — checks extras no command stream;
  - `nofp16`, `noafbc`, `linear`, `nocache`, `forcepack` — isolamento de causas;
  - `dump` — dump de memória gráfica (arquivos grandes; usar com parcimônia);
  - `overflow` (se compilado com `PAN_DBG_OVERFLOW`) — checa overflow de pools.
- `BIFROST_MESA_DEBUG` (`src/panfrost/compiler/bifrost/bi_debug.c`): `shaders` (dumpa NIR + BiIR), `shaderdb` (estatísticas), `verbose` (disassembly verboso), `internal` (inclui shaders internos), `nosched`, `nopsched`, `inorder`, `novalidate` (pula `bi_validate` — só para triagem), `noopt`, `noidvs`, `nosb`, `nopreload`, `spill` (força teste de spill), `nossara`, `statsabs`, `statsfull`, `debuginfo`.
- `BIFROST_MESA_DUMP_DIR=/tmp/pan-dumps` — grava NIR/BiIR/estatísticas num diretório (`bifrost_dump_shader()` em `bifrost_nir.c`, opção segura via `os_get_option_secure`).
- `MESA_DEBUG=1` — erros/avisos do frontend GL; `NIR_DEBUG` (para `nir_validate`/imprimir NIR nos pontos que o usam) e `MESA_SHADER_DUMP_PATH` (se aplicável ao frontend) são complementares.
- `PAN_MESA_DEBUG=gl3` + `BIFROST_MESA_DEBUG=shaders,shaderdb,statsfull` é o combo padrão para investigar falha de compilação GS/NIR→BiIR; para GPU fault, `PAN_MESA_DEBUG=sync` + `dmesg -wT`.

### A4.3 Testes

- **Sanidade de versão/extensões**: `glxinfo -B` e `glxinfo | grep -E "OpenGL core profile version|shading language version|GL_ARB_depth_clamp|GL_ARB_timer_query|GL_ARB_texture_rgb10_a2ui|GL_ARB_vertex_type_2_10_10_10_rev|GL_ARB_shader_bit_encoding|GL_ARB_seamless_cube_map|GL_ARB_draw_elements_base_vertex"`.
- **piglit** (perfis `quick_gl`/`gpu`; use regex): `piglit run gpu -t "arb_depth_clamp|arb_seamless_cube_map|arb_draw_elements_base_vertex|arb_timer_query|arb_vertex_type_2_10_10_10_rev|arb_shader_bit_encoding|arb_blend_func_extended|clip-distance|glsl-1.50|glsl-3.30|geometry" results/`. (Alguns nomes de teste variam; confira `piglit list` no seu checkout.)
- **dEQP**: `deqp-gles31` (geometry shaders/OES_geometry_shader, formatos, MSAA), `deqp-gles3` para regressão; para desktop GL, se tiver dEQP-GL, rodar `dEQP-GL30`/`GL33` (foco em `geometry_shader`, `clip_distance`, `vertex_attrib`, `timer_query`).
- **Kernel**: `dmesg -wT | grep -iE "panfrost|js fault|mmu|fault"` (os erros do kernel `panfrost` incluem `js fault`, `DATA_INVALID_FAULT`, `INSTR_INVALID_FAULT`, `MMU fault`); correlacione com o draw via `PAN_MESA_DEBUG=sync`.
- **Diferença vs software**: rode o mesmo teste com `LIBGL_ALWAYS_SOFTWARE=1` (llvmpipe) e compare `glReadPixels`/screenshot; para shaders, compare `NIR`/BiIR com `BIFROST_MESA_DEBUG=shaders` e confira ausência de `undef`/spills inesperados.

---

# ROADMAP B — PanVK (Vulkan) na Mali-G52 (v7)

## Fase B1 — Auditoria de Feature Flags e Limites (`panvk_physical_device.c` / `panvk_vX_physical_device.c`)

### B1.1 Arquivos e funções

- main (26.x): `src/panfrost/vulkan/panvk_vX_physical_device.c`:
  - `panvk_per_arch(get_physical_device_extensions)(instance, device, &ext)` — tabela `struct vk_device_extension_table`;
  - `panvk_per_arch(get_physical_device_features)(instance, device, &features)` — `struct vk_features` (Vulkan 1.0..1.4 + EXT/KHR);
  - `get_api_version()`, `get_conformance_version()`;
  - `panvk_per_arch(get_physical_device_properties)(...)` — `struct vk_properties` (limites, `maxDrawIndirectCount`, update-after-bind properties, `maxBoundDescriptorSets = MAX_SETS`, etc.).
- 25.x: `src/panfrost/vulkan/panvk_physical_device.c` (`get_device_extensions`, `get_features`, `get_vk_version`, `get_device_properties`) — mesmo conteúdo, com `arch = pan_arch(device->kmod.props.gpu_prod_id)` e `if (arch >= 10)`.
- `src/panfrost/vulkan/panvk_physical_device.c` (main, comum): `panvk_physical_device_init`/`vk_physical_device_init`, query de syncobj timeline (`arch >= 10` restringe timeline syncobj), `arch >= 10` para `queueCount = 2`, format table (`panfrost_format_table(arch)`), `get_image_format_features`.
- `src/panfrost/vulkan/panvk_descriptor_set_layout.h` e `panvk_shader.h`: limites de software do v7 (`< 9`) — ver B3.
- `src/panfrost/vulkan/panvk_drirc_gen.py`: opção `panvk_enable_gs_xfb` (`c_name="enable_gs_xfb"`, default false) — "Advertise experimental support for geometryShader and transformFeedback features"; `panvk_vX_physical_device.c` usa `instance->drirc.misc.enable_gs_xfb` em `.geometryShader` e `.shaderTessellationAndGeometryPointSize`, e em `get_physical_device_properties` ajusta `maxGeometryShaderInvocations=32`, `maxGeometryInputComponents=128`, `maxGeometryOutputComponents=128`, `maxGeometryOutputVertices=1024`, `maxGeometryTotalOutputComponents=1024`.

### B1.2 O que está "artificialmente" desabilitado no v7 (main vs 25.0)

Categorias:
- **(A) Gate conservador/CTS — candidato a habilitar no v7 (baixo/médio esforço)**
  - `API version`: main `get_api_version()` retorna 1.3 para `PAN_ARCH < 10` e 1.4 para `>= 10`; 25.0 `get_vk_version(arch)` retorna 1.0 para `arch < 10` e 1.1 para `>= 10`. Promover para 1.1/1.2/1.3 no v7 requer features/limites obrigatórios (ver B3) — main já o faz com `descriptorIndexing=false`, `drawIndirectCount=false`, `shaderFloat16=false`, `shaderOutputLayer=false`.
  - `fragmentStoresAndAtomics`: 25.0 `arch >= 10`; main `true` (v7 suporta side effects em FS; `pan_screen.c` já permite imagens/SSBO em FS).
  - `multiview` / `KHR_multiview`: 25.0 `arch >= 10`; main `true` (ver `pan_max_multiview_view_count(PAN_ARCH)` e `maxMultiviewViewCount`); `multiviewGeometryShader`/`multiviewTessellationShader` false (sem GS/tess).
  - `subgroupSizeControl` / `computeFullSubgroups` / `EXT_subgroup_size_control`: 25.0 `arch >= 10`; main `true`.
  - `shaderFloat16`: main `arch >= 10`; Bifrost v6/v7 expõe fp16 no GL (`pan_screen.c`: `caps->fp16 = !is_nofp16`, `glsl_16bit_consts`, `essl_feature_level = 320`); candidato a habilitar no v7 com CTS `dEQP-VK.shader_float16*` (pode haver bugs no compilador Bifrost/PanVK; testar).
  - `EXT_astc_decode_mode`: `arch >= 7` (já true no v7).
  - `customBorderColorWithoutFormat`: `arch != 7` (v7 false por causa do AFBC BGR; ver B2).
  - `EXT_provoking_vertex`, `EXT_depth_clip_enable`, `EXT_depth_clip_control`, `EXT_depth_bias_control`, `EXT_depth_clamp_*`, `EXT_4444_formats`, `EXT_color_write_enable`, `EXT_line_rasterization`, `EXT_load_store_op_none`, `EXT_non_seamless_cube_map`, `EXT_image_2d_view_of_3d`, `EXT_image_sliced_view_of_3d`, `EXT_image_view_min_lod`, `EXT_index_type_uint8`, `KHR_index_type_uint8`, `KHR_vertex_attribute_divisor`, `KHR_shader_expect_assume`, `KHR_shader_relaxed_extended_instruction`, `KHR_shader_subgroup_rotate`, `KHR_shader_float_controls`, `KHR_shader_integer_dot_product` (software), `KHR_shader_fma`, `KHR_shader_constant_data`, `KHR_shader_terminate_invocation`, `KHR_shader_demote_to_helper_invocation`, `KHR_workgroup_memory_explicit_layout`, `EXT_shader_subgroup_ballot/vote`, `ARM_shader_core_builtins`, `ARM_scheduling_controls`, etc. — já true no main (em 25.0 parte pode faltar; backport).
  - `EXT_extended_dynamic_state` 1/2/3, `EXT_vertex_input_dynamic_state`, `EXT_primitive_topology_list_restart`: main true (com exceções de tesselação/polygon mode/alpha-to-one); 25.0 ausentes (ver B2).
  - `descriptorIndexing`/`EXT_descriptor_indexing`: gate `PAN_ARCH >= 9` por limites (B3).
  - `samplerFilterMinmax`/`EXT_sampler_filter_minmax`: gate `PAN_ARCH >= 10` por falta de campo no descritor v7 (B2).
  - `drawIndirectCount`/`multiDrawIndirect`/`KHR_draw_indirect_count`: `PAN_ARCH >= 10`; no v7 `maxDrawIndirectCount = 1`; JM já implementa indirect draw via panlib helper compute (patched descriptors), então `multiDrawIndirect`/`drawIndirectCount` são emuláveis com um loop/helper (B2/B3) — não é limite de HW.
  - `EXT_conditional_rendering`/`conditionalRendering`: `arch >= 10`; emulável com compute/helper no JM (médio).
  - `KHR_robustness2`/`EXT_robustness2`/`robustBufferAccess2`/`nullDescriptor`: `arch >= 10`/`>= 11`; depende de bounds-check em descritores; Bifrost v7 não tem o mesmo OOB de descritor do Valhall (ver `pan_shader.c` `robust_descriptors` só arch >= 9); emular em software é possível mas custoso.
  - `KHR_shader_untyped_pointers`, `KHR_shader_maximal_reconvergence`, `KHR_shader_quad_control`, `KHR_shader_subgroup_uniform_control_flow`: `arch >= 9`; features de compilador; Bifrost v7 pode suportar parte (testar), baixo impacto para emuladores/DXVK.
  - `EXT_mutable_descriptor_type`/`VALVE_mutable_descriptor_type`, `EXT_descriptor_buffer`: `arch >= 9`; implementável em software sobre descriptor sets do v7, mas complexo/baixo retorno imediato.
- **(B) Limites reais de hardware/ISA no v7 — manter off (a menos que emule)**
  - `tessellationShader` (sem tess HW), `geometryShader`/`shaderTessellationAndGeometryPointSize` (só via `poly`/drirc experimental), `fillModeNonSolid` (sem polygon mode), `depthBounds` (sem depth bounds), `alphaToOne` (sem alpha-to-one), `multiViewport` (sem viewport index), `shaderOutputViewportIndex` (false), `shaderOutputLayer` (`arch >= 10`), `shaderFloat64` (sem fp64), `shaderClipDistance`/`shaderCullDistance` (false no VK; GL suporta via lowering; candidato a emular no PanVK com `nir_lower_clip_*`, mas não é HW), `shaderStorageImageMultisample` (false), `shaderResourceResidency`/`shaderResourceMinLod` (false), `pipelineStatisticsQuery` (false), `sparseBinding`/sparse residency (false/`arch >= 10`), `inheritedQueries` (false), `variableMultisampleRate` (false), `protectedMemory` (false), `pipelineProtectedAccess` (false), `shaderBufferInt64Atomics`/`shaderSharedInt64Atomics`/`KHR_shader_atomic_int64` (`arch >= 9`; v7 sem atomics 64-bit), `KHR_compute_shader_derivatives` (`arch >= 9`), `EXT_shader_tile_image` (`arch >= 9`), `EXT_shader_image_atomic_int64` (`arch >= 9`), `EXT_rgba10x6_formats` (`arch >= 11`), `EXT_ycbcr_2plane_444_formats`/`ycbcr_image_arrays` (`arch >= 10`), `EXT_conservative_rasterization` (`arch >= 11`), `EXT_rasterization_order_attachment_access`/`ARM_...` (`arch >= 10`), `EXT_nested_command_buffer` (`arch >= 10`), `KHR_copy_memory_indirect` (`arch >= 10`), `KHR_cooperative_matrix` (`arch >= 11`), `EXT_sampler_filter_minmax` (descritor v7 sem reduction mode).
  - Em main: `.fragmentStoresAndAtomics = true`, `.multiview = true`, `.subgroupSizeControl = true`, `.computeFullSubgroups = true`, `.EXT_subgroup_size_control = true`, `.shaderVar...` etc. — ou seja, **main já é bem mais permissivo que 25.0 no v7**; se o seu fork está em 25.x, o primeiro passo é atualizar para 26.x/main (ou backportar os gates relaxados).

### B1.3 Método de auditoria

1. `vulkaninfo --summary` e `vulkaninfo | grep -E "apiVersion|extension|feature"` com `VK_ICD_FILENAMES` apontando para o build; salve a lista de extensões e features do v7.
2. Compare com `panvk_vX_physical_device.c` (main) / `panvk_physical_device.c` (25.x): cada linha com `PAN_ARCH >= 9/10/11` é um gate; classifique em (A)/(B) acima.
3. Verifique o impacto de cada gate para os alvos: DXVK (precisa de `dynamicRendering`? `synchronization2`? `descriptorIndexing`? `extendedDynamicState`? `vertexInputDynamicState`?), PS2 (GS/XFB? PCSX2 usa GS para alguns efeitos; Vulkan renderer usa `VK_EXT_transform_feedback`? verifique), GameCube/Wii (Dolphin usa GS? Vulkan backend usa `VK_EXT_transform_feedback`? Dolphin usa GS para alguns jogos e linha do tempo; também precisa de `shaderClipDistance`? verifique), Switch (Yuzu/Ryujinx usam `VK_EXT_transform_feedback`? e `descriptorIndexing`? e `VK_EXT_extended_dynamic_state3`?), PSP (PPSSPP usa Vulkan 1.0+; `descriptorIndexing`? `dynamicRendering`? `VK_EXT_transform_feedback`? testar).
4. Priorize por impacto: B2 (dynamic state/vertex input/XFB) e B3 (descriptor indexing, API 1.3) antes de `sampler_filter_minmax`/features de compilador.

---

## Fase B2 — Extensões de Estado Dinâmico e Pipeline (Emuladores/DXVK)

> Em main, quase tudo já está habilitado no v7; os passos abaixo focam (a) validar/relaxar exceções, (b) backportar se o seu tree for ≤25.x, (c) implementar XFB e filter_minmax.

### `VK_EXT_extended_dynamic_state` (1, 2 e 3)
- **Arquivos**: `src/panfrost/vulkan/panvk_vX_physical_device.c` (`get_physical_device_extensions`: `.EXT_extended_dynamic_state = true`, `..._2 = true`, `..._3 = true`; `get_physical_device_features`: `.extendedDynamicState = true`, `.extendedDynamicState2 = true`, `.extendedDynamicState2LogicOp = true`, `.extendedDynamicState2PatchControlPoints = false`, `.extendedDynamicState3*`), `src/panfrost/vulkan/panvk_vX_cmd_draw.c` (emissão de estado usando `cmdbuf->vk.dynamic_graphics_state` e `dyn_gfx_state_dirty(cmdbuf, ...)`), `src/panfrost/vulkan/panvk_cmd_draw.h` (estado por draw, `gfx_state_dirty`), `src/panfrost/vulkan/jm/panvk_vX_cmd_draw.c` (emissão JM: `prepare_draw`, `cmd_prepare_draw_sysvals`, `panvk_cmd_emit_...`), `src/panfrost/vulkan/csf/...` (equivalente), runtime `src/vulkan/runtime/vk_dynamic_graphics_state.*` (helpers `vk_cmd_set_*` usados pelos setters gerados).
- **Bloqueio**: main já expõe a maioria no v7; exceções são features sem HW: `extendedDynamicState2PatchControlPoints`/`extendedDynamicState3TessellationDomainOrigin` (tesselação), `extendedDynamicState3PolygonMode` (`fillModeNonSolid=false`), `extendedDynamicState3AlphaToOneEnable` (`alphaToOne=false`), `extendedDynamicState3RasterizationStream` (streams/XFB), `extendedDynamicState3SampleLocationsEnable` (sem `EXT_sample_locations`), `extendedDynamicState3ColorBlendAdvanced`/`ColorBlendAdvanced` (sem advanced blend), `extendedDynamicState3CoverageToColor*`/`CoverageModulation*`/`CoverageReductionMode`/`RepresentativeFragmentTestEnable`/`ShadingRateImageEnable` (sem HW), `extendedDynamicState3DepthClipNegativeOneToOne` (pode ser suportado se `EXT_depth_clip_control`/`depthClipControl` estiver ok), `extendedDynamicState3ProvokingVertexMode` (pode ser suportado: `panvk_cmd_prepare_draw_sysvals` já deriva provoking vertex do estado `rs` e o hardware tem `PRIMITIVE.first_provoking_vertex`/`poly.provoking_vertex`; testar `VK_EXT_provoking_vertex` + `extendedDynamicState3ProvokingVertexMode=true`), `extendedDynamicState3ConservativeRasterizationMode` (`arch >= 11`), `extendedDynamicState3ExtraPrimitiveOverestimationSize` (idem), `extendedDynamicState3DepthClipEnable` já true, `extendedDynamicState3LineRasterizationMode` true.
- **Solução**: no 25.x, portar/backportar o `vk_dynamic_graphics_state` + emissão por draw do main (é um conjunto grande: `panvk_cmd_draw.h`, `panvk_vX_cmd_draw.c`, `jm/panvk_vX_cmd_draw.c`, `panvk_vX_cmd_desc_state.c`); no main, testar habilitar `extendedDynamicState3ProvokingVertexMode` e `extendedDynamicState3DepthClipNegativeOneToOne` no v7 (mexer em `panvk_vX_physical_device.c`) e validar `panvk_cmd_prepare_draw_sysvals`/`pan_jm.c` (`first_provoking_vertex`, `resolved_depth_clip_negative_one_to_one`).
- **Riscos/validação**: estados dinâmicos não reemitidos (dirty tracking) causam corrupção silenciosa; usar `VK_LAYER_KHRONOS_validation` + dEQP-VK `dynamic_state.*`; validar `VK_DYNAMIC_STATE_*` com um pipeline que alterna estados a cada draw; conferir `panvk` dirty bits (`gfx_state_dirty`, `dyn_gfx_state_dirty`) e `cmdbuf->state.gfx.*`.

### `VK_EXT_vertex_input_dynamic_state`
- **Arquivos**: `panvk_vX_physical_device.c` (`.EXT_vertex_input_dynamic_state = true`, `.vertexInputDynamicState = true`), `panvk_vX_cmd_draw.c` (`panvk_per_arch(CmdBindVertexBuffers2)`: `vk_cmd_set_vertex_binding_strides`, `cmdbuf->state.gfx.vb`), `jm/panvk_vX_cmd_draw.c` (`panvk_draw_emit_attrib()` lê `struct vk_vertex_attribute_state` de `dyns->vi`; `prepare_draw_layer`/`prepare_draw`), `panvk_cmd_draw.h` (`struct vk_vertex_input_state vi` em `state.gfx.dynamic.vi`/`cmdbuf->state.gfx.vi`; `attribs_changing_on_base_instance`), `panvk_vX_cmd_buffer.c` (`cmdbuf->vk.dynamic_graphics_state.vi = &cmdbuf->state.gfx.dynamic.vi`).
- **Bloqueio**: main já true; 25.x não tem a extensão (e provavelmente os setters `vk_cmd_set_vertex_input`/`vk_vertex_input_state` já existem no runtime; falta habilitar/portar o consumo no draw). `panvk_draw_emit_attrib` já recebe `attrib_info` dinâmico no JM.
- **Solução**: no main, apenas manter; no 25.x, backportar o uso de `dyns->vi` no JM/CSF e habilitar a feature; garantir que `CmdBindVertexBuffers2` com `pSizes`/`pStrides` dinâmicos invalide os descritores (`gfx_state_set_dirty(cmdbuf, VB)`/`ATTRIBS`).
- **Riscos/validação**: descritores de atributo emitidos com stride/offset antigos (cache de `draw->vs.attributes`/`attribute_bufs`); validar `dEQP-VK.pipeline.*vertex_input*`, `dEQP-VK.dynamic_state.*`, e alternar `VkVertexInputAttributeDescription`/`VkVertexInputBindingDescription` via `vkCmdSetVertexInputEXT`/`vkCmdSetVertexInput`; `VK_LAYER_KHRONOS_validation` checa inconsistências.

### `VK_EXT_primitive_topology_list_restart`
- **Arquivos**: `panvk_vX_physical_device.c` (`.EXT_primitive_topology_list_restart = true`, `.primitiveTopologyListRestart = true`, `.primitiveTopologyPatchListRestart = false`), `panvk_vX_cmd_draw.c` (lookup de `draw.prim`, `restart_enable`, `index.index_size`), `jm/panvk_vX_cmd_draw.c`/`pan_jm.c` (emissão `MALI_PRIMITIVE.primitive_restart`, `primitive_restart_index`, `index_count`), `panvk_vX_cmd_buffer.c` (estado de index buffer).
- **Bloqueio**: main já true; o Panfrost tem `caps->primitive_restart = true` e `primitive_restart_fixed_index = true`; no v7 o restart é expresso no descritor `PRIMITIVE` (`Primitive restart`/`Primitive Restart Index` em `v7.xml`). Em 25.x a extensão não está na tabela (adicionar).
- **Solução**: habilitar a feature; garantir que `restart_enable` também seja aplicado a listas (`VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST`/`LINE_LIST`/`POINT_LIST`?) — list restart só vale para listas (`*_LIST`), não para strips (strips já têm restart); o Panfrost já trata restart para strips via `primitive_restart`; para listas o frontend Vulkan valida a contagem e o driver só precisa aceitar o restart (index buffer com restart index no meio de uma lista é semanticamente ignorado/termina primitiva? Na spec, list restart "ends the current primitive and starts a new one" para listas — na verdade para listas, restart index é simplesmente ignorado entre primitivas; o comportamento de "reiniciar" listas é o mesmo de terminar a lista; validar com CTS).
- **Riscos/validação**: contagem de primitivas/índices e `primitive_restart_index` default (`0xFFFF`/`0xFFFFFFFF`) no v7; validar `dEQP-VK.draw.*restart*` e `dEQP-VK.pipeline.*topology*`; `PANVK_DEBUG=cs,sync` + `dmesg`.

### `VK_EXT_transform_feedback`
- **Arquivos**: `panvk_vX_physical_device.c` (adicionar `.EXT_transform_feedback` na tabela de extensões; `get_physical_device_features`: `VkPhysicalDeviceTransformFeedbackFeaturesEXT { transformFeedback, geometryStreams }`; `VkPhysicalDeviceTransformFeedbackPropertiesEXT` em `get_physical_device_properties`: `maxTransformFeedbackStreams`, `maxTransformFeedbackBuffers`, `maxTransformFeedbackBufferSize`, `maxTransformFeedbackStreamDataSize`, `maxTransformFeedbackBufferDataSize`, `maxTransformFeedbackBufferDataStride`, `transformFeedbackQueries`, `transformFeedbackStreamsLinesTriangles`, `transformFeedbackRasterizationStreamSelect`, `transformFeedbackDraw`), `src/panfrost/vulkan/panvk_vX_cmd_draw.c`/`jm/panvk_vX_cmd_draw.c` (`CmdBindTransformFeedbackBuffersEXT`, `CmdBeginTransformFeedbackEXT`, `CmdEndTransformFeedbackEXT`, `CmdDrawIndirectByteCountEXT` — dispatch/commands em `panvk_cmd_buffer`/`panvk_cmd_draw.h`), `src/panfrost/vulkan/panvk_vX_shader.c` (`poly_nir_lower_gs` já suporta `gs->xfb_info`; `poly_xfb_vertex_copy_in_strip` em `src/poly/cl/geometry.cl`), `src/poly/nir/poly_nir_lower_gs.c` (`create_pre_gs` para offsets/contadores/`xfb_verts`), `src/panfrost/libpan/geometry.cl` (helpers CL, hoje `#if PAN_ARCH >= 10` — para o v7 será preciso compilar/dispatchar via `panlib` JM ou fazer o setup no host/CPU), `src/panfrost/vulkan/jm/panvk_vX_cmd_draw.c` (já tem `panlib_draw_indirect_helper`/indexed para JM, mas não GS).
- **Bloqueio**: em main, `VK_EXT_transform_feedback` **não está na tabela** de extensões; só existe `panvk_enable_gs_xfb` (drirc) que anuncia `geometryShader`/propriedades e `poly` já compila com XFB, mas o draw path GS só existe no **CSF** (`csf/panvk_vX_cmd_draw.c:launch_gs`), não no JM (v7). Além disso `panlib_gs_setup_indirect`/`panlib_unroll_restart` em `libpan/geometry.cl` estão sob `#if PAN_ARCH >= 10`. No v7, `CmdDrawIndirectByteCountEXT`/indirect dependem de helper compute ou readback (ver A3.4).
- **Solução**:
  1. habilitar extensão/features/properties e os comandos em `panvk` (estado de XFB em `panvk_cmd_draw.h`: buffers, offsets, strides, stream, `xfb_info`);
  2. portar `launch_gs()` do CSF para `jm/panvk_vX_cmd_draw.c`, usando `poly` NIR (já arch-independent) e o `panlib` JM (`panlib_1d_with_jm_deps`, `PANLIB_BARRIER_JM_*`); para setup indireto no JM, ou adaptar `panlib_gs_setup_indirect` para `PAN_ARCH == 7` (ele usa `poly_heap_alloc`/`poly_gs_setup_indirect` genéricos; o problema é o dispatch/descriptor patching), ou fazer o setup no host para draws diretos (contagens estáticas/`poly_geometry_params_set_draw`) e usar readback para indiretos;
  3. XFB: `poly_nir_lower_gs` já gera as variantes `count`/`pre`/`rast` e `poly_xfb_vertex_copy_in_strip`; no JM, os buffers XFB são escritos via `store_global` (compute/rast VS) e contabilizados nos contadores de query; alinhar `panvk_cmd_draw.h`/query pool (`VK_QUERY_TYPE_TRANSFORM_FEEDBACK_STREAM_EXT`);
  4. validar com `dEQP-VK.transform_feedback.*`; testar GL->VK via ANGLE (`deqp-panvk-angle.toml` em `src/panfrost/ci/` já usa ANGLE, que exige XFB ou `vertexPipelineStoresAndAtomics`).
- **Riscos**: sincronização de escritas XFB (store_global) com leituras após o command buffer (barreiras/`panvk` memory barriers); offsets/contadores em GPU (pre-GS compute) e condição de corrida entre invocações (prefix sum quando `count_words > 0`); estouro de buffer (`xfb_overflow`/queries); coerência de cache (Bifrost JM usa `PANLIB_BARRIER_JM_*`); validar com `VK_LAYER_KHRONOS_validation`, `PANVK_DEBUG=sync,cs`, `dmesg`.

### `VK_EXT_custom_border_color` e `customBorderColorWithoutFormat`
- **Arquivos**: `panvk_vX_physical_device.c` (`.EXT_custom_border_color = true`, `.EXT_border_color_swizzle = true`, `.borderColorSwizzle = true`, `.borderColorSwizzleFromImage = true`, `.customBorderColors = true`, `.customBorderColorWithoutFormat = PAN_ARCH != 7`), `panvk_vX_sampler.c` (`panvk_afbc_reswizzle_border_color()` sob `#if PAN_ARCH == 7`, chamada em `CreateSampler`; `panvk_sampler_fill_desc` com `border_color_r/g/b/a`), `panvk_vX_image_view.c` (`#if PAN_ARCH == 7` `GENX(pan_texture_afbc_reswizzle)(&pview)`), `src/gallium/drivers/panfrost/pan_screen.c` (`caps->texture_border_color_quirk = dev->arch == 7 ... PIPE_QUIRK_TEXTURE_BORDER_COLOR_SWIZZLE_FREEDRENO`), `src/panfrost/lib/pan_texture.c`/`pan_afbc.c` (reswizzle).
- **Bloqueio**: o v7 restringe a ordem de componentes com AFBC BGR; o PanVK compõe swizzle de textura + swizzle de formato e precisa do formato para pré-swizzlear a border color (comentário em `panvk_vX_physical_device.c:629-637`: "v7 doesn't support AFBC(BGR)... we need to know the format when preparing the border color"). Por isso `customBorderColors = true`, mas `customBorderColorWithoutFormat = false` no v7. Em 25.0: `.customBorderColors = true`, `.customBorderColorWithoutFormat = arch != 7` (mesma lógica).
- **Solução**: manter `customBorderColors=true` (já funciona). Para habilitar `customBorderColorWithoutFormat=true` no v7: (a) tornar o descritor de sampler independente do formato, aplicando o reswizzle AFBC BGR no momento da emissão/binding da view (ex.: emitir dois descritores de sampler ou aplicar o swizzle no shader/NIR `pan_nir_lower_tex` usando o swizzle da view), ou (b) desabilitar AFBC para imagens BGR quando `customBorderColorWithoutFormat` estiver em uso (fallback linear; perde compressão, mas é correto e simples), ou (c) detectar no `panvk_vX_sampler.c`/`panvk_vX_image_view.c` o par (sampler sem formato, view AFBC BGR) e forçar view linear. A opção (b)/(c) é a de menor risco; (a) é a ideal.
- **Riscos/validação**: cor de borda trocada em canais R/B em imagens AFBC BGR (bug silencioso); validar `dEQP-VK.texture.*border_color*` (com e sem `customBorderColorWithoutFormat`), `dEQP-VK.pipeline.*border*`; capturar screenshot com borda e textura BGR AFBC; `PANVK_DEBUG=noafbc` para comparar.

### `VK_EXT_sampler_filter_minmax`
- **Arquivos**: `panvk_vX_physical_device.c` (`.EXT_sampler_filter_minmax = PAN_ARCH >= 10`, `.samplerFilterMinmax = PAN_ARCH >= 10`, propriedades `.filterMinmaxSingleComponentFormats = PAN_ARCH >= 10`, `.filterMinmaxImageComponentMapping = PAN_ARCH >= 10`), `panvk_vX_sampler.c` (`panvk_translate_reduction_mode()` e `cfg.reduction_mode` só sob `#if PAN_ARCH >= 10`), `src/panfrost/genxml/v7.xml` vs `v10.xml` (campo `Reduction mode` no `SAMPLER` só existe no v10.xml), `src/panfrost/compiler/pan_nir_lower_tex.c` (não há lowering de min/max).
- **Bloqueio**: o descritor de sampler Bifrost v7 não tem campo de redução; não há como configurar min/max em hardware. `VK_EXT_sampler_filter_minmax` exige `VK_SAMPLER_REDUCTION_MODE_MIN/MAX` para todas as amostragens (inclusive aniso/mip); implementar corretamente exige especular no shader (transformar `tex` em múltiplos fetches + min/max) e conhecer o sampler/reduction mode em tempo de compilação ou emitir código parametrizado por push constants/descriptor.
- **Solução (se priorizado)**: emular no NIR (`pan_nir_lower_tex.c`/novo passe PanVK) para `nir_tex_instr` com `sampler` cujo `reduction_mode` é MIN/MAX: emitir `texel_fetch`/`tex` com offsets no footprint do filtro (2x2 para bilinear, 2x2x2 para trilinear) e combinar com `fmin`/`fmax`; requer (a) propagar o reduction mode do sampler para o shader (pipeline key/especialização ou push constant), (b) lidar com `SPARSE`/aniso/mip levels, (c) `filterMinmaxSingleComponentFormats=true` apenas para formatos suportados. Complexidade alta; impacto baixo/médio (poucos emuladores/DXVK usam reduction mode; DXVK usa `VK_KHR_sampler_mirror_clamp_to_edge` e linear/nearest, não minmax).
- **Riscos/validação**: cor errada em mip/aniso; custo de banda (4-8 fetches por amostra); validar `dEQP-VK.sampler.*reduction*`/`dEQP-VK.texture.filtering.*` se habilitar; caso contrário, manter desabilitado e documentar (é o que o upstream faz).

---

## Fase B3 — Descriptors, Formatos e Sincronização na Bifrost v7

### `VK_EXT_descriptor_indexing` (parcial/emulado)
- **Arquivos**: `src/panfrost/vulkan/panvk_vX_physical_device.c` (features: `.descriptorIndexing = PAN_ARCH >= 9` com comentário "In theory, update-after-bind is supported on bifrost, but the descriptor limits would be too low for the descriptorIndexing feature"; non-uniform bits `true` em todos os arch; UAB bits `PAN_ARCH >= 9`; `EXT_descriptor_indexing = PAN_ARCH >= 9`; propriedades `maxPerStageDescriptorUpdateAfterBind*`/`maxUpdateAfterBindDescriptorsInAllPools`/`maxDescriptorSetUpdateAfterBind*` = `PAN_ARCH >= 9 ? ... : 0`), `panvk_descriptor_set_layout.h` (`MAX_SETS 7`; v7 `< 9`: `MAX_PER_SET_SAMPLERS UINT16_MAX`, `MAX_PER_SET_SAMPLED_IMAGES UINT16_MAX`, `MAX_PER_SET_UNIFORM_BUFFERS (UINT8_MAX - 32) = 223`, `MAX_PER_SET_STORAGE_BUFFERS (1 << 12)`, `MAX_PER_SET_STORAGE_IMAGES (1 << 8)`), `panvk_shader.h` (v7 `< 9`: `MAX_PER_STAGE_SAMPLED_IMAGES 256`, `MAX_PER_STAGE_SAMPLERS 128`, `MAX_PER_STAGE_UNIFORM_BUFFERS 223`, `MAX_PER_STAGE_STORAGE_BUFFERS 64`, `MAX_PER_STAGE_STORAGE_IMAGES 32`), `panvk_vX_descriptor_set.c` (`descriptor_set_write`, `AllocateDescriptorSets`, `PANVK_DESCRIPTOR_SIZE 32`, `PAN_ARCH < 9 ? 1 : 0` slot extra para dynamic/UBO), `panvk_vX_cmd_desc_state.c` (`cmd_prepare_shader_desc_tables`, `cmd_prepare_shader_res_table`, `cmd_prepare_dyn_ssbos`, `panvk_cmd_fill_dyn_ubos` — agrega descritores de todos os sets em tabelas por tipo no draw/dispatch), `panvk_vX_shader.c` (`panvk_lower_non_uniform()`: roda em todos os arch; para `PAN_ARCH < 9` inclui `nir_lower_non_uniform_texture_offset_access`; chama `nir_opt_non_uniform_access` + `nir_lower_non_uniform_access`), `panvk_vX_nir_lower_descriptors.c` (`panvk_per_arch(nir_lower_descriptors)`: `vulkan_resource_index`/`vulkan_resource_reindex`).
- **Bloqueio**: o v7 já tem toda a maquinaria de non-uniform indexing (lowering NIR + agregação por draw); o gate é `descriptorIndexing = PAN_ARCH >= 9` por causa dos **limites de update-after-bind** (propriedades UAB) e do custo de agregação. O comentário do próprio Mesa diz que update-after-bind funcionaria "in theory" no Bifrost, mas os limites são baixos.
- **Solução (parcial, sem update-after-bind)**:
  1. habilitar `.descriptorIndexing = true` e `.EXT_descriptor_indexing = true` no v7; manter as features UAB (`descriptorBinding*UpdateAfterBind`) false e as propriedades UAB em 0 (ou nos valores de software se a spec/CTS exigir mínimos; verifique no validation layer/CTS quais mínimos se aplicam a `VkPhysicalDeviceDescriptorIndexingProperties` — a spec exige mínimos para várias propriedades, como `maxPerStageDescriptorUpdateAfterBindSamplers` etc.; se exigir, será necessário aumentar os limites de software e o custo de agregação, ou habilitar somente `descriptorIndexing` com as propriedades UAB "grandes" apenas no papel — não recomendado sem implementar);
  2. manter `descriptorBindingPartiallyBound`, `descriptorBindingVariableDescriptorCount`, `runtimeDescriptorArray` (no main já `true`) e as non-uniform features (já `true`); para `variableDescriptorCount`/`runtimeDescriptorArray`, o `panvk_vX_descriptor_set.c` precisa dimensionar os sets por criação (validar com CTS);
  3. testar custo de agregação: `cmd_prepare_shader_desc_tables()` copia/emite tabelas por draw; com muitos descritores, `MAX_SETS 7` e `MAX_PER_STAGE_*` podem limitar performance; meça com jogos/emuladores a 800x600;
  4. se o CTS falhar por limites, documente o gate e exponha apenas por `PANVK_DEBUG`/drirc (feature flag de desenvolvimento).
- **Riscos/validação**: bounds de descritor (non-uniform index fora do range → leitura de descritor inválida, GPU fault), `descriptorBindingPartiallyBound` com descritores nulos (precisa de `nullDescriptor`? no v7 `robustness2.nullDescriptor=false` — validar o que acontece com índice de descritor não escrito), `variableDescriptorCount` com `MAX_PER_SET_*`; validar com `dEQP-VK.descriptor_indexing.*`, `dEQP-VK.binding_model.*`, `dEQP-VK.api.descriptor_pool.*`, `VK_LAYER_KHRONOS_validation`; `PANVK_DEBUG=sync,nir`; `dmesg` para `DATA_INVALID_FAULT` (descritor fora do pool).

### `panvk_descriptor_set.c`, `panvk_cmd_draw.c` e formatos comprimidos/profundidade
- **Arquivos**:
  - `panvk_vX_descriptor_set.c` (`descriptor_set_write`, `UpdateDescriptorSets`, `AllocateDescriptorSets`, `descriptor_set_write_template`; layout `PAN_ARCH < 9 ? 1 : 0` slot extra; texturas AFBC com múltiplos descritores por view quando `panvk_image_get_tex_count(PAN_ARCH, fmt)` > 1, ex. multi-planar/AFBC);
  - `panvk_vX_descriptor_set_layout.c` (tabelas UBO/SSBO, `MAX_PER_SET_*`);
  - `panvk_vX_image_view.c` (`#if PAN_ARCH == 7` `GENX(pan_texture_afbc_reswizzle)`; swizzle R001 para depth/stencil; `panvk_image_depth_only_pfmt`);
  - `panvk_image.c` (`arch <= 7`: mutable format + AFBC desabilitado — "Can't do AFBC on v7- if mutable format is requested"; YUV/AFBC; `panvk_image_get_tex_count`);
  - `src/panfrost/lib/pan_format.c` (tabela de formatos; `R10G10B10A2_UINT`, `Z32_FLOAT` etc.), `src/gallium/drivers/panfrost/pan_resource.c:567` (GL: `dev->arch <= 7 && fmt == PIPE_FORMAT_Z32_FLOAT` rejeita AFBC por overlap AFBC-ZS/S no v7), `src/panfrost/vulkan/panvk_vX_sampler.c` (border color reswizzle v7), `panvk_vX_physical_device.c` (`get_image_format_properties`/`get_image_plane_format_features`: `VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_FILTER_MINMAX_BIT` só `arch >= 10`; `STORAGE_IMAGE_ATOMIC_BIT`; `COLOR_ATTACHMENT_BLEND_BIT`; etc.).
- **Bloqueios/limitações do v7**:
  - AFBC: `VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT` + AFBC indisponível no v7 (`panvk_image.c` arch <= 7); `customBorderColorWithoutFormat` false (borda BGR); `pan_format_is_yuv`/multi-planar AFBC desabilitado; `Z32_FLOAT` AFBC desabilitado no GL por overlap com S8 (`pan_resource.c`); `panvk` tem lógica equivalente na tabela de formatos/AFBC;
  - `filterMinmax` (feature de formato `SAMPLED_IMAGE_FILTER_MINMAX_BIT`) só `arch >= 10` — coerente com B2;
  - `STORAGE_IMAGE_ATOMIC_BIT`/formats: `get_image_plane_format_features` no main habilita `STORAGE_IMAGE_ATOMIC_BIT` se `pan_format_supports_atomics`/`arch >= ...` (verificar v7: Bifrost suporta atomics de imagem 32-bit? `pan_format.c` tem flags `IB` para formatos atomic/blend; validar);
  - swizzle de borda AFBC BGR no v7 (B2);
  - `Z32_FLOAT` com depth: `panvk_image_depth_only_pfmt`/`panvk_vX_image_view.c` depth/stencil swizzle R001; validar depth compare (`VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_DEPTH_COMPARISON_BIT`).
- **Solução**: para "formatos comprimidos/profundidade" o trabalho é (a) auditar `get_image_format_properties`/`get_image_plane_format_features` e `pan_format.c` no v7 para garantir as features de formato corretas (depth comparison, color attachment blend, storage image atomic, filter minmax só se emulado); (b) se quiser AFBC + mutable format no v7, implementar reswizzle por view (como `panvk_afbc_reswizzle_border_color` faz para borda) ou aceitar fallback linear quando `MUTABLE_FORMAT`; (c) para `Z32_FLOAT` AFBC no v7, manter linear (não é bloqueio funcional, só perda de compressão; ver `pan_resource.c:567`); (d) corrigir `descriptor_set_write` para counts de textura em AFBC/multi-planar (já usa `panvk_image_get_tex_count(PAN_ARCH, ...)`); (e) validar `dEQP-VK.image.*`, `dEQP-VK.texture.*`, `dEQP-VK.format.*`.
- **Riscos**: AFBC+formato mutável/swizzle errado → imagem corrompida (não dá GPU fault; bug visual); depth compare errado → sombras/z-fighting; `VK_FORMAT_FEATURE_2_FILTER_MINMAX` sem implementação → CTS falha; validar com screenshots e `PANVK_DEBUG=noafbc` como comparação.

### `VK_KHR_dynamic_rendering` / `VK_KHR_synchronization2` e promoção de `apiVersion`
- **Arquivos**: `panvk_vX_physical_device.c` (`.KHR_dynamic_rendering = true`, `.KHR_dynamic_rendering_local_read = true`, `.KHR_synchronization2 = true`, `.dynamicRendering = true`, `.synchronization2 = true`; `get_api_version()`), `panvk_physical_device.c` (comum: `queueCount = arch >= 10 ? 2 : 1`; timeline semaphore/syncobj `arch >= 10`; `vk_physical_device_init`), `panvk_vX_cmd_buffer.c` (barreiras/pipeline stages, dynamic rendering begin/end, `vk_cmd_...`), `panvk_cmd_draw.h` (estado de render pass dinâmico), `panvk_vX_cmd_draw.c` (`cmd_init_render_state`, `cmd_select_tile_size`, carga/store de attachments), `panvk_queue.h`/`panvk_vX_gpu_queue.c` (submissão, timeline semaphores), `vk_synchronization2` (runtime `src/vulkan/runtime/vk_queue.c` etc.).
- **Bloqueio**: em main e 25.0 `KHR_dynamic_rendering`/`KHR_synchronization2` já são `true` no v7; `dynamicRendering`/`synchronization2` core features também `true` no 25.0 (mas `apiVersion` 1.0 no 25.0, então só via extensões; no main `apiVersion` 1.3 para v7). Não há gate de HW para dynamic rendering/sync2 no v7. `queueCount = 1` no v7 (JM) — limitação real de filas (não é bloqueio para DXVK/emuladores, que usam 1 fila gráfica).
- **Solução**: (a) se em 25.x, promover `get_vk_version` para 1.3 (ou habilitar 1.1/1.2/1.3 incrementalmente) seguindo o main, garantindo que as features/limites obrigatórios de cada versão estejam presentes (1.1: `storageBuffer16BitAccess`, `uniformAndStorageBuffer16BitAccess`, `multiview`, `samplerYcbcrConversion`, `variablePointers*`, `shaderDrawParameters`; 1.2: `samplerMirrorClampToEdge`, `drawIndirectCount`?? — no main `drawIndirectCount=false` para v7 mesmo com API 1.3, então a versão é anunciada com features opcionais; valide com `VK_LAYER_KHRONOS_validation` e `vulkaninfo`, e confira a spec do loader/validation para os requisitos de versão); (b) validar `VK_KHR_dynamic_rendering` com `VK_KHR_dynamic_rendering_local_read` e `VK_EXT_dynamic_rendering_unused_attachments` no v7 (o `panvk` já tem `dynamicRenderingUnusedAttachments=true`); (c) synchronization2: revisar mapeamento de `VkPipelineStageFlags2`/`VkAccessFlags2` para os bits de barreira do PanVK (`panvk_vX_cmd_buffer.c`/`panvk_cmd_ts.h`), garantindo que `VK_PIPELINE_STAGE_2_*` não suportados sejam tratados; (d) validar com **synchronization validation** da validation layer e dEQP-VK `synchronization.*`.
- **Riscos**: promover `apiVersion` sem todos os requisitos pode quebrar apps que confiam em features/limites core; sync2 mal mapeado causa hazards (corrupção silenciosa); `queueCount=1` pode fazer apps que pedem 2 filas falharem (mas isso é limitação do JM; mantenha 1 e valide）； `VK_LAYER_KHRONOS_validation`, `dEQP-VK.synchronization.*`, `dEQP-VK.api.*`; `PANVK_DEBUG=sync,cs`; `dmesg`.

---

## Fase B4 — Loop de Teste Automatizado e Depuração Vulkan

### B4.1 ICD e execução isolada

```sh
# localize o JSON do ICD gerado pelo build
find build -name 'panvk_icd*.json'
export VK_ICD_FILENAMES=$PWD/build/src/panfrost/vulkan/panvk_icd.aarch64.json   # ajuste o nome
# (loaders novos também aceitam VK_DRIVER_FILES)
export VK_LOADER_DEBUG=all   # se o loader não achar o ICD
meson devenv -C build vulkaninfo --summary
meson devenv -C build vulkaninfo | grep -E "apiVersion|VK_KHR_|VK_EXT_" | head -80
```

- Se o build usa `meson devenv`, ele já configura `VK_ICD_FILENAMES`/bibliotecas; caso contrário, aponte o JSON manualmente. `VK_LOADER_DEBUG=all` mostra qual ICD foi carregado e por quê.
- `VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation` (instale `vulkan-validationlayers` do sistema); `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT` (ou `VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT=1`, conforme a versão do loader) para sync validation; `VK_DEBUG_UTILS_MESSAGE_SEVERITY_*` / `VK_DEBUG_UTILS_MESSAGE_TYPE_*` para filtrar mensagens.
- `vulkaninfo --summary` (versão do ICD, deviceName, driverInfo, extensões/features); `vulkaninfo | grep -A4 ...` para checar cada feature que você ligou em B1/B2/B3.

### B4.2 Flags de depuração PanVK

- `PANVK_DEBUG` (`src/panfrost/vulkan/panvk_instance.c`): `startup` (log de inicialização), `nir` (dump NIR), `trace` (tracepoints/perfetto), `sync` (sincroniza jobs/faults), `noafbc`, `linear`, `dump` (dump de memória), `cs` (checks de command stream), `copy_gfx`, `force_simultaneous`, `implicit_others_inv`, `force_blackhole`, `wsi_no_afbc`, `no_wb_mmap`, `no_user_mmap_sync`, `cached_before_coherent`, `no_extended_va_range`, `hsr_prepass`, `no_crc`.
- `PANVK_DEBUG=startup,sync,cs,nir` é o combo de investigação; `PANVK_DEBUG=noafbc,linear` para descartar bugs de AFBC/formato; `PANVK_DEBUG=sync` + `dmesg -wT` para atribuir um GPU fault a um job/comando.
- O compilador Bifrost usado pelo PanVK é o mesmo (`BIFROST_MESA_DEBUG=shaders,verbose,shaderdb,statsfull,novalidate,noidvs`, `BIFROST_MESA_DUMP_DIR`), então os mesmos flags de A4 valem para VK.

### B4.3 Testes e análise de falhas

- **dEQP-VK** (mustpass `vk-main`; builds com `--deqp-caselist-file`): rode primeiro `dEQP-VK.api.*`, `dEQP-VK.pipeline.*`, depois os alvos:
  - `dEQP-VK.dynamic_state.*` (B2);
  - `dEQP-VK.pipeline.*vertex_input*`, `dEQP-VK.draw.*` (B2);
  - `dEQP-VK.transform_feedback.*` (B2, se XFB habilitado);
  - `dEQP-VK.descriptor_indexing.*`, `dEQP-VK.binding_model.*` (B3);
  - `dEQP-VK.synchronization.*`, `dEQP-VK.synchronization2.*`, `dEQP-VK.api.command_buffers.*` (B3);
  - `dEQP-VK.texture.*`, `dEQP-VK.image.*`, `dEQP-VK.format.*` (formatos/AFBC);
  - `dEQP-VK.robustness.*` (se `robustness2` for habilitado).
  - Panfrost CI: `src/panfrost/ci/deqp-panfrost-g52-vk.toml`, `src/panfrost/ci/panvk-skips.txt`, `panvk-flakes.txt`, `panfrost-g52-fails.txt`; use como baseline de regressão.
- **Análise de fault no kernel**: `dmesg -wT | grep -iE "panfrost|js fault|mmu|DATA_INVALID_FAULT|INSTR_INVALID_FAULT|TRANSLATION_FAULT|gpu fault"`. No JM/mainline, `js fault`/`DATA_INVALID_FAULT` indica job/descritor inválido (endereço de BO, descritor de sampler/atributo, draw out-of-bounds); correlacione com `PANVK_DEBUG=sync` e `trace`; se houver `MMU fault`/`TRANSLATION_FAULT`, verifique VA/BO (descriptor indexing, `bufferDeviceAddress`, sparse).
- **Captura de erros de validação**: salve logs da validation layer (`VK_LAYER_KHRONOS_validation` com `VK_LAYER_REPORT_FLAGS=error`/`info`) por teste; use `VK_LAYER_KHRONOS_validation` em modo "best practices" para flags de uso (não bloqueia).
- **Emuladores/DXVK**: `DXVK_LOG_LEVEL=info`/`debug` (`DXVK_LOG_PATH`), `DXVK_FILTER_DEVICE_NAME=Mali-G52`, `VK_LOADER_DEBUG=driver`; em GL→VK (ANGLE), `ANGLE_DEFAULT_PLATFORM=vulkan`; observe quais extensões/features o app consulta e compara com `vulkaninfo`; 800x600 para manter folga de banda.
- **Automação**: script por fase (ex.: `for t in A1 A2 A3; do ...`), coletando `vulkaninfo --summary`, `vulkaninfo` (extensions/features), `glxinfo -B` (para A), `dmesg` antes/depois e exit codes de dEQP/piglit; anexar `PAN_MESA_DEBUG`/`PANVK_DEBUG`/`BIFROST_MESA_DEBUG` usados.

---

## Checklist de Prompts de Seguimento

Envie um destes prompts curtos (um por vez) depois de colar os arquivos reais do seu Mesa. Para cada fase, cole os arquivos indicados para que eu gere o `.patch` contra o seu tree (em vez de adivinhar a versão).

- [ ] **A1** — "A1: coloquei `pan_screen.c`, `version.c`, `st_extensions.c` (e `pan_compiler.c`/`bifrost_compile.h`). Gere o diff mínimo para tornar `glsl_feature_level=330` default no `arch==7` e liste as caps faltantes."
- [ ] **A2** — "A2: coloquei `pan_format.c`, `pan_screen.c`, `pan_cmdstream.c`, `pan_blend_cso.c`, `pan_context.c`, `pan_jm.c`, `pan_nir_collect_varyings.c`. Gere os patches de `ARB_texture_rgb10_a2ui`, `ARB_vertex_type_2_10_10_10_rev`, `ARB_timer_query` e `gl_ClipDistance`."
- [ ] **A3** — "A3: coloquei `pan_shader.c`, `pan_context.c`, `pan_context.h`, `pan_cmdstream.c`, `pan_job.c`, `pan_jm.c`, `pan_jm.h`, `pan_screen.c` e (se houver) `src/poly/`. Gere o patch de integração do GS via `poly_nir_lower_gs` + compute job (sem indirect HW no v7)."
- [ ] **A3.1** — "A3.1: meu Mesa não tem `src/poly/`. Coloquei `pan_shader.c`/`pan_cmdstream.c`/`pan_screen.c`; gere um plano/patches para portar `poly` ou implementar GS estático mínimo."
- [ ] **A4** — "A4: coloquei o `meson.build`/ambiente. Gere os scripts de teste e o comando de build/execução isolada (`LIBGL_DRIVERS_PATH`, `PAN_MESA_DEBUG=gl3,sync`, `BIFROST_MESA_DEBUG`)."
- [ ] **B1** — "B1: coloquei `panvk_vX_physical_device.c` (ou `panvk_physical_device.c` 25.x), `panvk_physical_device.c` e `panvk_descriptor_set_layout.h`/`panvk_shader.h`. Gere a tabela de gates v7 e o diff para promover API/features seguras."
- [ ] **B2** — "B2: coloquei `panvk_vX_physical_device.c`, `panvk_vX_cmd_draw.c`, `panvk_cmd_draw.h`, `jm/panvk_vX_cmd_draw.c` (e `panvk_vX_sampler.c`). Gere os patches de dynamic state/vertex input/primitive restart e do XFB (com `poly`)."
- [ ] **B2.1** — "B2.1: coloquei `panvk_vX_sampler.c`, `panvk_vX_image_view.c`, `panvk_physical_device.c`. Gere o patch de `customBorderColorWithoutFormat` no v7 (workaround AFBC BGR)."
- [ ] **B3** — "B3: coloquei `panvk_vX_descriptor_set.c`, `panvk_vX_descriptor_set_layout.c`, `panvk_vX_cmd_desc_state.c`, `panvk_vX_shader.c`, `panvk_vX_image_view.c`, `panvk_image.c`. Gere o patch de `descriptor_indexing` parcial (sem UAB) e a auditoria de formatos/depth."
- [ ] **B3.1** — "B3.1: coloquei `panvk_vX_physical_device.c`/`panvk_cmd_buffer.c`/`panvk_queue.h`. Gere o diff de promoção de `apiVersion` (1.1/1.2/1.3) + validação de `synchronization2`/`dynamic_rendering` no v7."
- [ ] **B4** — "B4: gere o script de validação VK com `VK_ICD_FILENAMES`, `VK_LAYER_KHRONOS_validation`, `vulkaninfo`, filtros de dEQP-VK e coleta de `dmesg`/`PANVK_DEBUG`."
