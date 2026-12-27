# Limitações arquiteturais da Bifrost v7 (e do fork)

A Bifrost v7 (Mali-G52) não tem certos estágios de hardware, e o Mesa 26.3.3
não implementa outros tantos para essa arquitetura. Nada disso é "pendência do
fork": são limites de hardware/upstream. Estão listados aqui para não serem
confundidos com regressão.

## Resumo

| Recurso | Na v7 | Motivo | O que exigiria |
| --- | --- | --- | --- |
| Geometry shader (GL/Vulkan) | **não** | Bifrost v7 não tem estágio GS dedicado; Gallium `panfrost` não preenche `create_gs_state`; o pipeline de GS/tess por compute do Mesa (`src/poly`) só é usado pelo PanVK CSF (v10+) e não tem hook no Gallium `panfrost` | implementar GS→compute no Gallium (`pan_cmdstream.c`, `pan_job.c`, passes NIR de lowering do `src/poly`); ver `docs/roadmap.md` fase A3 |
| Tessellation shader | **não** | idem (sem estágio de hardware; `src/poly` só CSF) | idem |
| `VK_EXT_transform_feedback` | **não** | PanVK 26.3.3 não implementa a extensão; o XFB via compute do `src/poly` (`panvk_enable_gs_xfb` no drirc) só funciona em CSF (`PAN_ARCH >= 10`) | backport do caminho `src/poly` + drirc para a v7, ou implementação própria |
| `VK_EXT_sampler_filter_minmax` | **não** | o descritor `SAMPLER` da v7 não tem o campo `Reduction mode` (existe só no XML v10+); o bit é `PAN_ARCH >= 10` | emular min/max em NIR ou reescrever o descritor (não existe campo) |
| `customBorderColorWithoutFormat` | **não** (a extensão `VK_EXT_custom_border_color` em si é exposta: `customBorderColors=1`) | a v7 usa reswizzle AFBC BGR no border color, então a variante "sem formato" fica `PAN_ARCH != 7` | resolver o reswizzle para border color sem formato declarado |
| `shader*ArrayNonUniformIndexing` | **não** (`0`) | índice não-uniforme divergente por lane em fragment shader **colapsa para o primeiro lane do quad** na v7; indexação uniforme (push constant/uniform) funciona | lowering NIR que trate (ou replique) o índice divergente; por isso os bits ficam `PAN_ARCH >= 9` (Valhall) |
| `drawIndirectCount` / indirect draw nativo | **não** (`0`) | `PAN_GPU_SUPPORTS_DRAW_INDIRECT` é `PAN_ARCH >= 10`; no Job Manager (v7) `jm_launch_draw_indirect()` é `UNREACHABLE` e o indirect draw é resolvido na CPU | suporte de indirect draw no JM |
| LLVM no host | **dispensado** (patch 0004) | usa SPIR-V pré-compilados do `libpan`; se os `.cl` do `libpan` mudarem numa versão futura do Mesa, os `.spv` precisam ser regerados | `scripts/regen-libpan-spv.sh` (precisa de host com LLVM/Clang) |
| Conformidade Vulkan | **experimental** | o PanVK 26.3.3 ainda imprime *"not a conformant Vulkan implementation, testing use only"*; não passou no Khronos CTS | trabalho de upstream, não coberto por este fork |

## Observações por item

### Timestamp queries são de CPU

O patch 0002 instala um **fallback de CPU** para `PIPE_QUERY_TIMESTAMP`,
`TIME_ELAPSED` e `TIMESTAMP_DISJOINT` quando o kernel não fornece
`SYSTEM_TIMESTAMP_FREQUENCY` (caso do panfrost UAPI 1.2.0 do kernel 6.12).
Consequências:

- `GL_TIME_ELAPSED` mede o tempo de parede (CPU) entre `glBeginQuery` e
  `glEndQuery`, **não** o tempo exato de execução na GPU. Para profilers e
  jogos isso basta para a query não sumir; não use como medida de GPU.
- `GL_TIMESTAMP` é monotônico em nanossegundos desde o boot (`os_time_get_nano()`).
- `GL_TIMESTAMP_DISJOINT.frequency` é reportada como 1 GHz.
- Se o kernel expuser `gpu_can_query_timestamp` / `timestamp_frequency`
  (panfrost UAPI mais novo), o código volta ao caminho de GPU sozinho — o
  `pan_has_gpu_timestamps()` é checado em todos os pontos.

### Geometria: o que já existe na árvore

- Existe `MALI_JOB_TYPE_GEOMETRY` no ABI de jobs (`src/panfrost/lib/pan_jc.h`,
  marcado como não implementado) — **não** é o caminho: a Bifrost não tem GS de
  hardware.
- O Mesa 26.x tem `src/poly/` (pipeline de GS/tesselação por compute) e
  `poly_nir_lower_gs.c`, mas eles só são plugados no PanVK de CSF (Valhall,
  v10+), via drirc `panvk_enable_gs_xfb`. No Gallium `panfrost` não há hook.
  O roadmap em `docs/roadmap.md` (fase A3) descreve a arquitetura de
  GS→compute+indirect draw; ela **não** foi implementada neste fork.

### Vulkan: o que fica de fora na v7 no Mesa 26.3.3

Além da tabela acima:

- `shaderBufferInt64Atomics`, `shaderSharedInt64Atomics` = 0 (`PAN_ARCH >= 9`);
- `robustBufferAccessUpdateAfterBind` = 0 (`PAN_ARCH >= 9`);
- `maxPerStage*` / `maxPerSet*` de varias categorias são os limites do
  `MAX_PER_*` do PanVK (ver `panvk_vX_physical_device.c`), e os de
  `UpdateAfterBind` foram elevados junto com as features no patch 0003.

### Vulkan com emuladores

- O **PPSSPP 2.0.1** não tem WSI Vulkan no KMSDRM
  (`DetermineVulkanWindowSystem` só conhece X11, Wayland e Metal); para ele o
  caminho continua sendo OpenGL/GLES. Habilitar PanVK não muda isso.
- **Não foi medido** nenhum emulador/jogo Vulkan de verdade em tela (PS2,
  Switch, PSP, DXVK/Zink) com o PanVK 26.3.3 — só pipelines de teste com
  leitura de pixel de volta.
- O aviso de "not a conformant" continua; apps que checam conformidade ou que
  dependem de features fora da lista acima não vão mudar de comportamento.

### O que o fork não muda

- O compilador Bifrost/NIR, o formato de imagens e o planejador de jobs não
  foram alterados. Os patches só mexem em caps/features, queries e meson.
- A v6 (Mali-G31, RK3326/R35S) **não** recebeu as features de PanVK nem o GL
  3.3 padrão: o `arch == 6` continua com o gate
  `PAN_I_WANT_A_BROKEN_VULKAN_DRIVER` e com GL 3.1 padrão.
