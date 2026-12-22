# Lookdev

A stylized look-development tool. Load a 3D model, place it with gizmos, and
render it as a comic print, a pencil sketch, a noir ink drawing, a hologram and
more. Every look is a preset of **one layered shader**, so new looks are data,
not code: they can be tweaked live, saved as JSON, undone and compared side by side.

C++20 · OpenGL 3.3 / WebGL 2 · GLFW · Dear ImGui · ImGuizmo · cgltf · glm · nlohmann/json · Emscripten

![The ten built-in looks](docs/presets.png)

## How a look is built

Each style is a stack of layers, all driven by uniforms (`src/style/style.h`,
`assets/shaders/stylize.frag`, `assets/shaders/post.frag`):

| Layer | What it does |
|---|---|
| **Bands** | Snaps the lighting into 1–4 hard tones, antialiased with `fwidth`, optionally softened; colors from a palette or the model's own texture |
| **Pattern** | Halftone dots, lines, crosshatching or 4×4 Bayer dithering, with ink coverage driven by the light (dot *area* equals coverage) |
| **Highlights** | Hard specular blob and rim light |
| **Glow** | Fresnel emission and opacity, for see-through looks |
| **Outline** (post) | Ink lines from a Roberts cross over linear depth (relative, so line weight is distance-independent) and view-space normals; can be offset to fake misregistered printing |
| **Post** | Red/blue color shift towards the edges, paper grain, scanlines, vignette |

### Stable halftone

Where pattern cells live decides whether marks swim over a moving model. The
pattern can be placed in three spaces:

- **Screen**: fixed to pixels. Simple, but marks slide over the surface whenever anything moves.
- **Anchored** (default): cells are positioned relative to the model's projected center and scaled by its
  projected size (`referenceDistance × scale / depth`, times the DPI factor). Panning and zooming keep the
  dots locked to the model, and dot size stays consistent in screen space, which matters for a print look.
- **Object**: cells are fixed to the surface (projected along the dominant object-space normal axis).
  Fully stable under rotation, at the cost of stretching and seams on curved surfaces.

The anchored mode is the compromise most stylized games use. The remaining
artifact, marks sliding while the model *rotates*, is the next thing to solve
(see Next steps).

## Features

- glTF 2.0 / GLB loading: positions, normals (generated if missing), UVs, node hierarchy, base color and
  metallic-roughness factors and textures
- Orbit camera, framing, move/rotate/scale gizmos (W/E/R) and numeric transform fields
- Reference shading to compare against: physically based (GGX, Smith, Schlick), Blinn-Phong, base color,
  normals and UV views, with ACES tone mapping
- 10 built-in looks, all editable; save/load styles as versioned JSON (unknown or missing fields fall back to
  defaults, so old files keep loading)
- Undo/redo of style and transform edits (snapshot based, Ctrl+Z / Ctrl+Y)
- Split-screen comparison against another look or the reference shading, with a draggable divider
- Turntable with stepped rotation (12 fps, like animation "on twos")
- Shader hot reload (F5): a shader with errors keeps the last working version on screen
- Multisampled offscreen scene targets (color + normals + depth) resolved for the post pass
- Command-line rendering for docs and checks (`--style`, `--compare`, `--clean`, `--screenshot`)

![Split-screen comparison](docs/compare.png)

## Build

Native:

```
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release
build/Release/lookdev.exe            # (build/lookdev on macOS/Linux)
```

Web (needs the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) activated):

```
emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release
cmake --build build-web
python -m http.server -d build-web   # then open http://localhost:8000/lookdev.html
```

CI builds and tests on Linux, macOS and Windows, and builds the web version.

## Usage

```
lookdev [model.glb | sphere | torus | cube] [options]
  --style <name|file.json>   start with a preset or saved style
  --reference <mode>         phong, pbr, basecolor, normals, uvs
  --compare <name|reference> split screen against a preset or reference shading
  --yaw/--pitch <deg>, --zoom <factor>
  --clean                    hide the panel and gizmo
  --size <W>x<H>             window size
  --screenshot <out.png>     render, save, quit
  --export-presets <folder>  write the built-in styles as JSON and quit
```

| Input | Action |
|---|---|
| Left drag / right or middle drag / wheel | Orbit / pan / zoom |
| W / E / R | Move / rotate / scale gizmo |
| 1–9, 0 | Switch preset |
| Tab | Stylized ↔ reference shading |
| C | Split-screen compare |
| Space | Turntable |
| F | Frame the model |
| F5 | Reload shaders |
| Ctrl+Z / Ctrl+Y | Undo / redo |

Drop a `.glb` / `.gltf` on the window to open it, or a style `.json` to apply it.
Example style files are in `presets/`.

## Layout

```
src/main.cpp            frame loop, input, gizmo, actions, command line
src/app.h               app state, undoable document
src/style/              style data, presets, JSON, undo (no OpenGL: unit tested)
src/render/             GL platform header, shaders, offscreen targets, renderer
src/scene/              meshes and built-in shapes, glTF loader, orbit camera
src/ui/                 ImGui panel and split-screen overlay
assets/shaders/         GLSL (no #version line; prepended per platform)
tests/                  style tests, small hand-made glTF files
presets/                the built-in looks as JSON files
```

## Next steps

- Rotation-stable halftone: blend between pattern frames as the model turns, or anchor cells to the surface
  while keeping screen-space dot size
- Bloom for glow-heavy looks
- More layers from the reference set: wireframe, cell-noise (stained glass), glyphs (ASCII)
- GPU timer queries in the panel for a per-pass frame breakdown
