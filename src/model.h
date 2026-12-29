#pragma once

#include <glad/glad.h> 

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "stb_image.h"
#include "stb_image_resize2.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include "shaders.h"
//#include "texturebuffer.h"
#include "objecthandler.h"

#include <string>
#include <fstream>
#include <sstream>
#include <iostream>
#include <map>
#include <vector>
#include <unordered_map>

struct Texture {
    GLuint ID;
    std::string type;
    std::string path;
};

// TEXTURE IS USELESS FOR NOW BUT ILL DO LATER

class Model {
    public:
    std::vector<Object> Objects;
    ComputeObjectArray objectHandler;
    std::vector<Texture> textures_loaded;

    GLuint TextureArrayID = 0;
    std::vector<std::string> textureCacheOrder;
    std::unordered_map<std::string, std::pair<Texture, size_t>> textureCache; //<path, <texture, index>>
    
        Model(const char *path) : objectHandler(Objects) {
            std::cerr << "Loading model...\n";
            loadModel(path);
            BuildTextureArray();
            std::cout << "Texture array ID: " << TextureArrayID << std::endl;
        }
        inline std::vector<Object> &GetObjectVector() {
            return Objects;
        }
        inline GLuint GetTextureArrayID() {
            return TextureArrayID;
        }
    private:
        // model data
        std::string directory;

