# Dark 3D lighting (open)

Races and the 3D garage render almost black. It happens with both Direct3D 12 and Vulkan.

## Settings that did not fix it

`readback_resolve` (fast, full), `render_target_path`, `gamma_render_target_as_unorm16`, `snorm16_render_target_full_range`, EDRAM clamp options, float24 depth options, `texture_3d_to_2d`, `direct_host_resolve`, `execute_unclipped_draw_vs_on_cpu`, `native_stencil_value_output` (only tried together with other changes).

## RenderDoc capture of a race frame (Direct3D 12)

| Finding | Detail |
|---|---|
| Light accumulation target is nearly black | Right after the lighting draws, before any resolve: maximum about 0.09 |
| Resolve and texture load are not the cause | They only receive near-black input |
| Lighting inputs look real | Depth, G-buffers and shadow map hold plausible values; sun colour about (3.0, 2.9, 2.6) |
| Blend, write mask, scissor | Blending off, full write mask, scissor covers the sampled pixel |
| Several light draws change nothing | Stencil test on, depth test off |
| Stencil values look inconsistent | The first light draw tests `Equal 32`, but sampled stencil beforehand holds 0, 129 and 133 |

RenderDoc's pixel debugger disagreed with the stored pixel value on this bindless backend, so its traces are not reliable here.

## Hypothesis to check next

Stencil marking, or the stencil reference, is converted wrongly, so light volumes reject pixels. Inspect the stencil clear and marking draws before the lighting pass and compare the reference and mask the game sets with what reaches Direct3D. This is **not confirmed**: the first light draw appeared to pass despite the mismatch.
