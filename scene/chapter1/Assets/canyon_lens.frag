#ifdef GL_ES
precision highp float;
#endif
uniform sampler2D u_texture;
uniform vec2 u_texel, u_extent;
uniform float u_focusOffset, u_farBlur;
varying vec2 v_uv;

const float kDepthRange=120.0, kFocus=34.0;
const float kNearSharp=kFocus-6.5, kFarSharp=kFocus+7.5;

vec4 screenAt(vec2 uv) {
    return texture2D(u_texture,clamp(uv,.5*u_texel,u_extent-.5*u_texel));
}
void main() {
    vec4 mid=screenAt(v_uv);
    float d=kDepthRange*mid.a+u_focusOffset;
    float rad=3.0*(1.0-smoothstep(kFocus-18.0,kNearSharp,d))
              +u_farBlur*7.0*smoothstep(kFarSharp,kFocus+34.0,d);
    vec3 acc=mid.rgb, glow=vec3(0.0);
    float weight=1.0;
    vec2 pixel=u_texel*(u_extent.y/u_texel.y/540.0);
    for (int i=0;i<16;++i) {
        float angle=float(i)*2.39996323;
        vec2 disk=vec2(cos(angle),sin(angle))*sqrt((float(i)+.5)/16.0)*pixel;
        if (rad>.01) {
            vec4 tap=screenAt(v_uv+disk*rad);
            float td=kDepthRange*tap.a+u_focusOffset;
            float w=1.0-.88*smoothstep(2.0,12.0,abs(td-d));
            // Do not pull sharp near geometry/actors into an out-of-focus background.
            if (d>kFarSharp && td<d && td<=kFarSharp) w*=.035;
            acc+=tap.rgb*w;
            weight+=w;
        }
        vec3 b=screenAt(v_uv+disk*6.0).rgb;
        float amber=smoothstep(.78,.98,b.r)*smoothstep(.18,.44,b.r-b.b);
        glow+=b*amber;
    }
    vec3 c=acc/weight+.20*glow/16.0;
    vec2 edge=(v_uv/u_extent-.5)*vec2(1.04,.93);
    c*=1.0-.18*smoothstep(.12,.55,dot(edge,edge));
    gl_FragColor=vec4(c,1.0);
}
