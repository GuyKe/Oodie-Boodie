#include "gltf_model.h"

#define CGLTF_IMPLEMENTATION
#include "cgltf/cgltf.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include "stb/stb_image.h"

#include <glm/gtc/type_ptr.hpp>
#include <glm/geometric.hpp>
#include <utility>

namespace {
bool fail(std::string* err, const char* msg) {
    if (err) *err = msg;
    return false;
}

// Materials (colour, emissive, base-colour texture) and the decoded images they use.
bool loadMaterials(const cgltf_data* d, std::vector<GltfMaterial>& mats, std::vector<GltfImage>& images, std::string* err) {
    for (size_t m = 0; m < d->materials_count; ++m) {
        const cgltf_material& src = d->materials[m];
        GltfMaterial gm;
        gm.name = src.name ? src.name : "";
        gm.doubleSided = src.double_sided;
        if (src.has_pbr_metallic_roughness) {
            const float* c = src.pbr_metallic_roughness.base_color_factor;
            gm.baseColor = {c[0], c[1], c[2], c[3]};
        }
        float strength = src.has_emissive_strength ? src.emissive_strength.emissive_strength : 1.0f;
        gm.emissive = glm::vec3(src.emissive_factor[0], src.emissive_factor[1], src.emissive_factor[2]) * strength;
        const cgltf_texture_view& tv = src.pbr_metallic_roughness.base_color_texture;
        if (tv.texture && tv.texture->image) {
            gm.baseColorImage = (int)(tv.texture->image - d->images);
            gm.clampToEdge = tv.texture->sampler && tv.texture->sampler->wrap_s == 33071;
        }
        mats.push_back(gm);
    }
    images.resize(d->images_count);
    for (size_t i = 0; i < d->images_count; ++i) {
        bool used = false;
        for (auto& m : mats) used |= (m.baseColorImage == (int)i);
        if (!used) continue;  // e.g. a normal map: not drawn yet, do not pay to decode it
        const cgltf_image& im = d->images[i];
        if (!im.buffer_view) return fail(err, "external image URIs are not supported");
        const uint8_t* p = (const uint8_t*)im.buffer_view->buffer->data + im.buffer_view->offset;
        int w, h, c;
        uint8_t* px = stbi_load_from_memory(p, (int)im.buffer_view->size, &w, &h, &c, 4);
        if (!px) return fail(err, "texture decode failed");
        images[i].width = w;
        images[i].height = h;
        images[i].rgba.assign(px, px + (size_t)w * h * 4);
        stbi_image_free(px);
    }
    return true;
}
}  // namespace

