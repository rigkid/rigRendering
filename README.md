# rigRendering

Backend-agnostic GPU surface / shader / blit trunk for RigKit.

- Opaque handles (`TextureHandle`, `TargetHandle`, `ShaderHandle`)
- Typed `ParamBuf` + `ShaderSource` (GLSL ES100 / GL330 + reserved SPIR-V slots)
- `IGpuBackend` seam fulfilled by **rigGL** (now) and **rigVulkan** (later - no stub)
- `SurfacePingPong`, `TextureCache`, `BlendCpu` / `BlendPass`

Zero OpenGL or Vulkan includes in this pack.

[API/docs](https://rigkid.github.io/rigRendering/)
