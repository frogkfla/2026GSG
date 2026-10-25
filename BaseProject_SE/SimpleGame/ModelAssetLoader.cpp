#include "stdafx.h"
#include "ModelAssetLoader.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

namespace
{
    struct JsonValue
    {
        enum Kind { Null, Boolean, Number, String, Array, Object } kind;
        bool booleanValue;
        double numberValue;
        std::string stringValue;
        std::vector<JsonValue> arrayValue;
        std::map<std::string, JsonValue> objectValue;
        JsonValue() : kind(Null), booleanValue(false), numberValue(0.0) {}
    };

    class JsonParser
    {
    public:
        explicit JsonParser(const std::string& input) : m_Input(input), m_Position(0) {}
        bool Parse(JsonValue* value)
        {
            SkipWhitespace();
            if (!ParseValue(value)) return false;
            SkipWhitespace();
            return m_Position == m_Input.size();
        }

    private:
        void SkipWhitespace()
        {
            while (m_Position < m_Input.size() && std::isspace(static_cast<unsigned char>(m_Input[m_Position]))) ++m_Position;
        }

        bool ParseString(std::string* value)
        {
            if (m_Position >= m_Input.size() || m_Input[m_Position++] != '"') return false;
            value->clear();
            while (m_Position < m_Input.size())
            {
                const char c = m_Input[m_Position++];
                if (c == '"') return true;
                if (c != '\\') { value->push_back(c); continue; }
                if (m_Position >= m_Input.size()) return false;
                const char escaped = m_Input[m_Position++];
                switch (escaped)
                {
                case '"': value->push_back('"'); break;
                case '\\': value->push_back('\\'); break;
                case '/': value->push_back('/'); break;
                case 'b': value->push_back('\b'); break;
                case 'f': value->push_back('\f'); break;
                case 'n': value->push_back('\n'); break;
                case 'r': value->push_back('\r'); break;
                case 't': value->push_back('\t'); break;
                case 'u':
                    // Asset identifiers and node names are ASCII; preserve unknown escaped codepoints safely.
                    if (m_Position + 4 > m_Input.size()) return false;
                    value->append("?");
                    m_Position += 4;
                    break;
                default: return false;
                }
            }
            return false;
        }

        bool ParseValue(JsonValue* value)
        {
            SkipWhitespace();
            if (m_Position >= m_Input.size()) return false;
            const char c = m_Input[m_Position];
            if (c == '{')
            {
                ++m_Position; value->kind = JsonValue::Object; SkipWhitespace();
                if (m_Position < m_Input.size() && m_Input[m_Position] == '}') { ++m_Position; return true; }
                while (m_Position < m_Input.size())
                {
                    SkipWhitespace(); std::string key;
                    if (!ParseString(&key)) return false;
                    SkipWhitespace(); if (m_Position >= m_Input.size() || m_Input[m_Position++] != ':') return false;
                    JsonValue item; if (!ParseValue(&item)) return false;
                    value->objectValue[key] = item;
                    SkipWhitespace(); if (m_Position >= m_Input.size()) return false;
                    const char delimiter = m_Input[m_Position++];
                    if (delimiter == '}') return true;
                    if (delimiter != ',') return false;
                }
                return false;
            }
            if (c == '[')
            {
                ++m_Position; value->kind = JsonValue::Array; SkipWhitespace();
                if (m_Position < m_Input.size() && m_Input[m_Position] == ']') { ++m_Position; return true; }
                while (m_Position < m_Input.size())
                {
                    JsonValue item; if (!ParseValue(&item)) return false;
                    value->arrayValue.push_back(item);
                    SkipWhitespace(); if (m_Position >= m_Input.size()) return false;
                    const char delimiter = m_Input[m_Position++];
                    if (delimiter == ']') return true;
                    if (delimiter != ',') return false;
                }
                return false;
            }
            if (c == '"') { value->kind = JsonValue::String; return ParseString(&value->stringValue); }
            if (m_Input.compare(m_Position, 4, "true") == 0) { m_Position += 4; value->kind = JsonValue::Boolean; value->booleanValue = true; return true; }
            if (m_Input.compare(m_Position, 5, "false") == 0) { m_Position += 5; value->kind = JsonValue::Boolean; return true; }
            if (m_Input.compare(m_Position, 4, "null") == 0) { m_Position += 4; return true; }
            const char* begin = m_Input.c_str() + m_Position;
            char* end = NULL;
            value->numberValue = std::strtod(begin, &end);
            if (end == begin) return false;
            m_Position += static_cast<std::size_t>(end - begin);
            value->kind = JsonValue::Number;
            return true;
        }