        void loadModel(std::string path) {
            Assimp::Importer import;
            std::cerr << "Importing scene...\n";
            const aiScene *scene = import.ReadFile(path, aiProcess_Triangulate | aiProcess_JoinIdenticalVertices | aiProcess_CalcTangentSpace);	
	
            if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode) 
            {
                std::cout << "ASSIMP ERROR:" << import.GetErrorString() << std::endl;
                return;
            }
            directory = path.substr(0, path.find_last_of('/'));
            std::cerr << "Scene imported. Processing nodes and data...\n";
            processNode(scene->mRootNode, scene);
            std::cerr << "Data and nodes processed.\n";
        }

        void processNode(aiNode *node, const aiScene *scene) {

            //cerr << "Processing meshes in scene...\n";

            for (unsigned int i = 0; i < node->mNumMeshes; i++) {
                aiMesh *mesh = scene->mMeshes[node->mMeshes[i]]; 
                processMesh(mesh, scene);

                //cerr << "Mesh returned successfully.\n";
            }

            //cerr << "Meshes processed. Processing the nodes...\n";
            
            for (unsigned int i = 0; i < node->mNumChildren; i++) {
                processNode(node->mChildren[i], scene);
            }
        }  

        void processMesh(aiMesh *mesh, const aiScene *scene) {
            float Scale = 0.7f;

            //// process material

            //cerr << "Material processing...\n";

            int DiffuseIndex, SpecularIndex, NormalIndex;

            if(mesh->mMaterialIndex >= 0) {

                //cerr << "Mesh has material index.\n";

                aiMaterial *material = scene->mMaterials[mesh->mMaterialIndex];

                std::vector<Texture> diffuseMaps = loadMaterialTextures(material, aiTextureType_DIFFUSE, "texture_diffuse", DiffuseIndex);
                //std::cout << "Inserting diffuse textures...\n";
                textures_loaded.insert(textures_loaded.end(), diffuseMaps.begin(), diffuseMaps.end());
                //std::cout << "Diffuse textures loaded.";

                std::vector<Texture> specularMaps = loadMaterialTextures(material, aiTextureType_SPECULAR, "texture_specular", SpecularIndex);
                //std::cout << "Inserting specular textures...\n";
                textures_loaded.insert(textures_loaded.end(), specularMaps.begin(), specularMaps.end());
                //std::cout << "Specular textures loaded.\n";

                std::vector<Texture> normalMaps = loadMaterialTextures(material, aiTextureType_NORMALS, "texture_normal", NormalIndex);
                //std::cout << "Inserting normal textures...\n";
                textures_loaded.insert(textures_loaded.end(), normalMaps.begin(), normalMaps.end());
                //std::cout << "Normal textures loaded.\n";
            }

            //cerr << "EBO creation\n";

            // indices

            for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
                //std::cout << "New triangle" << std::endl;
                Triangle tri;
                aiFace face = mesh->mFaces[i];
                unsigned int i0 = face.mIndices[0];
                unsigned int i1 = face.mIndices[1];
                unsigned int i2 = face.mIndices[2];

                //std::cout << "Flag 1" << std::endl;

                tri.v0.Position = glm::vec3(mesh->mVertices[i0].x, mesh->mVertices[i0].y, mesh->mVertices[i0].z) * Scale;
                if (mesh->mTextureCoords[0]) { // does the mesh contain texture coordinates?
                    glm::vec2 vec;
                    vec.x = mesh->mTextureCoords[0][i0].x; 
                    vec.y = mesh->mTextureCoords[0][i0].y;
                    tri.v0.TexCoords = vec;
                } else {
                    tri.v0.TexCoords = glm::vec2(0.0f);
                }
                if (mesh->HasNormals()) { //normal add
                    tri.v0.Normal.x = mesh->mNormals[i0].x;
                    tri.v0.Normal.y = mesh->mNormals[i0].y;
                    tri.v0.Normal.z = mesh->mNormals[i0].z; 
                }
                if (mesh->HasTangentsAndBitangents()) {
                    tri.v0.Tangent.x = mesh->mTangents[i0].x;
                    tri.v0.Tangent.y = mesh->mTangents[i0].y; 
                    tri.v0.Tangent.z = mesh->mTangents[i0].z;

                    tri.v0.Bitangent.x = mesh->mBitangents[i0].x; 
                    tri.v0.Bitangent.y = mesh->mBitangents[i0].y;
                    tri.v0.Bitangent.z = mesh->mBitangents[i0].z;
                }

                tri.v1.Position = glm::vec3(mesh->mVertices[i1].x, mesh->mVertices[i1].y, mesh->mVertices[i1].z) * Scale;
                if (mesh->mTextureCoords[0]) { // does the mesh contain texture coordinates?
                    glm::vec2 vec;
                    vec.x = mesh->mTextureCoords[0][i1].x; 
                    vec.y = mesh->mTextureCoords[0][i1].y;
                    tri.v1.TexCoords = vec;
                } else {
                    tri.v1.TexCoords = glm::vec2(0.0f);
                }
                if (mesh->HasNormals()) { //normal add
                    tri.v1.Normal.x = mesh->mNormals[i1].x;
                    tri.v1.Normal.y = mesh->mNormals[i1].y;
                    tri.v1.Normal.z = mesh->mNormals[i1].z; 
                }
                if (mesh->HasTangentsAndBitangents()) {
                    tri.v1.Tangent.x = mesh->mTangents[i1].x;
                    tri.v1.Tangent.y = mesh->mTangents[i1].y; 
                    tri.v1.Tangent.z = mesh->mTangents[i1].z;

                    tri.v1.Bitangent.x = mesh->mBitangents[i1].x; 
                    tri.v1.Bitangent.y = mesh->mBitangents[i1].y;
                    tri.v1.Bitangent.z = mesh->mBitangents[i1].z;
                }

                tri.v2.Position = glm::vec3(mesh->mVertices[i2].x, mesh->mVertices[i2].y, mesh->mVertices[i2].z) * Scale;
                if (mesh->mTextureCoords[0]) { // does the mesh contain texture coordinates?
                    glm::vec2 vec;
                    vec.x = mesh->mTextureCoords[0][i2].x; 
                    vec.y = mesh->mTextureCoords[0][i2].y;
                    tri.v2.TexCoords = vec;
                } else {
                    tri.v2.TexCoords = glm::vec2(0.0f);
                }   
                if (mesh->HasNormals()) { //normal add
                    tri.v2.Normal.x = mesh->mNormals[i2].x;
                    tri.v2.Normal.y = mesh->mNormals[i2].y;
                    tri.v2.Normal.z = mesh->mNormals[i2].z; 
                }
                if (mesh->HasTangentsAndBitangents()) {
                    tri.v2.Tangent.x = mesh->mTangents[i2].x;
                    tri.v2.Tangent.y = mesh->mTangents[i2].y; 
                    tri.v2.Tangent.z = mesh->mTangents[i2].z;

                    tri.v2.Bitangent.x = mesh->mBitangents[i2].x; 
                    tri.v2.Bitangent.y = mesh->mBitangents[i2].y;
                    tri.v2.Bitangent.z = mesh->mBitangents[i2].z;
                }

                aiMaterial* mat = scene->mMaterials[mesh->mMaterialIndex];
                aiColor3D EmissiveColor(0.0f, 0.0f, 0.0f);
                float EmissiveIntensity = 1.0f;

                //std::cout << "Pushing triangle..." << std::endl;

                if (mat->Get(AI_MATKEY_COLOR_EMISSIVE, EmissiveColor) == AI_SUCCESS && (EmissiveColor.r > 0.0 || EmissiveColor.g > 0.0 || EmissiveColor.b > 0.0)) {
                    mat->Get(AI_MATKEY_EMISSIVE_INTENSITY, EmissiveIntensity);
                    objectHandler.addTriangleEmission(tri.v0, tri.v1, tri.v2, glm::vec3(EmissiveColor.r, EmissiveColor.g, EmissiveColor.b) * EmissiveIntensity);
                } else {
                    objectHandler.addTriangle(tri.v0, tri.v1, tri.v2, glm::vec3(1.0), 1.0, DiffuseIndex, SpecularIndex, NormalIndex); //temp colour
                }
                //std::cout << "Triangle pushed." << std::endl;
            }  

            //std::cout << "Mesh processing complete. Returning...\n";
            std::cout << "Mesh has " << mesh->mNumVertices << " vertices and " << mesh->mNumFaces << " faces." << std::endl;
        }  

        std::vector<Texture> loadMaterialTextures(aiMaterial *mat, aiTextureType type, std::string typeName, int &TexIndex) {
            //cerr << "Loading textures...\n";

            std::vector<Texture> textures;
            //std::cout << "Material count: " << mat->GetTextureCount(type) << "\n";

            //std::cout << mat->GetTextureCount(type) << std::endl;
            TexIndex = 0;
            if (mat->GetTextureCount(type) == 0) TexIndex = -1;

            for (unsigned int i = 0; i < mat->GetTextureCount(type); i++) {
                //std::cout << "Material #" << i << "\n";

                aiString str;
                mat->GetTexture(type, i, &str);

                std::string fullPath = directory + '/' + str.C_Str();

                std::cout << "Looking up: " << fullPath << "... ";

                auto it = textureCache.find(fullPath);
                if (it != textureCache.end()) { //if already loaded
                    textures.push_back(it->second.first);
                    std::cout << "already loaded." << std::endl;
                    TexIndex = it->second.second;
                    continue;
                }
                Texture texture;
                texture.ID = TextureFromFile(str.C_Str(), directory);
                texture.type = typeName;
                texture.path = fullPath;
                textures.push_back(texture);
                textures_loaded.push_back(texture); // add to loaded textures

                textureCache[fullPath].first = texture;

                std::cout << "new texture, type " << typeName << ", binded to TexIndex = " << textureCacheOrder.size() << std::endl;
                TexIndex = textureCacheOrder.size();
                textureCacheOrder.push_back(fullPath);

                textureCache[fullPath].second = TexIndex;
            }

            //std::cout << "Textures all loaded. Returning...\n";
            return textures;
        } 

        void BuildTextureArray() { //GL_TEXTURE_2D_ARRAY
            if (textures_loaded.empty()) return; //most obvious check ever?

            glm::ivec2 MaxSize(0); //maximum size of a texture

            for (auto &texIt : textureCache) {
                Texture &Tex = texIt.second.first;
                glm::ivec2 Size;
                stbi_info(Tex.path.c_str(), &Size.x, &Size.y, nullptr); //idc about channel #
                MaxSize = glm::ivec2(glm::max(MaxSize.x, Size.x), glm::max(MaxSize.y, Size.y));
            }
            //MaxSize /= 2;

            std::cout << "MaxSize: " << MaxSize.x << "x" << MaxSize.y << std::endl;

            glGenTextures(1, &TextureArrayID);
            glBindTexture(GL_TEXTURE_2D_ARRAY, TextureArrayID);
            glTexStorage3D(GL_TEXTURE_2D_ARRAY, 1, GL_RGBA8, MaxSize.x, MaxSize.y, textures_loaded.size()); //depth = size of textures_loaded

            for (int index = 0; index < textureCacheOrder.size(); index++) {
                std::string key = textureCacheOrder[index];
                Texture &Tex = textureCache[key].first;
                std::cout << "Texture #" << index << ": " << key << std::endl;

                glm::ivec2 size;
                stbi_set_flip_vertically_on_load(false);
                unsigned char *data = stbi_load(Tex.path.c_str(), &size.x, &size.y, nullptr, 4); //req_comp is requested components (components = colour components = channels)
                unsigned char *resizedData = stbir_resize_uint8_linear(data, size.x, size.y, 0, nullptr, MaxSize.x, MaxSize.y, 0, STBIR_RGBA);

                if (data) { //does data exist?? if so then write it to the 2d texture array
                    glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, index, MaxSize.x, MaxSize.y, 1, GL_RGBA, GL_UNSIGNED_BYTE, resizedData);

                    //free it now since it exists it needs to be unloaded
                    stbi_image_free(resizedData);
                    stbi_image_free(data);
                }
            }

            //final stuff
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

            glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
            //reset
        }

        unsigned int TextureFromFile(const char *path, const std::string &directory) {
            std::string filename = std::string(path);
            filename = directory + '/' + filename;
            //std::cout << "Loading texture: " << filename << std::endl;

            unsigned int textureID;
            glGenTextures(1, &textureID);

            stbi_set_flip_vertically_on_load(true);

            int width, height, nrComponents;
            unsigned char *data = stbi_load(filename.c_str(), &width, &height, &nrComponents, 0);

            if (data) {
                GLenum format;
                if (nrComponents == 1)
                    format = GL_RED;
                else if (nrComponents == 3)
                    format = GL_RGB;
                else if (nrComponents == 4)
                    format = GL_RGBA;

                glBindTexture(GL_TEXTURE_2D, textureID);
                glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
                glGenerateMipmap(GL_TEXTURE_2D);

                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

                stbi_image_free(data);
            }
            else {
                std::cout << "Texture failed to load at path: " << path << std::endl;
                stbi_image_free(data);
            }

        return textureID;
    }
};