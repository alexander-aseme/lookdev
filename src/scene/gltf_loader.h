#pragma once
#include <string>

#include "scene/mesh.h"

namespace scene {

// Loads a .gltf (with its .bin/textures beside it) or a .glb into GPU buffers.
// Reads positions, normals, first UV set, base color factor and texture.
// On failure returns false and sets `error`; `out` is left untouched.
bool loadGltf(const std::string& path, Model& out, std::string& error);

}  // namespace scene
