#include "shaders.h"

Shader::Shader(const char* vertexFilePath, const char* fragmentFilePath, const char* geometryFilePath = nullptr) {
    bool usingGeom = geometryFilePath == nullptr;
    std::string vertexCode, fragmentCode, geometryCode;
    std::ifstream vertFile, fragFile, geomFile;

    vertFile.exceptions(std::ifstream::failbit | std::ifstream::badbit);
    fragFile.exceptions(std::ifstream::failbit | std::ifstream::badbit);
    if (usingGeom)
        geomFile.exceptions(std::ifstream::failbit | std::ifstream::badbit);

    if (usingGeom)
        std::cout << "trying to open: \"" << vertexFilePath << "\", \"" << fragmentFilePath << "\", & \"" << geometryFilePath << "\"\n";
    else
        std::cout << "trying to open: \"" << vertexFilePath << "\"& \"" << fragmentFilePath << "\"\n";

    try {
        vertFile.open(vertexFilePath);
        fragFile.open(fragmentFilePath);
        if (usingGeom)
            geomFile.open(geometryFilePath);

        std::stringstream ssVertex, ssFragment, ssGeometry;

        ssVertex << vertFile.rdbuf();
        ssFragment << fragFile.rdbuf();
        if (usingGeom)
            ssGeometry << geomFile.rdbuf();

        vertFile.close();
        fragFile.close();
        if (usingGeom)
            geomFile.close();

        vertexCode = ssVertex.str();
        fragmentCode = ssFragment.str();
        if (usingGeom)
            geometryCode = ssGeometry.str();

    }

    catch(std::ifstream::failure e) {
        std::cout << "ERROR::SHADER::FILE_UNSUCCESSFULLY_READ\n";
    }

    const char *vShaderCode = vertexCode.c_str();
    const char *fShaderCode = fragmentCode.c_str();
    const char *gShaderCode; 
    if (usingGeom)
        gShaderCode = geometryCode.c_str();

    GLuint vertex, fragment, geometry;
    int success;
    char infolog[512];

    vertex = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertex, 1, &vShaderCode, NULL);
    glCompileShader(vertex);
    glGetShaderiv(vertex, GL_COMPILE_STATUS, &success);

    if (!success) {
        glGetShaderInfoLog(vertex, 512, NULL, infolog);
        std::cout << "On file \"" << vertexFilePath << "\": \nERROR::SHADER::VERTEX::COMPILATION_FAILED\nVertex code: \n" << vShaderCode << '\n' << infolog << std::endl;
    }

    fragment = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragment, 1, &fShaderCode, NULL);
    glCompileShader(fragment);
    glGetShaderiv(fragment, GL_COMPILE_STATUS, &success);

    if (!success) {
        glGetShaderInfoLog(fragment, 512, NULL, infolog);
        std::cout << "On file \"" << fragmentFilePath << "\": \nERROR::SHADER::FRAGMENT::COMPILATION_FAILED\nFragment code: \n" << fShaderCode << '\n' << infolog << std::endl;
    }
    if (usingGeom) {
        geometry = glCreateShader(GL_GEOMETRY_SHADER);
        glShaderSource(geometry, 1, &gShaderCode, NULL);
        glCompileShader(geometry);
        glGetShaderiv(geometry, GL_COMPILE_STATUS, &success);

        if (!success) {
            glGetShaderInfoLog(vertex, 512, NULL, infolog);
            std::cout << "On file \"" << geometryFilePath << "\": \nERROR::SHADER::GEOMETRY::COMPILATION_FAILED\nVertex code: \n" << gShaderCode << '\n' << infolog << std::endl;
        }
    }

    ID = glCreateProgram();
    glAttachShader(ID, vertex);
    glAttachShader(ID, fragment);
    if (usingGeom)
        glAttachShader(ID, geometry);
    glLinkProgram(ID);

    glGetProgramiv(ID, GL_LINK_STATUS, &success);
    if(!success) {
        glGetProgramInfoLog(ID,512, NULL,infolog);
        std::cout << "ERROR::SHADER::PROGRAM::LINKING_FAILED\n" << infolog << std::endl;
    }

    glDeleteShader(vertex);
    glDeleteShader(fragment);
    if (usingGeom)
        glDeleteShader(geometry);
    
}

void Shader::use() {
    glUseProgram(ID);
}

void Shader::setBool(const std::string &unifName, bool val) {
    glUniform1i(glGetUniformLocation(ID, unifName.c_str()), (int)(val) );
}

void Shader::setInt(const std::string &unifName, int val) {
    glUniform1i(glGetUniformLocation(ID, unifName.c_str()), val);
}

void Shader::setFloat(const std::string &unifName, float val) {
    glUniform1f(glGetUniformLocation(ID, unifName.c_str()), val);
}

void Shader::setVec2(const std::string &name, const glm::vec2 &value) { 
    glUniform2fv(glGetUniformLocation(ID, name.c_str()), 1, &value[0]); 
}
void Shader::setVec2(const std::string &name, float x, float y) { 
    glUniform2f(glGetUniformLocation(ID, name.c_str()), x, y); 
}

void Shader::setVec3(const std::string &name, const glm::vec3 &value) { 
    glUniform3fv(glGetUniformLocation(ID, name.c_str()), 1, &value[0]); 
}
void Shader::setVec3(const std::string &name, float x, float y, float z) { 
    glUniform3f(glGetUniformLocation(ID, name.c_str()), x, y, z); 
}

void Shader::setVec4(const std::string &name, const glm::vec4 &value) { 
    glUniform4fv(glGetUniformLocation(ID, name.c_str()), 1, &value[0]); 
}
void Shader::setVec4(const std::string &name, float x, float y, float z, float w) { 
    glUniform4f(glGetUniformLocation(ID, name.c_str()), x, y, z, w); 
}

void Shader::setMat2(const std::string &name, const glm::mat2 &mat) {
    glUniformMatrix2fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, &mat[0][0]);
}

void Shader::setMat3(const std::string &name, const glm::mat3 &mat) {
    glUniformMatrix3fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, &mat[0][0]);
}

void Shader::setMat4(const std::string &name, const glm::mat4 &mat) {
    glUniformMatrix4fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, &mat[0][0]);
}