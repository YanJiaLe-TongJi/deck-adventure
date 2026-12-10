#ifdef GL_ES
precision highp float;
#endif
uniform sampler2D u_texture;
uniform vec2 u_texel;
uniform vec2 u_extent;
uniform float u_focusOffset;
varying vec2 v_uv;
vec4 screenAt(vec2 uv) { return texture2D(u_texture,clamp(uv,.5*u_texel,u_extent-.5*u_texel)); }
float blurRadius(float d) {
    return 3.2*(1.0-smoothstep(12.5,19.9,d))+2.55*smoothstep(33.5,44.0,d);
}
void main() {
    vec4 mid=screenAt(v_uv); float depth=70.0*mid.a;
    float rad=blurRadius(depth+u_focusOffset);
    vec3 acc=mid.rgb;float weight=1.0;
    vec3 glow=vec3(0.0);
    for(int i=0;i<12;i++) {
        float a=float(i)*2.399963;
        vec2 disk=vec2(cos(a),sin(a))*sqrt((float(i)+.5)/12.0);
        vec4 tap=screenAt(v_uv+disk*(u_extent.y/540.0)*rad);
        float w=1.0-smoothstep(1.5,5.5,abs(tap.a-mid.a)*70.0);
        acc+=tap.rgb*w;weight+=w;
        vec3 b=screenAt(v_uv+disk*(u_extent.y/540.0)*6.0).rgb;
        // Isolate amber practicals; pale paving and windows retain their edges.
        float amber=smoothstep(.78,.98,b.r)*smoothstep(.18,.44,b.r-b.b);
        glow+=b*amber;
    }
    vec3 c=acc/weight+.20*glow/12.0;
    vec2 edge=(v_uv/u_extent-.5)*vec2(1.04,.93);
    c*=1.0-.18*smoothstep(.12,.55,dot(edge,edge));
    gl_FragColor=vec4(c,1.0);
}

