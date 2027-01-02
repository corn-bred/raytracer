#version 430 core

in vec2 TexCoords;

out vec4 FragColor;

//G-buffers from deffered rendering

uniform sampler2D gPosition;

uniform samplerCube DepthMap;

uniform vec3 lightPos;
uniform vec3 viewPos;
uniform float FarPlane;

float ShadowCalculation(vec3 fragPos) {
    float ClosestDepth = texture(DepthMap, fragPos - lightPos).r;
    ClosestDepth *= FarPlane; //return to world space depth

    float CurrentDepth = distance(fragPos, lightPos);

    float bias = 0.05;
    float Shadow = CurrentDepth - bias > CurrentDepth ? 1.0 : 0.2;
    
    return Shadow;
}

void main () {
    vec3 FragPos = texture(gPosition, TexCoords).xyz;

    vec3 Lighting = vec3(ShadowCalculation(FragPos));
    FragColor = vec4(Lighting, 1.0);
}