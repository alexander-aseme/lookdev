#include "scene/gltf_loader.h"

#include <cstring>
#include <filesystem>
#include <map>

#include <cgltf.h>
#include <glm/gtc/type_ptr.hpp>
#include <stb_image.h>

namespace scene {
namespace {

// Uploads an RGBA8 image with mipmaps. Color maps are sRGB; data maps (metal/rough) are linear.
GLuint uploadTexture(const unsigned char* pixels, int w, int h, bool srgb) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

// Decodes a glTF image, either embedded in a buffer view (.glb, data URI) or
// a file next to the .gltf. Returns 0 if it can't be read.
GLuint loadImage(const cgltf_image* img, const std::filesystem::path& baseDir, bool srgb) {
    int w = 0, h = 0, comp = 0;
    unsigned char* pixels = nullptr;
    if (img->buffer_view && img->buffer_view->buffer->data) {
        const auto* bv = img->buffer_view;
        const auto* bytes = static_cast<const unsigned char*>(bv->buffer->data) + bv->offset;
        pixels = stbi_load_from_memory(bytes, int(bv->size), &w, &h, &comp, 4);
    } else if (img->uri && std::strncmp(img->uri, "data:", 5) != 0) {
        std::string uri = img->uri;
        cgltf_decode_uri(uri.data());  // "%20" -> " " etc.
        uri.resize(std::strlen(uri.c_str()));
        pixels = stbi_load((baseDir / uri).string().c_str(), &w, &h, &comp, 4);
    }
    if (!pixels) return 0;
    GLuint tex = uploadTexture(pixels, w, h, srgb);
    stbi_image_free(pixels);
    return tex;
}

}  // namespace

bool loadGltf(const std::string& path, Model& out, std::string& error) {
    cgltf_options options{};
    cgltf_data* data = nullptr;
    if (cgltf_parse_file(&options, path.c_str(), &data) != cgltf_result_success) {
        error = "Not a readable glTF file: " + path;
        return false;
    }
    if (cgltf_load_buffers(&options, data, path.c_str()) != cgltf_result_success) {
        error = "Could not load the model's buffers (is the .bin file next to it?)";
        cgltf_free(data);
        return false;
    }

    const std::filesystem::path baseDir = std::filesystem::path(path).parent_path();
    Model model;
    model.name = std::filesystem::path(path).filename().string();
    model.boundsMin = glm::vec3(1e30f);
    model.boundsMax = glm::vec3(-1e30f);
    // Keyed by image and color space: one image could in theory serve both roles.
    std::map<std::pair<const cgltf_image*, bool>, GLuint> imageCache;
    auto texture = [&](const cgltf_texture_view& view, bool srgb) -> GLuint {
        if (!view.texture || !view.texture->image) return 0;
        auto key = std::make_pair(static_cast<const cgltf_image*>(view.texture->image), srgb);
        auto it = imageCache.find(key);
        if (it == imageCache.end()) {
            GLuint tex = loadImage(view.texture->image, baseDir, srgb);
            if (tex) model.textures.push_back(tex);
            it = imageCache.emplace(key, tex).first;
        }
        return it->second;
    };

    std::vector<Vertex> verts;
    std::vector<uint32_t> indices;

    for (cgltf_size ni = 0; ni < data->nodes_count; ++ni) {
        const cgltf_node& node = data->nodes[ni];
        if (!node.mesh) continue;
        glm::mat4 world;
        cgltf_node_transform_world(&node, glm::value_ptr(world));

        for (cgltf_size pi = 0; pi < node.mesh->primitives_count; ++pi) {
            const cgltf_primitive& prim = node.mesh->primitives[pi];
            if (prim.type != cgltf_primitive_type_triangles) continue;

            const cgltf_accessor *pos = nullptr, *nrm = nullptr, *uv = nullptr;
            for (cgltf_size ai = 0; ai < prim.attributes_count; ++ai) {
                const auto& a = prim.attributes[ai];
                if (a.type == cgltf_attribute_type_position) pos = a.data;
                else if (a.type == cgltf_attribute_type_normal) nrm = a.data;
                else if (a.type == cgltf_attribute_type_texcoord && a.index == 0) uv = a.data;
            }
            if (!pos) continue;

            verts.assign(pos->count, Vertex{});
            for (cgltf_size i = 0; i < pos->count; ++i) {
                cgltf_accessor_read_float(pos, i, glm::value_ptr(verts[i].position), 3);
                if (nrm) cgltf_accessor_read_float(nrm, i, glm::value_ptr(verts[i].normal), 3);
                if (uv) cgltf_accessor_read_float(uv, i, glm::value_ptr(verts[i].uv), 2);
                glm::vec3 wp = glm::vec3(world * glm::vec4(verts[i].position, 1.0f));
                model.boundsMin = glm::min(model.boundsMin, wp);
                model.boundsMax = glm::max(model.boundsMax, wp);
            }

            indices.resize(prim.indices ? prim.indices->count : pos->count);
            for (cgltf_size i = 0; i < indices.size(); ++i)
                indices[i] = prim.indices ? uint32_t(cgltf_accessor_read_index(prim.indices, i)) : uint32_t(i);

            // No normals in the file: build smooth ones from the triangles.
            if (!nrm) {
                for (size_t i = 0; i + 2 < indices.size(); i += 3) {
                    Vertex &a = verts[indices[i]], &b = verts[indices[i + 1]], &c = verts[indices[i + 2]];
                    glm::vec3 n = glm::cross(b.position - a.position, c.position - a.position);
                    a.normal += n, b.normal += n, c.normal += n;
                }
                for (auto& v : verts)
                    v.normal = glm::length(v.normal) > 0.0f ? glm::normalize(v.normal) : glm::vec3(0, 1, 0);
            }

            Primitive p = uploadPrimitive(verts, indices);
            p.transform = world;
            if (const cgltf_material* mat = prim.material; mat && mat->has_pbr_metallic_roughness) {
                const auto& pbr = mat->pbr_metallic_roughness;
                p.baseColor = glm::make_vec4(pbr.base_color_factor);
                p.baseColorTexture = texture(pbr.base_color_texture, true);
                p.metallic = pbr.metallic_factor;
                p.roughness = pbr.roughness_factor;
                p.metalRoughTexture = texture(pbr.metallic_roughness_texture, false);
            }
            model.triangleCount += indices.size() / 3;
            model.primitives.push_back(p);
        }
    }
    cgltf_free(data);

    if (model.primitives.empty()) {
        model.destroy();
        error = "The file has no triangle meshes.";
        return false;
    }
    out = std::move(model);
    return true;
}

}  // namespace scene