bool loadSkinnedGlb(const uint8_t* bytes, size_t size, GltfSkinnedModel& out, std::string* err) {
    cgltf_options opt{};
    cgltf_data* d = nullptr;
    if (cgltf_parse(&opt, bytes, size, &d) != cgltf_result_success) return fail(err, "not a valid glTF/GLB file");
    struct Guard { cgltf_data* d; ~Guard() { cgltf_free(d); } } guard{d};
    if (cgltf_load_buffers(&opt, d, nullptr) != cgltf_result_success) return fail(err, "could not load GLB buffers");
    if (d->skins_count < 1) return fail(err, "model has no skin (not rigged)");

    // ---- nodes (full hierarchy, local TRS) ----
    out.nodes.resize(d->nodes_count);
    for (size_t i = 0; i < d->nodes_count; ++i) {
        const cgltf_node& n = d->nodes[i];
        GltfNode& o = out.nodes[i];
        o.name = n.name ? n.name : "";
        o.parent = n.parent ? (int)(n.parent - d->nodes) : -1;
        if (n.has_matrix) return fail(err, "node with a matrix transform is not supported (use TRS)");
        if (n.has_translation) o.t = {n.translation[0], n.translation[1], n.translation[2]};
        if (n.has_rotation) o.r = glm::quat(n.rotation[3], n.rotation[0], n.rotation[1], n.rotation[2]);
        if (n.has_scale) o.s = {n.scale[0], n.scale[1], n.scale[2]};
    }

    // ---- skin ----
    const cgltf_skin& skin = d->skins[0];
    if (skin.joints_count > 32) return fail(err, "more than 32 joints");
    for (size_t j = 0; j < skin.joints_count; ++j) out.joints.push_back((int)(skin.joints[j] - d->nodes));
    out.inverseBind.assign(skin.joints_count, glm::mat4(1.0f));
    if (skin.inverse_bind_matrices) {
        std::vector<float> f(skin.joints_count * 16);
        cgltf_accessor_unpack_floats(skin.inverse_bind_matrices, f.data(), f.size());
        for (size_t j = 0; j < skin.joints_count; ++j) out.inverseBind[j] = glm::make_mat4(&f[j * 16]);
    }

    // ---- the mesh used by the first skinned node ----
    const cgltf_mesh* mesh = nullptr;
    for (size_t i = 0; i < d->nodes_count && !mesh; ++i)
        if (d->nodes[i].mesh && d->nodes[i].skin) mesh = d->nodes[i].mesh;
    if (!mesh) return fail(err, "no skinned mesh node");

    // ---- materials / textures ----
    if (!loadMaterials(d, out.materials, out.images, err)) return false;

    // ---- geometry ----
    for (size_t pi = 0; pi < mesh->primitives_count; ++pi) {
        const cgltf_primitive& prim = mesh->primitives[pi];
        if (prim.type != cgltf_primitive_type_triangles) return fail(err, "only triangle lists are supported");
        const cgltf_accessor *pos = nullptr, *nrm = nullptr, *uv = nullptr, *jnt = nullptr, *wgt = nullptr;
        for (size_t a = 0; a < prim.attributes_count; ++a) {
            const cgltf_attribute& at = prim.attributes[a];
            if (at.index != 0) continue;
            if (at.type == cgltf_attribute_type_position) pos = at.data;
            if (at.type == cgltf_attribute_type_normal) nrm = at.data;
            if (at.type == cgltf_attribute_type_texcoord) uv = at.data;
            if (at.type == cgltf_attribute_type_joints) jnt = at.data;
            if (at.type == cgltf_attribute_type_weights) wgt = at.data;
        }
        if (!pos || !nrm || !uv || !jnt || !wgt) return fail(err, "primitive lacks POSITION/NORMAL/TEXCOORD_0/JOINTS_0/WEIGHTS_0");
        const uint32_t base = (uint32_t)out.vertices.size();
        for (size_t v = 0; v < pos->count; ++v) {
            SkinVertex sv{};
            cgltf_accessor_read_float(pos, v, &sv.pos.x, 3);
            cgltf_accessor_read_float(nrm, v, &sv.normal.x, 3);
            cgltf_accessor_read_float(uv, v, &sv.uv.x, 2);
            cgltf_uint ji[4] = {0, 0, 0, 0};
            cgltf_accessor_read_uint(jnt, v, ji, 4);
            float w[4];
            cgltf_accessor_read_float(wgt, v, w, 4);
            float sum = w[0] + w[1] + w[2] + w[3];
            for (int k = 0; k < 4; ++k) {
                if (ji[k] >= skin.joints_count) return fail(err, "joint index out of range");
                sv.joints[k] = (uint8_t)ji[k];
                sv.weights[k] = sum > 1e-6f ? w[k] / sum : (k == 0 ? 1.0f : 0.0f);
            }
            out.vertices.push_back(sv);
        }
        GltfPrimitive gp;
        gp.firstIndex = (uint32_t)out.indices.size();
        gp.material = prim.material ? (int)(prim.material - d->materials) : -1;
        gp.materialName = prim.material && prim.material->name ? prim.material->name : "";
        if (prim.indices) {
            for (size_t i = 0; i < prim.indices->count; ++i) out.indices.push_back(base + (uint32_t)cgltf_accessor_read_index(prim.indices, i));
        } else {
            for (size_t i = 0; i < pos->count; ++i) out.indices.push_back(base + (uint32_t)i);
        }
        gp.indexCount = (uint32_t)out.indices.size() - gp.firstIndex;
        // Some exports wind triangles opposite to their normals (this gorilla's fur and face do, while its chest
        // patch does not), which back-face culling turns into "see the inside of the body". Reverse every
        // triangle whose winding disagrees with its own vertex normals.
        {
            uint32_t flipped = 0;
            for (uint32_t i = gp.firstIndex; i + 2 < gp.firstIndex + gp.indexCount; i += 3) {
                const SkinVertex &a = out.vertices[out.indices[i]], &b = out.vertices[out.indices[i + 1]],
                                 &c = out.vertices[out.indices[i + 2]];
                glm::vec3 gn = glm::cross(b.pos - a.pos, c.pos - a.pos);
                if (glm::dot(gn, gn) < 1e-16f) continue;  // degenerate
                if (glm::dot(gn, a.normal + b.normal + c.normal) < 0) {
                    std::swap(out.indices[i + 1], out.indices[i + 2]);
                    ++flipped;
                }
            }
            gp.flippedTriangles = flipped;
        }
        out.primitives.push_back(gp);
    }
    return true;
}

