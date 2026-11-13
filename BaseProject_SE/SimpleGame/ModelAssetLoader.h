#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ModelAssets
{
    struct Vertex
    {
        float position[3];
        float normal[3];
        float uv[2];
        std::uint16_t joints[4];
        float weights[4];
    };

    struct Primitive
    {
        std::vector<Vertex> vertices;
        std::vector<std::uint32_t> indices;
        float baseColor[4];
        int materialIndex;
    };

    struct NodeTransform
    {
        std::string name;
        int parent;
        int mesh;
        int skin;
        float translation[3];
        float rotation[4];
        float scale[3];
    };

    struct Bone
    {
        int nodeIndex;
        std::string name;
        float inverseBindMatrix[16];
    };

    struct AnimationTrack
    {
        int nodeIndex;
        std::string path;
        std::string interpolation;
        unsigned int components;
        std::vector<float> times;
        // CUBICSPLINE stores in-tangent, value, out-tangent for every key.
        std::vector<float> values;
    };

    struct AnimationClip
    {
        std::string name;
        float durationSeconds;
        std::vector<AnimationTrack> tracks;
    };

    struct ModelAsset
    {
        std::string id;
        std::string category;
        std::string sourcePath;
        std::string meshName;
        int meshIndex;
        int meshNodeIndex;
        int skinIndex;
        std::vector<Primitive> primitives;
        std::vector<NodeTransform> nodes;
        std::vector<Bone> bones;
        std::vector<AnimationClip> animations;
    };

    // Text catalog columns: id|category|relative glTF/GLB path|mesh name
    // Add an entry to model_assets.txt to make newly exported Blender assets discoverable.
    class ModelAssetLoader
    {
    public:
        bool LoadCatalog(const std::string& catalogPath);
        const ModelAsset* Find(const std::string& id) const;
        const std::vector<ModelAsset>& GetAssets() const;
        const std::vector<std::string>& GetErrors() const;

        // Samples linear/step animation channels into a node pose. CUBICSPLINE tracks
        // use their authored tangents according to the glTF Hermite interpolation.
        bool SampleAnimation(const std::string& assetId, const std::string& clipName,
            float timeSeconds, std::vector<NodeTransform>* pose, bool loop = false) const;

    private:
        std::vector<ModelAsset> m_Assets;
        std::map<std::string, std::size_t> m_AssetIndex;
        std::vector<std::string> m_Errors;
    };
}
