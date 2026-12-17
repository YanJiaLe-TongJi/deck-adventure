#ifdef GL_ES
precision highp float;
#endif
uniform sampler2D u_texture;
uniform vec2 u_texelSize;  // One allocated render-target texel.
uniform vec2 u_uvExtent;   // Valid UV rectangle, including on POT-padded hardware.
uniform vec4 u_focus;      // Centre Y, sharp half-width, falloff width, radius in texels.
uniform float u_overtime;  // Continuous 0 = overcast, 1 = dusk, 2 = lockdown/chase.
varying vec2 v_uv;
varying vec4 v_color;

vec3 tap(vec2 uv) {
    vec2 edge = u_texelSize * 0.5;
    return texture2D(u_texture, clamp(uv, edge, u_uvExtent - edge)).rgb;
}

void main() {
    vec2 screen = v_uv / u_uvExtent;
    float blur = smoothstep(u_focus.y, u_focus.y + u_focus.z, abs(screen.y - u_focus.x));
    vec3 source = tap(v_uv);
    vec3 color = source;
    if (blur > 0.0) {
        vec2 d = u_texelSize * (u_focus.w * blur);
        // Normalised 3x3 tent. The in-focus band only fetches the original texel.
        vec3 sum = source * 4.0;
        sum += 2.0 * (tap(v_uv + vec2(d.x, 0.0)) + tap(v_uv - vec2(d.x, 0.0))
                    + tap(v_uv + vec2(0.0, d.y)) + tap(v_uv - vec2(0.0, d.y)));
        sum += tap(v_uv + d) + tap(v_uv - d)
             + tap(v_uv + vec2(d.x, -d.y)) + tap(v_uv + vec2(-d.x, d.y));
        color = mix(source, sum * 0.0625, blur);
    }
    vec3 overcast = color * vec3(0.87, 0.94, 1.04);
    vec3 dusk = color * vec3(1.04, 0.76, 0.56);
    vec3 lockdown = color * vec3(0.85, 0.41, 0.44);
    color = mix(overcast, dusk, smoothstep(0.0, 1.0, u_overtime));
    color = mix(color, lockdown, smoothstep(1.0, 2.0, u_overtime));
    vec2 corner = screen * 2.0 - 1.0;
    float vignette = 1.0 - 0.30 * smoothstep(0.28, 1.72, dot(corner, corner));
    gl_FragColor = vec4(color * vignette, 1.0) * v_color;
}
