#ifdef GL_ES
precision highp float;
#endif
uniform sampler2D u_texture;
uniform vec2 u_texel, u_extent, u_optics;
uniform vec4 u_actorBounds;
uniform float u_focusOffset, u_farBlur;
varying vec2 v_uv;

vec4 screenAt(vec2 uv) {
    return texture2D(u_texture,clamp(uv,.5*u_texel,u_extent-.5*u_texel));
}
// Only the warm, occluded silhouette inside the actual projected sprite
// needs edge protection. Its alpha still holds the wall's linear depth.
float rim(vec2 uv, vec4 colour) {
    vec2 q=uv/u_extent-u_actorBounds.xy;
    q.x*=u_extent.x*u_texel.y/(u_extent.y*u_texel.x);
    float local=1.-smoothstep(.88,1.15,length(q)/max(.001,u_actorBounds.z));
    float wall=smoothstep(.12,.65,u_actorBounds.w-colour.a*u_optics.y);
    return local*wall*smoothstep(.65,.88,colour.r)*smoothstep(.24,.52,colour.r-colour.b);
}
void main() {
    vec4 mid=screenAt(v_uv);
    float focus=u_optics.x, range=u_optics.y;
    float d=range*mid.a+u_focusOffset;
    float nearEdge=focus-6.5, farEdge=focus+7.5;
    float rad=3.2*(1.-smoothstep(focus-12.5,nearEdge,d))
              +u_farBlur*3.25*smoothstep(farEdge,focus+19.,d);
    float protectedEdge=rim(v_uv,mid);
    rad*=1.-.96*protectedEdge;
    vec3 acc=mid.rgb, glow=vec3(0.);
    float weight=1.;
    // A radius in design pixels must be the same number of physical
    // texels on both axes, including padded and high-density targets.
    vec2 pixel=u_texel*(u_extent.y/u_texel.y/540.);
    for (int i=0;i<16;++i) {
        // Four equal-area annuli with four quarter-turn copies per radius.
        // This preserves the horizontal and vertical second moments even at
        // NEAREST quantization and small radii.
        float ring=floor(float(i)*.25);
        float angle=.19+ring*2.39996323+(float(i)-ring*4.)*1.570796327;
        vec2 disk=vec2(cos(angle),sin(angle))*sqrt((ring+.5)*.25)*pixel;
        if (rad>.01) {
            vec2 at=v_uv+disk*rad;
            vec4 tap=screenAt(at);
            float delta=range*(tap.a-mid.a);
            // A wall may blur within its surface, never gather light behind
            // it. Far silhouettes cannot gather a sharp near subject either.
            float w=1.-smoothstep(1.25,7.5,abs(delta));
            if (d<nearEdge && delta>0.) w*=1.-smoothstep(.4,1.65,delta);
            if (d>farEdge && d+delta<farEdge) w*=1.-smoothstep(.35,1.85,-delta);
            w*=1.-rim(at,tap);
            acc+=tap.rgb*w;
            weight+=w;
        }
        vec2 at=v_uv+disk*6.;
        vec4 b=screenAt(at);
        float separation=range*(b.a-mid.a);
        float amber=smoothstep(.88,.99,b.r)*smoothstep(.18,.44,b.r-b.b);
        float sameLayer=1.-smoothstep(.48,1.6,max(separation,-.55*separation));
        glow+=b.rgb*(amber*sameLayer*(1.-rim(at,b)));
    }
    vec3 c=acc/weight+.20*(1.-protectedEdge)*glow/16.;
    vec2 edge=(v_uv/u_extent-.5)*vec2(1.04,.93);
    c*=1.-.18*smoothstep(.12,.55,dot(edge,edge));
    gl_FragColor=vec4(c,1.);
}
