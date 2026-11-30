#include "Assets/Import.hpp"
#include "Assets/Images.hpp"
#include <assimp/Importer.hpp>
#include <assimp/GltfMaterial.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <glm/gtc/type_ptr.hpp>
#include <stdexcept>
namespace rs {
namespace {
glm::vec3 vec(const aiVector3D &v) { return {v.x, v.y, v.z}; }
int wrap(aiTextureMapMode mode) {
    if (mode == aiTextureMapMode_Clamp || mode == aiTextureMapMode_Decal)
        return 33071;
    if (mode == aiTextureMapMode_Mirror)
        return 33648;
    return 10497;
}
void addNode(Scene &scene, const aiNode &a, int parent, size_t meshStart) {
    Node n;
    n.name = a.mName.C_Str();
    n.parent = parent;
    // Assimp stores rows consecutively. GLM takes columns; transpose once at the boundary.
    n.local = glm::transpose(glm::make_mat4(&a.mTransformation.a1));
    n.world = scene.nodes.at(parent).world * n.local;
    for (unsigned i = 0; i < a.mNumMeshes; ++i)
        n.meshes.push_back(meshStart + a.mMeshes[i]);
    int index = static_cast<int>(scene.nodes.size());
    scene.nodes.push_back(std::move(n));
    for (unsigned i = 0; i < a.mNumChildren; ++i)
        addNode(scene, *a.mChildren[i], index, meshStart);
}
} // namespace
void Import::append(Scene &scene, const fs::path &path, const glm::mat4 &placement, const std::string &name) {
    if (path.extension() != ".gltf" && path.extension() != ".glb")
        throw std::runtime_error("Expected glTF: " + path.string());
    Assimp::Importer importer;
    // Restore glTF's top-left UV convention before generating tangents. Texture rows keep file order.
    auto a = importer.ReadFile(path.u8string(), aiProcess_Triangulate | aiProcess_GenSmoothNormals |
                                                    aiProcess_FlipUVs | aiProcess_CalcTangentSpace |
                                                    aiProcess_ValidateDataStructure);
    if (!a || !a->mRootNode)
        throw std::runtime_error(path.string() + ": " + importer.GetErrorString());
    const size_t meshStart = scene.meshes.size(), matStart = scene.materials.size();
    for (unsigned i = 0; i < a->mNumMaterials; ++i) {
        const aiMaterial &m = *a->mMaterials[i];
        Material out;
        aiString materialName;m.Get(AI_MATKEY_NAME,materialName);
        std::string_view surface(materialName.C_Str());
        out.scenery=surface=="night"?1:surface=="millscale"?2:surface=="amberglass"?3:surface=="riftglass"?4:surface=="obsidian"?5:0;
        aiColor4D color;
        if (m.Get(AI_MATKEY_BASE_COLOR, color) == AI_SUCCESS)
            out.base = {color.r, color.g, color.b, color.a};
        aiColor3D em;
        if (m.Get(AI_MATKEY_COLOR_EMISSIVE, em) == AI_SUCCESS)
            out.emission = {em.r, em.g, em.b};
        m.Get(AI_MATKEY_METALLIC_FACTOR, out.metallic);
        m.Get(AI_MATKEY_ROUGHNESS_FACTOR, out.roughness);
        m.Get(AI_MATKEY_GLTF_TEXTURE_SCALE(aiTextureType_NORMALS, 0), out.normalScale);
        m.Get(AI_MATKEY_GLTF_TEXTURE_STRENGTH(aiTextureType_LIGHTMAP, 0), out.occlusionStrength);
        aiString alpha;
        if (m.Get(AI_MATKEY_GLTF_ALPHAMODE, alpha) == AI_SUCCESS)
            out.alpha = alpha.C_Str();
        m.Get(AI_MATKEY_GLTF_ALPHACUTOFF, out.cutoff);
        int two = 0;
        m.Get(AI_MATKEY_TWOSIDED, two);
        out.doubleSided = two != 0;
        constexpr std::array types{aiTextureType_BASE_COLOR, aiTextureType_NORMALS, aiTextureType_METALNESS,
                                   aiTextureType_LIGHTMAP, aiTextureType_EMISSIVE};
        for (size_t c = 0; c < types.size(); ++c) {
            const auto type = types[c];
            aiString uri;
            unsigned uv = 0;
            aiTextureMapMode mode[3]{};
            if (m.GetTexture(type, 0, &uri, nullptr, &uv, nullptr, nullptr, mode) != AI_SUCCESS)
                continue;
            if (uv > 1)
                throw std::runtime_error("Preview supports TEXCOORD_0 and TEXCOORD_1: " + name);
            auto &binding = out.maps[c];
            binding.uv = uv;
            binding.wrapS = wrap(mode[0]);
            binding.wrapT = wrap(mode[1]);
            m.Get(AI_MATKEY_GLTF_MAPPINGFILTER_MIN(type, 0), binding.minFilter);
            m.Get(AI_MATKEY_GLTF_MAPPINGFILTER_MAG(type, 0), binding.magFilter);
            const bool srgb = c == Base || c == Emission;
            auto embedded = a->GetEmbeddedTexture(uri.C_Str());
            fs::path external = fs::weakly_canonical(path.parent_path() / fs::u8path(uri.C_Str()));
            std::string key = (embedded ? path.u8string() + "#" + uri.C_Str() : external.u8string()) +
                              (srgb          ? "#srgb"
                               : c == Normal ? "#normal"
                                             : "#linear");
            auto found = imageCache.find(key);
            if (found != imageCache.end()) {
                binding.image = found->second;
                continue;
            }
            Image image;
            if (embedded) {
                if (embedded->mHeight)
                    throw std::runtime_error("Unexpected uncompressed glTF embedded image: " + key);
                image = decodeImage(reinterpret_cast<const unsigned char *>(embedded->pcData),
                                    embedded->mWidth, srgb, key);
            } else
                image = readImage(external, srgb, c == Normal);
            binding.image = static_cast<int>(scene.images.size());
            imageCache.emplace(key, binding.image);
            scene.images.push_back(std::move(image));
        }
        scene.materials.push_back(std::move(out));
    }
    for (unsigned i = 0; i < a->mNumMeshes; ++i) {
        const aiMesh &mesh = *a->mMeshes[i];
        Mesh out;
        out.material = matStart + mesh.mMaterialIndex;
        out.vertices.reserve(mesh.mNumVertices);
        out.indices.reserve(mesh.mNumFaces * 3);
        for (unsigned j = 0; j < mesh.mNumVertices; ++j) {
            Vertex v;
            v.position = vec(mesh.mVertices[j]);
            if (mesh.HasNormals())
                v.normal = vec(mesh.mNormals[j]);
            for (unsigned k = 0; k < 2; ++k)
                if (mesh.HasTextureCoords(k)) {
                    const auto t = mesh.mTextureCoords[k][j];
                    v.uv[k] = {t.x, t.y};
                }
            if (mesh.HasTangentsAndBitangents()) {
                const auto t = vec(mesh.mTangents[j]);
                v.tangent = {t, glm::dot(glm::cross(v.normal, t), vec(mesh.mBitangents[j])) < 0 ? -1.f : 1.f};
            }
            out.vertices.push_back(v);
        }
        for (unsigned j = 0; j < mesh.mNumFaces; ++j) {
            const auto &f = mesh.mFaces[j];
            if (f.mNumIndices != 3)
                throw std::runtime_error("Expected triangle asset: " + name);
            out.indices.insert(out.indices.end(), f.mIndices, f.mIndices + 3);
        }
        scene.meshes.push_back(std::move(out));
    }
    int root = static_cast<int>(scene.nodes.size());
    Node n;
    n.name = name;
    n.local = n.world = placement;
    scene.nodes.push_back(std::move(n));
    addNode(scene, *a->mRootNode, root, meshStart);
}
} // namespace rs