        const std::string& m_Input;
        std::size_t m_Position;
    };

    const JsonValue* Member(const JsonValue& value, const char* name)
    {
        if (value.kind != JsonValue::Object) return NULL;
        std::map<std::string, JsonValue>::const_iterator it = value.objectValue.find(name);
        return it == value.objectValue.end() ? NULL : &it->second;
    }

    const JsonValue* Element(const JsonValue* value, std::size_t index)
    {
        return value && value->kind == JsonValue::Array && index < value->arrayValue.size() ? &value->arrayValue[index] : NULL;
    }

    int Integer(const JsonValue* value, int fallback = -1)
    {
        return value && value->kind == JsonValue::Number ? static_cast<int>(value->numberValue) : fallback;
    }

    float Number(const JsonValue* value, float fallback = 0.0f)
    {
        return value && value->kind == JsonValue::Number ? static_cast<float>(value->numberValue) : fallback;
    }

    std::string String(const JsonValue* value, const std::string& fallback = std::string())
    {
        return value && value->kind == JsonValue::String ? value->stringValue : fallback;
    }

    bool ReadBytes(const std::string& path, std::vector<unsigned char>* bytes)
    {
        std::ifstream file(path.c_str(), std::ios::binary);
        if (!file) return false;
        file.seekg(0, std::ios::end);
        const std::streamoff length = file.tellg();
        if (length < 0) return false;
        bytes->resize(static_cast<std::size_t>(length));
        file.seekg(0, std::ios::beg);
        if (!bytes->empty()) file.read(reinterpret_cast<char*>(&(*bytes)[0]), length);
        return file.good() || file.eof();
    }

    std::string DirectoryOf(const std::string& path)
    {
        const std::size_t slash = path.find_last_of("/\\");
        return slash == std::string::npos ? std::string(".") : path.substr(0, slash);
    }

    bool IsAbsolutePath(const std::string& path)
    {
        return path.size() > 2 && path[1] == ':' || (!path.empty() && (path[0] == '\\' || path[0] == '/'));
    }

    std::string JoinPath(const std::string& directory, const std::string& file)
    {
        if (IsAbsolutePath(file)) return file;
        return directory + "\\" + file;
    }

