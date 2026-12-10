#ifdef GL_ES
precision highp float;
#endif
attribute vec4 a_position;
attribute vec2 a_texCoord;
attribute vec4 a_color;
uniform mat4 u_MVPMatrix;
varying vec2 v_uv;
varying vec4 v_color;

void main() {
    gl_Position = u_MVPMatrix * a_position;
    v_uv = a_texCoord;
    v_color = a_color;
}
