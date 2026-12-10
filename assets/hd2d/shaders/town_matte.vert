#ifdef GL_ES
precision highp float;
#endif
attribute vec4 a_position;
attribute vec3 a_normal;
attribute vec2 a_texCoord;
uniform mat4 u_MVPMatrix;
uniform vec3 u_origin;
varying vec2 v_uv;
varying vec3 v_world;
varying vec3 v_normal;
void main() {
    gl_Position = u_MVPMatrix * a_position;
    v_world = a_position.xyz + u_origin;
    v_normal = a_normal;
    v_uv = a_texCoord;
}
