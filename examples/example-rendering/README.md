# example-rendering

Teaching example for **rigRendering**: a spinning triangle drawn through the backend-agnostic `IGpuBackend` seam. The app only holds opaque handles (`TargetHandle`) and a `GeometryPassDesc` (shader source, vertex attribs, `ParamBuf` uniforms). The **rigGL** leaf is the backend that runs it; swapping leaves does not touch this code.

What it shows:

1. Register **rigRendering** plus one leaf (**rigGL**) in `setup()`.
2. Fetch the active backend with `rigkit::rendering::gpuBackend(engine)`.
3. Run `runGeometryPass` into an offscreen target, then present it with `blitToScreen`.

The shader ships both GLSL ES 1.00 (Pi / GLES2) and GLSL 3.30 (desktop GL) sources; the backend picks one.

```bash
cmake -S . -B build
cmake --build build --target example-rendering
./build/bin/example-rendering
```
