#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace viewer {
struct Vec2 {
    float x{}, y{};
};
struct Vec3 {
    float x{}, y{}, z{};
};
struct Color {
    float r{1}, g{1}, b{1}, a{1};
};
Vec3 operator+(Vec3 a, Vec3 b);
Vec3 operator-(Vec3 a, Vec3 b);
Vec3 operator*(Vec3 a, float s);
float dot(Vec3 a, Vec3 b);
Vec3 cross(Vec3 a, Vec3 b);
Vec3 normalized(Vec3 a);
struct Influence {
    uint32_t bone{};
    float weight{};
};
struct Bone {
    uint32_t mesh{}, localIndex{};
    std::wstring name;
};
struct Vertex {
    Vec3 position, normal, tangent, bitangent;
    std::array<Vec3, 8> uv{};
    std::array<Color, 8> colors{};
    uint32_t uvMask{}, colorMask{}, mesh{}, localIndex{};
    bool hasTangents{}, generatedNormal{};
    std::vector<Influence> influences;
};
struct Texture {
    uint32_t width{}, height{};
    std::vector<uint8_t> rgba;
    std::wstring name;
    std::filesystem::path sourcePath;
};
inline constexpr unsigned maxTextureLayers = 20;
struct Material {
    Color diffuse;
    std::vector<uint32_t> layers;
};
struct DrawRange {
    uint32_t first{}, count{}, material{};
    uint32_t firstVertex{}, vertexCount{};
    bool contains(size_t vertex) const {
        return vertex >= firstVertex && vertex - firstVertex < vertexCount;
    }
};
struct Model {
    std::vector<Texture> textures;
    size_t failedTextures{};
    std::vector<Material> materials;
    std::vector<DrawRange> ranges;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<std::string> meshes;
    std::vector<Bone> bones;
    size_t maxInfluences{};
    Vec3 center{}, minimum{}, maximum{};
    float radius{1};
    uint32_t uvMask{}, colorMask{};
};
enum class Mode {
    Solid,
    UVScroll,
    Attribute,
    Texture,
    Transparent,
    Count
};
enum class Attribute {
    Normal,
    Position,
    UV,
    Index,
    Tangent,
    Bitangent,
    Color,
    BlendWeight,
    BlendIndices
};
struct Settings {
    Mode mode{Mode::Solid};
    Attribute attribute{Attribute::Normal};
    int attributeChannel{}, uvChannel{};
    size_t influenceSlot{};
    std::optional<size_t> selectedVertex;
    int backgroundIndex{-1}; // Model texture index, or textures.size() for an external image.
    bool grayscale{}, showVertices{}, wireframe{};
    float pointSize{4}, speed{0.2f}, grid{10};
    Vec2 direction{1, 0};
    Color pointColor{};
};
Model loadModel(std::filesystem::path const &path);
Texture loadImage(std::filesystem::path const &path);
Color vertexColor(Vertex const &v, size_t index, Model const &model, Settings const &settings);
std::wstring describeVertex(Vertex const &v, size_t index, Model const &model, size_t influenceSlot = 0);
} // namespace viewer
