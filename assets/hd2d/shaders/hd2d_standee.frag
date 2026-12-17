#ifdef GL_ES
precision mediump float;
#define HD2D_INTERP mediump
#else
#define HD2D_INTERP
#endif
uniform sampler2D u_texture;
uniform vec3 u_ambientTint;
uniform vec4 u_flashColor;
uniform float u_premultiplied;
varying HD2D_INTERP vec2 v_uv;
varying HD2D_INTERP vec4 v_color;

void main() {
    vec4 texColor = texture2D(u_texture, v_uv);
    if (texColor.a < 0.5) discard;
    vec3 albedo = mix(texColor.rgb, texColor.rgb / texColor.a, u_premultiplied);
    vec3 lit = albedo * v_color.rgb * u_ambientTint;
    gl_FragColor = vec4(mix(lit, u_flashColor.rgb, clamp(u_flashColor.a, 0.0, 1.0)), 1.0);
}