bool loadStaticGlb(const uint8_t* bytes, size_t size, GltfStaticModel& out, std::string* err) {
    cgltf_options opt{};
    cgltf_data* d = nullptr;
    if (cgltf_parse(&opt, bytes, size, &d) != cgltf_result_success) return fail(err, "not a valid glTF/GLB file");
    struct Guard { cgltf_data* d; ~Guard() { cgltf_free(d); } } guard{d};
    if (cgltf_load_buffers(&opt, d, nullptr) != cgltf_result_success) return fail(err, "could not load GLB buffers");
    if (!loadMaterials(d, out.materials, out.images, err)) return false;

    for (size_t ni = 0; ni < d->nodes_count; ++ni) {
        const cgltf_node& node = d->nodes[ni];
        if (!node.mesh) continue;
        float mf[16];
        cgltf_node_transform_world(&node, mf);
        const glm::mat4 M = glm::make_mat4(mf);
        const glm::mat3 NM = glm::transpose(glm::inverse(glm::mat3(M)));
        for (size_t pi = 0; pi < node.mesh->primitives_count; ++pi) {
            const cgltf_primitive& prim = node.mesh->primitives[pi];
            if (prim.type != cgltf_primitive_type_triangles) return fail(err, "only triangle lists are supported");
            const cgltf_accessor *pos = nullptr, *nrm = nullptr, *uv = nullptr;
            for (size_t a = 0; a < prim.attributes_count; ++a) {
                const cgltf_attribute& at = prim.attributes[a];
                if (at.index != 0) continue;
                if (at.type == cgltf_attribute_type_position) pos = at.data;
                if (at.type == cgltf_attribute_type_normal) nrm = at.data;
                if (at.type == cgltf_attribute_type_texcoord) uv = at.data;
            }
            if (!pos || !nrm) return fail(err, "primitive lacks POSITION/NORMAL");
            const uint32_t base = (uint32_t)out.vertices.size();
            for (size_t v = 0; v < pos->count; ++v) {
                StaticVertex sv{};
                glm::vec3 p, n;
                cgltf_accessor_read_float(pos, v, &p.x, 3);
                cgltf_accessor_read_float(nrm, v, &n.x, 3);
                if (uv) cgltf_accessor_read_float(uv, v, &sv.uv.x, 2);
                sv.pos = glm::vec3(M * glm::vec4(p, 1.0f));
                sv.normal = glm::normalize(NM * n);
                out.vertices.push_back(sv);
            }
            GltfPrimitive gp;
            gp.firstIndex = (uint32_t)out.indices.size();
            gp.material = prim.material ? (int)(prim.material - d->materials) : -1;
            gp.materialName = prim.material && prim.material->name ? prim.material->name : "";
            if (prim.indices) {
                for (size_t i = 0; i < prim.indices->count; ++i) out.indices.push_back(base + (uint32_t)cgltf_accessor_read_index(prim.indices, i));
            } else {
                for (size_t i = 0; i < pos->count; ++i) out.indices.push_back(base + (uint32_t)i);
            }
            gp.indexCount = (uint32_t)out.indices.size() - gp.firstIndex;
            out.primitives.push_back(gp);
        }
    }
    return !out.primitives.empty() || fail(err, "no mesh geometry");
}

bool decodeImage(const uint8_t* data, size_t size, GltfImage& out) {
    int w, h, c;
    uint8_t* px = stbi_load_from_memory(data, (int)size, &w, &h, &c, 4);
    if (!px) return false;
    out.width = w;
    out.height = h;
    out.rgba.assign(px, px + (size_t)w * h * 4);
    stbi_image_free(px);
    return true;
}
