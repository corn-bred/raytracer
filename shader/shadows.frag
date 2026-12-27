#version 430 core

in vec4 FragPos;

uniform vec3 LightPosTmp; //does this mean it only works for 1 light?
uniform float FarPlane;

void main () {
    //find our own depth
    float LightDist = distance(FragPos.xyz, LightPosTmp);
    LightDist /= FarPlane;

    gl_FragDepth = LightDist;
}