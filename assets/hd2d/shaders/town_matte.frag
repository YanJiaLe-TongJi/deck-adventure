#ifdef GL_ES
precision highp float;
#endif
uniform sampler2D u_texture;
uniform sampler2D u_windows;
uniform sampler2D u_contact;
uniform vec4 u_lamp0;
uniform vec4 u_lamp1;
uniform vec4 u_lamp2;
uniform vec4 u_surface; // water, six-frame flame, window mask, unlit sky/ember
uniform float u_time;
uniform float u_repeat;
varying vec2 v_uv;
varying vec3 v_world;
varying vec3 v_normal;

float falloff(vec4 lamp) {
    vec3 d = lamp.xyz - v_world;
    float r2 = dot(d, d);
    float f = max(0.0, 1.0 - r2 / 55.0);
    return lamp.w * f * f / (1.0 + 0.52 * r2)
        * (0.94 + 0.06 * sin(u_time * 6.4 + lamp.x * 2.0));
}
void main() {
    vec2 uv = v_uv;
    if (u_surface.x > .5) uv.y += mod(floor(u_time * 9.0), 64.0) / 64.0;
    if (u_surface.y > .5) uv.x += mod(floor(u_time * 8.0), 6.0) / 6.0;
    // Some GLES backends clamp NPOT textures (e.g. the native 96 x 42 pavers).
    if (u_repeat > .5) uv = fract(uv);
    vec4 texColor = texture2D(u_texture, uv);
    if (texColor.a < 0.5) discard;
    vec3 base = texColor.rgb / max(texColor.a, 0.01);
    vec3 n = normalize(v_normal);
    float sky = max(0.0, dot(n, normalize(vec3(-.46, .77, .48))));
    vec3 light = vec3(.57,.64,.79) + vec3(.28,.29,.30) * sky;
    vec2 contactUV = (v_world.xz + vec2(72.0)) / 144.0;
    light *= mix(1.0, texture2D(u_contact, contactUV).r, smoothstep(.42,.80,n.y));
    float warm = falloff(u_lamp0) + falloff(u_lamp1) + falloff(u_lamp2);
    vec3 c = base * (light + vec3(1.06,.49,.17) * warm);
    if (u_surface.z > .5) c += texture2D(u_windows, v_uv).rgb * vec3(.94,.68,.32);
    if (u_surface.y + u_surface.w > .5) c = base * (u_surface.y > .5 ? 1.35 : .94);
    gl_FragColor = vec4(c, 1.0);
}
