#version 130

// LiquidFVD tilt tracks: vertices of a tilt track turn about the train's middle
in int aNode;
uniform int tiltCount;
uniform int tiltFrom[4];
uniform int tiltTo[4];
uniform mat4 tiltMatrix[4];
mat4 tiltOf()
{
    for(int i = 0; i < 4; ++i) {
        if(i >= tiltCount) break;
        if(aNode >= tiltFrom[i] && aNode <= tiltTo[i]) return tiltMatrix[i];
    }
    return mat4(1.0);
}

in vec3 aPosition;
uniform vec3 lightDir;
uniform mat4 projectionMatrix;
uniform mat4 modelMatrix;
uniform mat4 anchorBase;
out vec4 pos;

void main(void)
{
    pos = anchorBase * (tiltOf() * vec4(aPosition, 1));
    gl_Position = projectionMatrix * modelMatrix * pos;
}
