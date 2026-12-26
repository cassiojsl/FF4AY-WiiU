#version 450
// The same sums as im3d's, without fog. Matrices by columns.
layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec4 in_color;
layout(location = 2) in vec2 in_tex0;
layout(location = 0) out vec4 color;
layout(location = 1) out vec2 at;
uniform mat4 projection;
uniform mat4 position;

void main() {
  gl_Position = projection * (position * vec4(in_pos, 1.0));
  color = in_color;
  at = vec2(in_tex0.x, 1.0 - in_tex0.y);
}
