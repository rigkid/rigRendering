# rigRendering

![preview](examples/example-rendering/img/preview.png)

Backend-agnostic GPU surface / shader / blit trunk for RigKit.

- Opaque handles (`TextureHandle`, `TargetHandle`, `ShaderHandle`)
- Typed `ParamBuf` + `ShaderSource` (GLSL ES100 / GL330 + reserved SPIR-V slots)
- `IGpuBackend` seam fulfilled by **rigGL** (now) and **rigVulkan** (later - no stub)
- `SurfacePingPong`, `TextureCache`, `BlendCpu` / `BlendPass`

Zero OpenGL or Vulkan includes in this pack.

Teaching example: `examples/example-rendering` (geometry pass into a target, then `blitToScreen`).

[API/docs](https://rigkid.github.io/rigRendering/)
