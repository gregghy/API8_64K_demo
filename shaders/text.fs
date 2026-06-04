#version 330
in vec2 vsoTexCoord;
out vec4 fragColor;
uniform sampler2D tex;
uniform float alpha;
uniform vec3 tint;
void main() {
  vec4 c = texture(tex, vsoTexCoord);
  fragColor = vec4(c.rgb * tint, c.a * alpha);
}
