#ifdef GL_ES
precision highp float;
#endif
uniform sampler2D u_texture;
uniform sampler2D u_material;  // R water coverage, G waterfall coverage, B local heat/light.
uniform vec2 u_pixel;
uniform float u_seconds;
uniform float u_grade;
varying vec2 v_uv;
varying vec4 v_color;

void main() {
    vec3 mat = texture2D(u_material, v_uv).rgb;
    vec3 color = texture2D(u_texture, v_uv).rgb;
    vec2 px = v_uv / u_pixel;
    if (mat.r > 0.01) {
        float t = u_seconds;
        float row = floor(px.y * 0.25);
        float wave = sin(row * 0.47 - t * 3.4 + px.x * 0.026);
        float run = sin(px.y * 0.090 + px.x * 0.018 - t * 5.8);
        vec2 ripple = vec2(3.6 * wave, 1.7 * sin(px.x * 0.033 - t * 2.4));
        vec2 falling = vec2(sin(px.x * 0.10 + t * 2.7), 5.0 * run);
        vec2 tap = v_uv + floor(mix(ripple, falling, mat.g) + 0.5) * u_pixel;
        // Clipping both ends of a displaced sample keeps banks, piers and bridge stone still.
        float coverage = min(mat.r, texture2D(u_material, tap).r);
        color = mix(color, texture2D(u_texture, tap).rgb, coverage);
        float crest = smoothstep(0.80, 1.0, mix(wave, run, mat.g));
        color += coverage * crest * vec3(0.045, 0.11, 0.14);
    }
    if (mat.b > 0.001) {
        float phase = floor(v_uv.x * 18.0) * 0.82 + floor(v_uv.y * 13.0) * 1.31;
        float lamp = 0.58 * sin(u_seconds * 2.8 + phase) +
                     0.27 * sin(u_seconds * 5.7 + 2.0 * phase);
        float flame = smoothstep(0.50, 0.83, mat.b);
        float beat = floor(u_seconds * 12.0) / 12.0;
        float tongue = sin(beat * 9.0 + px.y * 0.34 + phase);
        vec2 curl = vec2(2.1 * tongue, 2.4 * sin(beat * 7.0 + px.x * 0.21));
        vec3 fire = texture2D(u_texture, v_uv + floor(curl + 0.5) * u_pixel).rgb;
        color = mix(color, fire, flame * 0.90);
        color += vec3(1.0, 0.47, 0.14) * mat.b *
                 (0.06 + 0.20 * lamp + flame * (0.10 + 0.15 * tongue));
    }
    color *= mix(vec3(1.0), vec3(1.09, 0.82, 0.64), clamp(u_grade, 0.0, 1.0));
    color *= mix(vec3(1.0), vec3(0.89, 0.63, 0.72), clamp(u_grade - 1.0, 0.0, 1.0));
    gl_FragColor = vec4(color, 1.0) * v_color;
}
