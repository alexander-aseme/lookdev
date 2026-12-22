# Lookdev

A stylized look-development tool: load a 3D model, light it, and switch between
rendering styles (toon, halftone, a comic-book "ink and dots" look, sketch, …),
natively or in the browser.

C++20 · OpenGL 3.3 / WebGL 2 · GLFW · Dear ImGui · cgltf · glm · Emscripten

## Status

**Day 1 (done):** glTF/GLB loading (positions, normals, UVs, base color factor and
texture, node transforms), orbit camera, model transform sliders, Blinn-Phong
reference shading with ACES tone mapping, debug views (base color, normals, UVs),
drag-and-drop, shader hot reload.

Next: transform gizmos (ImGuizmo), PBR reference mode, then the stylized styles.

## Build (native)

```
cmake -S . -B build
cmake --build build --config Release
build/Release/lookdev.exe [model.glb | torus | cube] [--mode lit|basecolor|normals|uvs] [--screenshot out.png]
```

## Build (web)

Needs the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) activated.

```
emcmake cmake -S . -B build-web
cmake --build build-web
python -m http.server -d build-web   # then open http://localhost:8000/lookdev.html
```

## Controls

Left drag: orbit · Right/middle drag: pan · Wheel: zoom · F: frame model · R: reload shaders

Shaders live in `assets/shaders/` and reload live with R, so styles can be tuned
without rebuilding.

## Layout

```
src/main.cpp              window, ImGui panel, frame loop
src/render/               GL platform header, shader loading
src/scene/                meshes and built-in shapes, glTF loader, orbit camera
assets/shaders/           GLSL (no #version line; prepended per platform)
tests/data/               small hand-made glTF files for loader checks
external/glad/            GL 3.3 loader (desktop only)
```
