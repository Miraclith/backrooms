#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in float material;
uniform mat4 transform;
out vec3 p;
out vec3 n;
flat out int kind;
void main(){
    p=position;
    n=normal;
    kind=int(material);
    gl_Position=transform*vec4(position,1);
}
