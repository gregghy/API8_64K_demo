#version 330
layout(location = 0) in vec3 vsiPosition;
layout(location = 2) in vec2 vsiTexCoord;
uniform vec4 rect;
out vec2 vsoTexCoord;
void main() {
  vec2 q = vsiPosition.xy * 0.5 + 0.5;
  vec2 p = rect.xy + q * rect.zw;
  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
  vsoTexCoord = vec2(vsiTexCoord.x, 1.0 - vsiTexCoord.y);
}