    std::string ResolveCatalogPath(const std::string& path)
    {
        std::vector<std::string> candidates;
        candidates.push_back(path);
        char modulePath[MAX_PATH] = {};
        const DWORD length = GetModuleFileNameA(NULL, modulePath, MAX_PATH);
        if (length > 0 && length < MAX_PATH)
        {
            const std::string module(modulePath, length);
            const std::string exeDir = DirectoryOf(module);
            candidates.push_back(JoinPath(exeDir, path));
            candidates.push_back(JoinPath(exeDir + "\\..\\..\\SimpleGame", path));
        }
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            std::ifstream test(candidates[i].c_str(), std::ios::binary);
            if (test.good()) return candidates[i];
        }
        return std::string();
    }

    unsigned int ReadU32(const unsigned char* bytes)
    {
        return static_cast<unsigned int>(bytes[0]) | (static_cast<unsigned int>(bytes[1]) << 8) |
            (static_cast<unsigned int>(bytes[2]) << 16) | (static_cast<unsigned int>(bytes[3]) << 24);
    }

    struct ParsedGltf
    {
        JsonValue root;
        std::vector<unsigned char> binary;
        std::string baseDirectory;

        bool Load(const std::string& path, std::string* error)
        {
            std::vector<unsigned char> fileBytes;
            if (!ReadBytes(path, &fileBytes)) { *error = "cannot open model file"; return false; }
            std::string jsonText;
            if (fileBytes.size() >= 12 && ReadU32(&fileBytes[0]) == 0x46546c67u)
            {
                const unsigned int version = ReadU32(&fileBytes[4]);
                const unsigned int declaredSize = ReadU32(&fileBytes[8]);
                if (version != 2 || declaredSize > fileBytes.size()) { *error = "unsupported or truncated GLB"; return false; }
                std::size_t cursor = 12;
                while (cursor + 8 <= declaredSize)
                {
                    const unsigned int chunkLength = ReadU32(&fileBytes[cursor]);
                    const unsigned int chunkType = ReadU32(&fileBytes[cursor + 4]);
                    cursor += 8;
                    if (chunkLength > declaredSize - cursor) { *error = "invalid GLB chunk length"; return false; }
                    if (chunkType == 0x4e4f534au)
                        jsonText.assign(reinterpret_cast<const char*>(&fileBytes[cursor]), chunkLength);
                    else if (chunkType == 0x004e4942u)
                        binary.assign(fileBytes.begin() + cursor, fileBytes.begin() + cursor + chunkLength);
                    cursor += chunkLength;
                }
            }
            else jsonText.assign(reinterpret_cast<const char*>(&fileBytes[0]), fileBytes.size());
            JsonParser parser(jsonText);
            if (!parser.Parse(&root)) { *error = "invalid glTF JSON"; return false; }
            baseDirectory = DirectoryOf(path);
            const JsonValue* buffers = Member(root, "buffers");
            const JsonValue* firstBuffer = Element(buffers, 0);
            const std::string uri = String(Member(firstBuffer ? *firstBuffer : root, "uri"));
            if (binary.empty() && !uri.empty())
            {
                if (uri.compare(0, 5, "data:") == 0) { *error = "embedded data URI buffers are not supported"; return false; }
                if (!ReadBytes(JoinPath(baseDirectory, uri), &binary)) { *error = "cannot open glTF buffer: " + uri; return false; }
            }
            if (binary.empty()) { *error = "glTF contains no geometry buffer"; return false; }
            return true;
        }

        bool AccessorLayout(int accessorIndex, const JsonValue** accessor, const JsonValue** view,
            std::size_t* dataOffset, std::size_t* stride, unsigned int* count, unsigned int* components,
            unsigned int* componentType) const
        {
            const JsonValue* accessors = Member(root, "accessors");
            *accessor = Element(accessors, static_cast<std::size_t>(accessorIndex));
            if (!*accessor) return false;
            const int viewIndex = Integer(Member(**accessor, "bufferView"));
            *view = Element(Member(root, "bufferViews"), static_cast<std::size_t>(viewIndex < 0 ? 0 : viewIndex));
            if (viewIndex < 0 || !*view) return false;
            *componentType = static_cast<unsigned int>(Integer(Member(**accessor, "componentType"), 0));
            *count = static_cast<unsigned int>(Integer(Member(**accessor, "count"), 0));
            const std::string type = String(Member(**accessor, "type"));
            *components = type == "SCALAR" ? 1u : (type == "VEC2" ? 2u : (type == "VEC3" ? 3u : (type == "VEC4" ? 4u : (type == "MAT4" ? 16u : 0u))));
            const unsigned int componentBytes = *componentType == 5120 || *componentType == 5121 ? 1u :
                (*componentType == 5122 || *componentType == 5123 ? 2u : (*componentType == 5125 || *componentType == 5126 ? 4u : 0u));
            if (*components == 0 || componentBytes == 0 || *count == 0) return false;
            const std::size_t packedStride = componentBytes * *components;
            const int byteStride = Integer(Member(**view, "byteStride"), static_cast<int>(packedStride));
            *stride = byteStride > 0 ? static_cast<std::size_t>(byteStride) : packedStride;
            const std::size_t viewOffset = static_cast<std::size_t>(Integer(Member(**view, "byteOffset"), 0));
            const std::size_t accessorOffset =
                static_cast<std::size_t>(Integer(Member(**accessor, "byteOffset"), 0));
            const std::size_t viewLength = static_cast<std::size_t>(Integer(Member(**view, "byteLength"), 0));
            if (viewOffset > binary.size() || viewLength > binary.size() - viewOffset || accessorOffset > viewLength) return false;
            *dataOffset = viewOffset + accessorOffset;
            const std::size_t lastElementOffset = static_cast<std::size_t>(*count - 1) * *stride;
            return lastElementOffset <= viewLength - accessorOffset && packedStride <= viewLength - accessorOffset - lastElementOffset;
        }

        float ComponentAsFloat(const unsigned char* data, unsigned int type, bool normalized) const
        {
            if (type == 5126) { float value; std::memcpy(&value, data, sizeof(value)); return value; }
            if (type == 5120) { std::int8_t value; std::memcpy(&value, data, 1); return normalized ? std::max(-1.0f, value / 127.0f) : value; }
            if (type == 5121) { std::uint8_t value = *data; return normalized ? value / 255.0f : value; }
            if (type == 5122) { std::int16_t value; std::memcpy(&value, data, 2); return normalized ? std::max(-1.0f, value / 32767.0f) : value; }
            if (type == 5123) { std::uint16_t value; std::memcpy(&value, data, 2); return normalized ? value / 65535.0f : value; }
            if (type == 5125) { std::uint32_t value; std::memcpy(&value, data, 4); return normalized ? value / 4294967295.0f : static_cast<float>(value); }
            return 0.0f;
        }

        bool ReadFloatAccessor(int accessorIndex, std::vector<float>* values, unsigned int* componentsOut = NULL) const
        {
            const JsonValue *accessor = NULL, *view = NULL;
            std::size_t offset = 0, stride = 0; unsigned int count = 0, components = 0, type = 0;
            if (!AccessorLayout(accessorIndex, &accessor, &view, &offset, &stride, &count, &components, &type)) return false;
            const unsigned int bytesPerComponent = type == 5120 || type == 5121 ? 1u : (type == 5122 || type == 5123 ? 2u : 4u);
            const bool normalized = Member(*accessor, "normalized") && Member(*accessor, "normalized")->booleanValue;
            values->resize(static_cast<std::size_t>(count) * components);
            for (unsigned int i = 0; i < count; ++i)
                for (unsigned int c = 0; c < components; ++c)
                    (*values)[static_cast<std::size_t>(i) * components + c] = ComponentAsFloat(&binary[offset + static_cast<std::size_t>(i) * stride + c * bytesPerComponent], type, normalized);
            if (componentsOut) *componentsOut = components;
            return true;
        }

        bool ReadIndexAccessor(int accessorIndex, std::vector<std::uint32_t>* values) const
        {
            const JsonValue *accessor = NULL, *view = NULL;
            std::size_t offset = 0, stride = 0; unsigned int count = 0, components = 0, type = 0;
            if (!AccessorLayout(accessorIndex, &accessor, &view, &offset, &stride, &count, &components, &type) || components != 1) return false;
            values->resize(count);
            for (unsigned int i = 0; i < count; ++i)
            {
                const unsigned char* p = &binary[offset + static_cast<std::size_t>(i) * stride];
                if (type == 5121) (*values)[i] = p[0];
                else if (type == 5123) { std::uint16_t value; std::memcpy(&value, p, 2); (*values)[i] = value; }
                else if (type == 5125) { std::uint32_t value; std::memcpy(&value, p, 4); (*values)[i] = value; }
                else return false;
            }
            return true;
        }
    };

    void SetDefaultNode(ModelAssets::NodeTransform* node)
    {
        node->parent = -1; node->mesh = -1; node->skin = -1;
        node->translation[0] = node->translation[1] = node->translation[2] = 0.0f;
        node->rotation[0] = node->rotation[1] = node->rotation[2] = 0.0f; node->rotation[3] = 1.0f;
        node->scale[0] = node->scale[1] = node->scale[2] = 1.0f;
    }

    bool ReadVec(const JsonValue* array, float* output, unsigned int count)
    {
        if (!array || array->kind != JsonValue::Array || array->arrayValue.size() < count) return false;
        for (unsigned int i = 0; i < count; ++i) output[i] = Number(Element(array, i));
        return true;
    }

    bool BuildModel(const ParsedGltf& source, const std::string& id, const std::string& category,
        const std::string& sourcePath, const std::string& meshName, ModelAssets::ModelAsset* result, std::string* error)
    {
        const JsonValue* meshes = Member(source.root, "meshes");
        int meshIndex = -1;
        for (std::size_t i = 0; meshes && i < meshes->arrayValue.size(); ++i)
            if (String(Member(meshes->arrayValue[i], "name")) == meshName) { meshIndex = static_cast<int>(i); break; }
        if (meshIndex < 0) { *error = "mesh name not found: " + meshName; return false; }

        result->id = id; result->category = category; result->sourcePath = sourcePath;
        result->meshName = meshName; result->meshIndex = meshIndex; result->meshNodeIndex = -1; result->skinIndex = -1;
        const JsonValue* nodes = Member(source.root, "nodes");
        result->nodes.resize(nodes ? nodes->arrayValue.size() : 0);
        for (std::size_t i = 0; i < result->nodes.size(); ++i)
        {
            const JsonValue& input = nodes->arrayValue[i];
            ModelAssets::NodeTransform& node = result->nodes[i]; SetDefaultNode(&node);
            node.name = String(Member(input, "name"));
            node.mesh = Integer(Member(input, "mesh")); node.skin = Integer(Member(input, "skin"));
            ReadVec(Member(input, "translation"), node.translation, 3);
            ReadVec(Member(input, "rotation"), node.rotation, 4);
            ReadVec(Member(input, "scale"), node.scale, 3);
            if (node.mesh == meshIndex)
            { result->meshNodeIndex = static_cast<int>(i); result->skinIndex = node.skin; }
        }
        for (std::size_t i = 0; i < result->nodes.size(); ++i)
        {
            const JsonValue* children = Member(nodes->arrayValue[i], "children");
            if (children)
                for (std::size_t child = 0; child < children->arrayValue.size(); ++child)
                {
                    const int childIndex = Integer(Element(children, child));
                    if (childIndex >= 0 && static_cast<std::size_t>(childIndex) < result->nodes.size()) result->nodes[childIndex].parent = static_cast<int>(i);
                }
        }
        if (result->meshNodeIndex < 0) { *error = "mesh has no scene node: " + meshName; return false; }

        const JsonValue* mesh = Element(meshes, static_cast<std::size_t>(meshIndex));
        const JsonValue* primitives = Member(*mesh, "primitives");
        for (std::size_t pi = 0; primitives && pi < primitives->arrayValue.size(); ++pi)
        {
            const JsonValue& primitiveJson = primitives->arrayValue[pi];
            const int mode = Integer(Member(primitiveJson, "mode"), 4);
            if (mode != 4) continue;
            const JsonValue* attributes = Member(primitiveJson, "attributes");
            if (!attributes) { *error = "primitive has no attributes"; return false; }
            const int positionAccessor = Integer(Member(*attributes, "POSITION"));
            std::vector<float> positions, normals, uvs, joints, weights;
            unsigned int positionComponents = 0, normalComponents = 0, uvComponents = 0, jointComponents = 0, weightComponents = 0;
            if (positionAccessor < 0 || !source.ReadFloatAccessor(positionAccessor, &positions, &positionComponents) || positionComponents != 3)
            { *error = "primitive has no valid POSITION accessor"; return false; }
            const int normalAccessor = Integer(Member(*attributes, "NORMAL"));
            const int uvAccessor = Integer(Member(*attributes, "TEXCOORD_0"));
            const int jointAccessor = Integer(Member(*attributes, "JOINTS_0"));
            const int weightAccessor = Integer(Member(*attributes, "WEIGHTS_0"));
            if (normalAccessor >= 0) source.ReadFloatAccessor(normalAccessor, &normals, &normalComponents);
            if (uvAccessor >= 0) source.ReadFloatAccessor(uvAccessor, &uvs, &uvComponents);
            if (jointAccessor >= 0) source.ReadFloatAccessor(jointAccessor, &joints, &jointComponents);
            if (weightAccessor >= 0) source.ReadFloatAccessor(weightAccessor, &weights, &weightComponents);

            ModelAssets::Primitive primitive = {};
            primitive.materialIndex = Integer(Member(primitiveJson, "material"));
            primitive.baseColor[0] = primitive.baseColor[1] = primitive.baseColor[2] = primitive.baseColor[3] = 1.0f;
            const JsonValue* materials = Member(source.root, "materials");
            const JsonValue* material = primitive.materialIndex >= 0 ? Element(materials, static_cast<std::size_t>(primitive.materialIndex)) : NULL;
            const JsonValue* pbr = material ? Member(*material, "pbrMetallicRoughness") : NULL;
            const JsonValue* color = pbr ? Member(*pbr, "baseColorFactor") : NULL;
            if (color) ReadVec(color, primitive.baseColor, 4);
            const std::size_t vertexCount = positions.size() / 3;
            primitive.vertices.resize(vertexCount);
            for (std::size_t vi = 0; vi < vertexCount; ++vi)
            {
                ModelAssets::Vertex& vertex = primitive.vertices[vi] = {};
                for (int c = 0; c < 3; ++c)
                {
                    vertex.position[c] = positions[vi * 3 + c];
                    vertex.normal[c] = normalComponents == 3 && normals.size() >= (vi + 1) * 3 ? normals[vi * 3 + c] : 0.0f;
                }
                for (int c = 0; c < 2; ++c) vertex.uv[c] = uvComponents == 2 && uvs.size() >= (vi + 1) * 2 ? uvs[vi * 2 + c] : 0.0f;
                float weightSum = 0.0f;
                for (int c = 0; c < 4; ++c)
                {
                    vertex.joints[c] = jointComponents == 4 && joints.size() >= (vi + 1) * 4 ? static_cast<std::uint16_t>(joints[vi * 4 + c]) : 0;
                    vertex.weights[c] = weightComponents == 4 && weights.size() >= (vi + 1) * 4 ? weights[vi * 4 + c] : 0.0f;
                    weightSum += vertex.weights[c];
                }
                if (weightSum <= 0.00001f) vertex.weights[0] = 1.0f;
                else for (int c = 0; c < 4; ++c) vertex.weights[c] /= weightSum;
            }
            const int indexAccessor = Integer(Member(primitiveJson, "indices"));
            if (indexAccessor >= 0)
            {
                if (!source.ReadIndexAccessor(indexAccessor, &primitive.indices)) { *error = "invalid primitive index accessor"; return false; }
            }
            else
            {
                primitive.indices.resize(vertexCount);
                for (std::size_t vi = 0; vi < vertexCount; ++vi) primitive.indices[vi] = static_cast<std::uint32_t>(vi);
            }
            result->primitives.push_back(primitive);
        }
        if (result->primitives.empty()) { *error = "mesh has no triangle primitives"; return false; }

        const JsonValue* skins = Member(source.root, "skins");
        const JsonValue* skin = Element(skins, static_cast<std::size_t>(result->skinIndex));
        if (skin)
        {
            const JsonValue* jointNodes = Member(*skin, "joints");
            std::vector<float> inverseBind;
            const int inverseBindAccessor = Integer(Member(*skin, "inverseBindMatrices"));
            unsigned int matrixComponents = 0;
            if (inverseBindAccessor >= 0) source.ReadFloatAccessor(inverseBindAccessor, &inverseBind, &matrixComponents);
            for (std::size_t ji = 0; jointNodes && ji < jointNodes->arrayValue.size(); ++ji)
            {
                const int nodeIndex = Integer(Element(jointNodes, ji));
                if (nodeIndex < 0 || static_cast<std::size_t>(nodeIndex) >= result->nodes.size()) continue;
                ModelAssets::Bone bone = {}; bone.nodeIndex = nodeIndex; bone.name = result->nodes[nodeIndex].name;
                for (int k = 0; k < 16; ++k) bone.inverseBindMatrix[k] = matrixComponents == 16 && inverseBind.size() >= (ji + 1) * 16 ? inverseBind[ji * 16 + k] : (k % 5 == 0 ? 1.0f : 0.0f);
                result->bones.push_back(bone);
            }
        }

        const JsonValue* animations = Member(source.root, "animations");
        for (std::size_t ai = 0; animations && ai < animations->arrayValue.size(); ++ai)
        {
            const JsonValue& animationJson = animations->arrayValue[ai];
            ModelAssets::AnimationClip clip = {};
            clip.name = String(Member(animationJson, "name"), "Animation_" + std::to_string(ai));
            clip.durationSeconds = 0.0f;
            const JsonValue* samplers = Member(animationJson, "samplers");
            const JsonValue* channels = Member(animationJson, "channels");
            for (std::size_t ci = 0; channels && ci < channels->arrayValue.size(); ++ci)
            {
                const JsonValue& channelJson = channels->arrayValue[ci];
                const int samplerIndex = Integer(Member(channelJson, "sampler"));
                const JsonValue* sampler = Element(samplers, static_cast<std::size_t>(samplerIndex));
                const JsonValue* target = Member(channelJson, "target");
                ModelAssets::AnimationTrack track = {};
                track.nodeIndex = Integer(Member(target ? *target : channelJson, "node"));
                track.path = String(Member(target ? *target : channelJson, "path"));
                track.interpolation = String(Member(sampler ? *sampler : channelJson, "interpolation"), "LINEAR");
                unsigned int valueComponents = 0;
                const int inputAccessor = Integer(Member(sampler ? *sampler : channelJson, "input"));
                const int outputAccessor = Integer(Member(sampler ? *sampler : channelJson, "output"));
                if (track.nodeIndex < 0 || inputAccessor < 0 || outputAccessor < 0 ||
                    !source.ReadFloatAccessor(inputAccessor, &track.times) ||
                    !source.ReadFloatAccessor(outputAccessor, &track.values, &valueComponents)) continue;
                track.components = track.path == "rotation" ? 4u : 3u;
                if (valueComponents != track.components || static_cast<std::size_t>(track.times.size()) * track.components > track.values.size()) continue;
                for (std::size_t ti = 0; ti < track.times.size(); ++ti) clip.durationSeconds = std::max(clip.durationSeconds, track.times[ti]);
                clip.tracks.push_back(track);
            }
            if (!clip.tracks.empty()) result->animations.push_back(clip);
        }
        return true;
    }

    std::vector<std::string> SplitLine(const std::string& line)
    {
        std::vector<std::string> fields;
        std::stringstream stream(line); std::string field;
        while (std::getline(stream, field, '|')) fields.push_back(field);
        for (std::size_t i = 0; i < fields.size(); ++i)
        {
            const std::size_t first = fields[i].find_first_not_of(" \t\r\n");
            const std::size_t last = fields[i].find_last_not_of(" \t\r\n");
            fields[i] = first == std::string::npos ? std::string() : fields[i].substr(first, last - first + 1);
        }
        return fields;
    }
}

