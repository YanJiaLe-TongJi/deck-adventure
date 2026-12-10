#ifdef GL_ES
precision highp float;
#endif
attribute vec4 a_position;
attribute vec2 a_texCoord;
uniform mat4 u_MVPMatrix;
varying vec2 v_uv;
void main() { gl_Position=u_MVPMatrix*a_position; v_uv=a_texCoord; }

