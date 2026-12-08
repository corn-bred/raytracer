#version 430 core

out vec3 Normal;
out vec3 FragPos;
out vec2 TexCoords;
out mat3 TBN;

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;
layout (location = 3) in vec3 aTangent;
layout (location = 4) in vec3 aBitangent;

uniform mat4 model;

uniform mat4 view;
uniform mat4 prevView;

uniform mat4 projection;
uniform mat4 prevProjection;

uniform mat3 normalMatrix;

uniform vec3 Tangent;
uniform vec3 Bitangent;

void main () {
    vec4 ClipPos = projection * view * model * vec4(aPos, 1.0f);
    
    gl_Position = ClipPos;
    FragPos = vec3(model * vec4(aPos, 1.0));
    Normal = normalMatrix * aNormal;
    TexCoords = aTexCoords;

    vec3 T = normalize(vec3(model * vec4(aTangent, 0.0)));
    vec3 B = normalize(vec3(model * vec4(aBitangent, 0.0)));
    vec3 N = normalize(vec3(model * vec4(aNormal, 0.0)));
    TBN = mat3(T, B, N);
}