namespace ModelAssets
{
    bool ModelAssetLoader::LoadCatalog(const std::string& catalogPath)
    {
        m_Assets.clear(); m_AssetIndex.clear(); m_Errors.clear();
        const std::string resolvedCatalog = ResolveCatalogPath(catalogPath);
        if (resolvedCatalog.empty()) { m_Errors.push_back("model catalog not found: " + catalogPath); return false; }
        std::ifstream catalog(resolvedCatalog.c_str());
        if (!catalog) { m_Errors.push_back("cannot open model catalog: " + resolvedCatalog); return false; }
        const std::string catalogDirectory = DirectoryOf(resolvedCatalog);
        std::map<std::string, ParsedGltf> parsedFiles;
        std::string line; unsigned int lineNumber = 0;
        while (std::getline(catalog, line))
        {
            ++lineNumber;
            if (!line.empty() && static_cast<unsigned char>(line[0]) == 0xef) line.erase(0, 3); // optional UTF-8 BOM
            const std::size_t first = line.find_first_not_of(" \t\r\n");
            if (first == std::string::npos || line[first] == '#') continue;
            const std::vector<std::string> fields = SplitLine(line);
            if (fields.size() != 4 || fields[0].empty() || fields[2].empty() || fields[3].empty())
            { m_Errors.push_back("line " + std::to_string(lineNumber) + ": expected id|category|file|mesh"); continue; }
            const std::string modelPath = JoinPath(catalogDirectory, fields[2]);
            std::map<std::string, ParsedGltf>::iterator parsed = parsedFiles.find(modelPath);
            if (parsed == parsedFiles.end())
            {
                ParsedGltf file;
                std::string error;
                if (!file.Load(modelPath, &error))
                { m_Errors.push_back(fields[0] + ": " + error); continue; }
                parsed = parsedFiles.insert(std::make_pair(modelPath, file)).first;
            }
            const JsonValue* meshes = Member(parsed->second.root, "meshes");
            const bool wildcard = !fields[3].empty() && fields[3][fields[3].size() - 1] == '*';
            const std::string prefix = wildcard ? fields[3].substr(0, fields[3].size() - 1) : std::string();
            unsigned int matched = 0;
            for (std::size_t mi = 0; meshes && mi < meshes->arrayValue.size(); ++mi)
            {
                const std::string meshName = String(Member(meshes->arrayValue[mi], "name"));
                if (wildcard ? meshName.compare(0, prefix.size(), prefix) != 0 : meshName != fields[3]) continue;
                const std::string assetId = wildcard ? meshName : fields[0];
                ModelAsset asset = {};
                std::string error;
                if (!BuildModel(parsed->second, assetId, fields[1], modelPath, meshName, &asset, &error))
                { m_Errors.push_back(assetId + ": " + error); continue; }
                if (m_AssetIndex.find(asset.id) != m_AssetIndex.end())
                { m_Errors.push_back(asset.id + ": duplicate id; later catalog entry ignored"); continue; }
                m_AssetIndex[asset.id] = m_Assets.size();
                m_Assets.push_back(asset);
                ++matched;
            }
            if (matched == 0) m_Errors.push_back(fields[0] + ": no meshes matched " + fields[3]);
        }
        return !m_Assets.empty();
    }

