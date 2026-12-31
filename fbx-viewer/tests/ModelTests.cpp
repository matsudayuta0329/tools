#include "../src/Model.h"
#include "../src/Shaders.h"
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <assimp/Exporter.hpp>
#include <assimp/scene.h>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>

using namespace viewer;
void require(bool condition, char const *message) {
    if (!condition)
        throw std::runtime_error(message);
}
bool approximately(float a, float b) {
    return std::abs(a - b) < 0.001f;
}
template <class F> void rejects(F f) {
    bool failed = false;
    try {
        f();
    } catch (std::runtime_error const &) {
        failed = true;
    }
    require(failed, "Invalid input was accepted");
}
void fixture(std::filesystem::path const &path, bool attributes, char const *format = "fbxa",
             bool mirror = false, bool skin = false) {
    aiScene scene;
    scene.mRootNode = new aiNode("Root");
    scene.mNumMaterials = 1;
    scene.mMaterials = new aiMaterial *[1]{new aiMaterial};
    scene.mNumMeshes = 1;
    scene.mMeshes = new aiMesh *[1]{new aiMesh};
    auto mesh = scene.mMeshes[0];
    mesh->mName = aiString("Triangle");
    mesh->mPrimitiveTypes = aiPrimitiveType_TRIANGLE;
    mesh->mNumVertices = 3;
    mesh->mVertices = new aiVector3D[3]{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    mesh->mNumFaces = 1;
    mesh->mFaces = new aiFace[1];
    mesh->mFaces[0].mNumIndices = 3;
    mesh->mFaces[0].mIndices = new unsigned[3]{0, 1, 2};
    if (attributes) {
        mesh->mNormals = new aiVector3D[3]{{0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
        mesh->mTextureCoords[0] = new aiVector3D[3]{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
        mesh->mTextureCoords[1] = new aiVector3D[3]{{0.2f, 0.2f, 0}, {0.8f, 0.2f, 0}, {0.2f, 0.8f, 0}};
        mesh->mNumUVComponents[0] = mesh->mNumUVComponents[1] = 2;
        mesh->mColors[0] = new aiColor4D[3]{{1, 0, 0, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}};
    }
    scene.mRootNode->mNumChildren = 1;
    scene.mRootNode->mChildren = new aiNode *[1]{new aiNode("Translated")};
    auto node = scene.mRootNode->mChildren[0];
    node->mParent = scene.mRootNode;
    node->mTransformation.a4 = 2;
    node->mTransformation.b4 = 3;
    node->mTransformation.c4 = 4;
    if (mirror)
        node->mTransformation.a1 = -2;
    node->mNumMeshes = 1;
    node->mMeshes = new unsigned[1]{0};
    if (skin) {
        mesh->mNumBones = node->mNumChildren = 6;
        mesh->mBones = new aiBone *[6];
        node->mChildren = new aiNode *[6];
        float weights[]{0.05f, 0.1f, 0.15f, 0.2f, 0.25f, 0.25f};
        for (unsigned i = 0; i < 6; ++i) {
            auto name = "Joint" + std::to_string(i);
            node->mChildren[i] = new aiNode(name);
            node->mChildren[i]->mParent = node;
            auto bone = mesh->mBones[i] = new aiBone;
            bone->mName = aiString(name);
            bone->mNumWeights = i == 0 ? 2 : 1;
            bone->mWeights = new aiVertexWeight[bone->mNumWeights];
            bone->mWeights[0] = aiVertexWeight(0, weights[i]);
            if (i == 0)
                bone->mWeights[1] = aiVertexWeight(1, 0.4f);
        }
    }
    Assimp::Exporter exporter;
    auto blob = exporter.ExportToBlob(&scene, format);
    require(blob != nullptr, exporter.GetErrorString());
    std::ofstream file(path, std::ios::binary);
    file.write(static_cast<char const *>(blob->data), static_cast<std::streamsize>(blob->size));
    require(file.good(), "Cannot write fixture");
}
// PMX 2.0, UTF-8, one-byte indices, one triangle bound to one bone.
void pmxFixture(std::filesystem::path const &path) {
    std::ofstream file(path, std::ios::binary);
    auto write = [&](auto value) { file.write(reinterpret_cast<char const *>(&value), sizeof value); };
    auto string = [&](std::string const &value) {
        write(static_cast<int>(value.size()));
        file << value;
    };
    file << "PMX ";
    write(2.f);
    file.write("\x08\x01\x00\x01\x01\x01\x01\x01\x01", 9);
    string("Triangle");
    string("");
    string(std::string(512, ' '));
    string("");
    write(3);
    for (Vec3 p : {Vec3{}, Vec3{1, 0, 0}, Vec3{0, 1, 0}}) {
        write(p);
        write(Vec3{0, 0, 1});
        write(Vec2{p.x, p.y});
        write(uint16_t{}); // BDEF1, bone 0
        write(1.f);
    }
    write(3);
    file.write("\0\1\2", 3);
    write(1);
    string("red.bmp");
    write(1);
    string("Face");
    string("Face");
    write(Color{});
    write(Vec3{});
    write(0.f);
    write(Vec3{});
    write(uint8_t{});
    write(Color{});
    write(0.f);
    file.write("\0\xff\0\1\0", 5); // diffuse, sphere, sphere mode, shared toon, toon index
    string("");
    write(3);
    write(1);
    string("Root");
    string("Root");
    write(Vec3{});
    write(uint8_t{255});
    write(0);
    write(uint16_t{});
    write(Vec3{0, 1, 0});
    for (int i = 0; i < 4; ++i)
        write(0);
}
int wmain(int argc, wchar_t **argv) {
    try {
        require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization failed");
        for (int i = 1; i < argc; ++i) {
            auto sample = loadModel(argv[i]);
            std::cout << "Loaded " << sample.indices.size() / 3 << " triangles, "
                      << sample.ranges.size() << " ranges, " << sample.textures.size() << " images, "
                      << sample.failedTextures << " failed\n";
            size_t bytes = 0;
            for (size_t t = 0; t < sample.textures.size(); ++t) {
                auto const &image = sample.textures[t];
                bytes += image.rgba.size();
                auto utf8 = std::filesystem::path(image.name).u8string();
                std::cout << "Image " << t << " " << image.width << "x" << image.height << " "
                          << reinterpret_cast<char const *>(utf8.c_str()) << " materials:";
                for (size_t m = 0; m < sample.materials.size(); ++m)
                    for (auto layer : sample.materials[m].layers)
                        if (layer == t)
                            std::cout << " " << m;
                std::cout << "\n";
            }
            std::cout << "Decoded " << bytes / (1024 * 1024) << " MiB\n";
        }
        for (auto stage : {std::pair{"VS", "vs_5_0"}, std::pair{"PS", "ps_5_0"}, std::pair{"GS", "gs_5_0"}}) {
            Microsoft::WRL::ComPtr<ID3DBlob> code, errors;
            auto hr = D3DCompile(shader, sizeof(shader) - 1, nullptr, nullptr, nullptr, stage.first,
                                 stage.second, D3DCOMPILE_ENABLE_STRICTNESS, 0, &code, &errors);
            if (FAILED(hr))
                throw std::runtime_error(errors ? static_cast<char const *>(errors->GetBufferPointer())
                                                : "Shader compilation failed");
        }
        std::filesystem::path directory = L"build/test-data";
        std::filesystem::create_directories(directory);
        unsigned char bmp[58] = {
            'B','M',58,0,0,0,0,0,0,0,54,0,0,0,40,0,0,0,1,0,0,0,1,0,0,0,1,0,24,0,
            0,0,0,0,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,255,0};
        std::ofstream(directory / "red.bmp", std::ios::binary)
            .write(reinterpret_cast<char const *>(bmp), sizeof bmp);
        std::swap(bmp[54], bmp[56]);
        auto background = loadImage(directory / "red.bmp");
        require(background.name == L"red.bmp" && background.rgba == std::vector<uint8_t>{255, 0, 0, 255},
                "External UV background decoding failed");
        rejects([&] { loadImage(directory / "missing-background.png"); });
        std::ofstream(directory / "blue.bmp", std::ios::binary)
            .write(reinterpret_cast<char const *>(bmp), sizeof bmp);
        auto obj = directory / L"三角形.OBJ";
        std::ofstream(directory / "test.mtl") << "newmtl Red\nKd 1 1 1\nmap_Kd red.bmp\n"
                                                 "newmtl Green\nKd 0 1 0\nmap_Kd missing.png\n"
                                                 "newmtl Blue\nKd 1 1 1\nmap_Kd blue.bmp\n"
                                                 "newmtl Alias\nKd 1 1 1\nmap_Kd RED.BMP\n";
        std::ofstream(obj) << "mtllib test.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\n"
                              "usemtl Red\nf 1/1 2/2 3/3\nusemtl Green\nf 3/3 2/2 1/1\n"
                              "usemtl Blue\nf 1/1 2/2 3/3\nusemtl Alias\nf 1/1 2/2 3/3\n";
        auto pmx = directory / L"三角形.pmx";
        pmxFixture(pmx);
        for (auto const &input : {obj, pmx}) {
            auto loaded = loadModel(input);
            require(loaded.uvMask == 1 && loaded.ranges.at(0).count == 3, "Missing triangle or UV");
            require(loaded.materials.at(loaded.ranges[0].material).layers == std::vector<uint32_t>{0} &&
                        loaded.textures.at(0).rgba == std::vector<uint8_t>{255, 0, 0, 255},
                    "Texture decoding or material assignment failed");
            if (input == obj) {
                auto second = loaded.ranges.at(1);
                require(loaded.failedTextures == 1 && loaded.materials.at(loaded.ranges.at(3).material).layers ==
                            loaded.materials.at(loaded.ranges.at(0).material).layers,
                        "Texture aliases or missing image count incorrect");
                auto green = loaded.materials.at(second.material);
                require(second.first == 3 && green.layers.empty() && green.diffuse.g == 1 &&
                            green.diffuse.r == 0, "Missing image fallback failed");
                auto third = loaded.ranges.at(2);
                require(third.firstVertex == 6 && third.vertexCount == 3 &&
                            std::filesystem::equivalent(loaded.textures.at(1).sourcePath, directory / "blue.bmp"),
                        "Texture source or mesh vertex range missing");
                require(loaded.textures.size() == 2 &&
                            loaded.materials.at(third.material).layers == std::vector<uint32_t>{1} &&
                            loaded.textures.at(1).rgba == std::vector<uint8_t>{0, 0, 255, 255},
                        "Multiple material textures were not preserved");
            } else {
                require(loaded.maxInfluences == 1, "Missing PMX weights");
            }
        }
        auto manyPath = directory / "many.obj";
        {
            std::ofstream objFile(manyPath), mtl(directory / "many.mtl");
            objFile << "mtllib many.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\n";
            for (unsigned i = 0; i < 21; ++i) {
                auto name = "image" + std::to_string(i);
                bmp[55] = static_cast<unsigned char>(i);
                std::ofstream(directory / (name + ".bmp"), std::ios::binary)
                    .write(reinterpret_cast<char const *>(bmp), sizeof bmp);
                mtl << "newmtl " << name << "\nKd 1 1 1\nmap_Kd " << name << ".bmp\n";
                objFile << "usemtl " << name << "\nf 1/1 2/2 3/3\n";
            }
        }
        auto many = loadModel(manyPath);
        require(many.textures.size() == 21 && many.ranges.size() == 21,
                "Per-material layer limit was applied to the entire model");
        auto path = directory / L"日本語モデル.fbx";
        fixture(path, true);
        auto model = loadModel(path);
        require(model.vertices.size() == 3 && model.indices.size() == 3, "Triangle topology mismatch");
        require(approximately(model.minimum.x, 2) && approximately(model.minimum.y, 3) &&
                    approximately(model.minimum.z, 4),
                "Node transform not applied");
        require(model.uvMask == 3 && model.colorMask == 1, "Attribute channels lost");
        require(approximately(model.vertices[0].normal.z, 1), "Normal transform incorrect");
        require(describeVertex(model.vertices[0], 0, model).find(L"TEXCOORD1") != std::wstring::npos,
                "Hover data missing UV1");
        Settings settings;
        for (auto format : {"fbxa", "fbx"}) {
            auto skinPath = directory / (std::string("skin-") + format + ".fbx");
            fixture(skinPath, true, format, false, true);
            auto skin = loadModel(skinPath);
            require(skin.maxInfluences == 6 && skin.bones.size() == 6, "Bone influences truncated");
            auto const &weighted = skin.vertices[0];
            require(weighted.influences.size() == 6, "Six weights not retained");
            require(approximately(weighted.influences[0].weight, 0.05f), "Weight changed");
            require(approximately(skin.vertices[1].influences[0].weight, 0.4f), "Weights were normalized");
            require(skin.vertices[2].influences.empty(), "Invented unweighted vertex data");
            Settings blend;
            blend.attribute = Attribute::BlendWeight;
            blend.influenceSlot = 5;
            auto mapped = vertexColor(weighted, 0, skin, blend);
            require(approximately(mapped.r, 0.25f), "Late influence not visualized");
            blend.attribute = Attribute::BlendIndices;
            mapped = vertexColor(weighted, 0, skin, blend);
            require(approximately(mapped.r, 1), "Bone index mapping incorrect");
            blend.influenceSlot = 6;
            mapped = vertexColor(weighted, 0, skin, blend);
            require(mapped.r == 1 && mapped.g == 0 && mapped.b == 1, "Missing influence not marked");
            auto description = describeVertex(weighted, 0, skin);
            require(description.find(L"Joint5") != std::wstring::npos &&
                        description.find(L"BLENDWEIGHT") != std::wstring::npos &&
                        description.find(L"Weight sum: 1.00000") != std::wstring::npos,
                    "Skin hover information missing");
        }
        settings.attribute = Attribute::Normal;
        auto color = vertexColor(model.vertices[0], 0, model, settings);
        require(approximately(color.r, 0.5f) && approximately(color.b, 1), "Normal color mapping incorrect");
        settings.attribute = Attribute::Position;
        color = vertexColor(model.vertices[0], 0, model, settings);
        require(approximately(color.r, 0) && approximately(color.b, 0.5f),
                "Position range mapping incorrect");
        settings.attribute = Attribute::Index;
        color = vertexColor(model.vertices[2], 2, model, settings);
        require(approximately(color.r, 1), "Index mapping incorrect");
        settings.attribute = Attribute::UV;
        settings.attributeChannel = 7;
        color = vertexColor(model.vertices[0], 0, model, settings);
        require(approximately(color.r, 1) && approximately(color.g, 0) && approximately(color.b, 1),
                "Missing attribute marker incorrect");
        settings.attribute = Attribute::Color;
        settings.attributeChannel = 0;
        settings.grayscale = true;
        color = vertexColor(model.vertices[0], 0, model, settings);
        require(approximately(color.r, color.g) && approximately(color.g, color.b),
                "Grayscale mapping incorrect");
        auto missing = directory / L"no-attributes.fbx";
        fixture(missing, false);
        auto bare = loadModel(missing);
        require(bare.uvMask == 0 && bare.colorMask == 0, "Invented missing channels");
        require(approximately(bare.vertices[0].normal.z, 1), "Generated normal incorrect");
        auto binary = directory / L"binary.fbx";
        fixture(binary, true, "fbx");
        auto binaryModel = loadModel(binary);
        require(binaryModel.indices.size() == 3 && binaryModel.uvMask == 3, "Binary FBX failed");
        auto mirrored = directory / L"mirrored.fbx";
        fixture(mirrored, true, "fbxa", true);
        auto flipped = loadModel(mirrored);
        require(approximately(flipped.minimum.x, 0) && approximately(flipped.maximum.x, 2),
                "Negative scale bounds incorrect");
        auto a = flipped.vertices[flipped.indices[0]], b = flipped.vertices[flipped.indices[1]],
             c = flipped.vertices[flipped.indices[2]];
        require(dot(normalized(cross(b.position - a.position, c.position - a.position)), a.normal) > 0.99f,
                "Mirrored winding does not match normals");
        auto broken = directory / L"broken.fbx";
        std::ofstream(broken) << "not an FBX";
        rejects([&] { loadModel(broken); });
        auto empty = directory / L"empty.fbx";
        std::ofstream{empty};
        rejects([&] { loadModel(empty); });
        rejects([&] { loadModel(directory / L"missing.fbx"); });
        auto unsupported = directory / L"wrong.txt";
        std::ofstream(unsupported) << "unsupported";
        rejects([&] { loadModel(unsupported); });
        CoUninitialize();
        std::cout << "PASS: OBJ/MTL, PMX, textures, ASCII/binary FBX, Unicode path, hierarchy transform, UV channels, color, "
                     "generated normals, attribute mapping, and invalid input\n";
        return 0;
    } catch (std::exception const &e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
