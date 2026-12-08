#ifdef GL_ES
precision highp float;
#define HD2D_INTERP mediump
#else
#define HD2D_INTERP
#endif
attribute vec4 a_position;
attribute vec2 a_texCoord;
attribute vec4 a_color;
uniform mat4 u_MVPMatrix;
varying HD2D_INTERP vec2 v_uv;
varying HD2D_INTERP vec4 v_color;

void main() {
    // Cocos Sprite has already transformed the batched vertices to world space.
    gl_Position = u_MVPMatrix * a_position;
    v_uv = a_texCoord;
    v_color = a_color;
}