    const ModelAsset* ModelAssetLoader::Find(const std::string& id) const
    {
        std::map<std::string, std::size_t>::const_iterator it = m_AssetIndex.find(id);
        return it == m_AssetIndex.end() ? NULL : &m_Assets[it->second];
    }

    const std::vector<ModelAsset>& ModelAssetLoader::GetAssets() const { return m_Assets; }
    const std::vector<std::string>& ModelAssetLoader::GetErrors() const { return m_Errors; }

    bool ModelAssetLoader::SampleAnimation(const std::string& assetId, const std::string& clipName,
        float timeSeconds, std::vector<NodeTransform>* pose, bool loop) const
    {
        const ModelAsset* asset = Find(assetId);
        if (!asset || !pose) return false;
        *pose = asset->nodes;
        const AnimationClip* clip = NULL;
        for (std::size_t i = 0; i < asset->animations.size(); ++i)
            if (asset->animations[i].name == clipName) { clip = &asset->animations[i]; break; }
        if (!clip) return false;
        for (std::size_t ti = 0; ti < clip->tracks.size(); ++ti)
        {
            const AnimationTrack& track = clip->tracks[ti];
            if (track.nodeIndex < 0 || static_cast<std::size_t>(track.nodeIndex) >= pose->size() || track.times.empty()) continue;
            const float localTime = loop && clip->durationSeconds > 0.0f ?
                std::fmod(std::max(0.0f, timeSeconds), clip->durationSeconds) :
                std::max(0.0f, std::min(timeSeconds, clip->durationSeconds));
            std::size_t left = 0;
            while (left + 1 < track.times.size() && track.times[left + 1] <= localTime) ++left;
            const std::size_t right = std::min(left + 1, track.times.size() - 1);
            const float interval = track.times[right] - track.times[left];
            const float t = interval > 0.0f ? std::max(0.0f, std::min(1.0f, (localTime - track.times[left]) / interval)) : 0.0f;
            const bool cubic = track.interpolation == "CUBICSPLINE";
            const std::size_t valueStride = track.components * (cubic ? 3u : 1u);
            const std::size_t leftValue = left * valueStride + (cubic ? track.components : 0u);
            const std::size_t rightValue = right * valueStride + (cubic ? track.components : 0u);
            if (rightValue + track.components > track.values.size() || leftValue + track.components > track.values.size()) continue;
            float* destination = track.path == "translation" ? (*pose)[track.nodeIndex].translation :
                (track.path == "rotation" ? (*pose)[track.nodeIndex].rotation :
                (track.path == "scale" ? (*pose)[track.nodeIndex].scale : NULL));
            if (!destination) continue;
            float sumSquares = 0.0f;
            for (unsigned int c = 0; c < track.components; ++c)
            {
                if (track.interpolation == "STEP" || left == right)
                    destination[c] = track.values[leftValue + c];
                else if (cubic)
                {
                    const float p0 = track.values[leftValue + c];
                    const float m0 = track.values[left * valueStride + 2 * track.components + c] * interval;
                    const float p1 = track.values[rightValue + c];
                    const float m1 = track.values[right * valueStride + c] * interval;
                    const float t2 = t * t, t3 = t2 * t;
                    destination[c] = (2.0f * t3 - 3.0f * t2 + 1.0f) * p0 +
                        (t3 - 2.0f * t2 + t) * m0 + (-2.0f * t3 + 3.0f * t2) * p1 +
                        (t3 - t2) * m1;
                }
                else destination[c] = track.values[leftValue + c] * (1.0f - t) + track.values[rightValue + c] * t;
                if (track.path == "rotation") sumSquares += destination[c] * destination[c];
            }
            if (track.path == "rotation" && sumSquares > 0.000001f)
            {
                const float inverseLength = 1.0f / std::sqrt(sumSquares);
                for (unsigned int c = 0; c < 4; ++c) destination[c] *= inverseLength;
            }
        }
        return true;
    }
}
