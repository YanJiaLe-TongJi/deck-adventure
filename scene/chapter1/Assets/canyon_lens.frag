#ifdef GL_ES
precision highp float;
#endif
uniform sampler2D u_texture;
uniform vec2 u_texel, u_extent, u_optics;
uniform vec4 u_actorBounds;
uniform float u_focusOffset, u_farBlur;
uniform float u_chapterTheme, u_time;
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
    bool forge=u_chapterTheme>2.5;
    float focus=u_optics.x, range=u_optics.y;
    float d=range*mid.a+u_focusOffset;
    float nearEdge=focus-6.5, farEdge=focus+7.5;
    float rad=3.*(1.-smoothstep(focus-18.,nearEdge,d))
              +u_farBlur*7.*smoothstep(farEdge,focus+34.,d);
    float protectedEdge=rim(v_uv,mid);
    rad*=1.-.96*protectedEdge;
    vec3 acc=mid.rgb, glow=vec3(0.);
    float weight=1.;
    // A radius in design pixels must be the same number of physical
    // texels on both axes, including padded and high-density targets.
    vec2 pixel=u_texel*(u_extent.y/u_texel.y/540.);
    // Resolve a fractional horizontal texel on the NEAREST world buffer.
    // Only hot, distant surfaces move. Keep the centre depth, the focus
    // plane, the actor (even behind a wall) and the 16-tap disk unchanged.
    vec2 centre=v_uv;
    if (forge && d>farEdge && mid.r-mid.b>.08) {
        vec2 q=v_uv/u_extent;
        float heat=smoothstep(farEdge,focus+22.,d)*smoothstep(.08,.35,mid.r-mid.b)
                  *smoothstep(.29,.7,mid.r)*(1.-smoothstep(.58,.94,q.y));
        heat*=smoothstep(u_actorBounds.z*1.3,u_actorBounds.z*2.+.001,distance(q,u_actorBounds.xy));
        float ripple=sin(92.*q.y-2.36*u_time+3.*sin(q.x*24.+.31*u_time))
                    +.48*sin(157.*q.y-3.28*u_time+q.x*41.);
        vec2 shift=vec2(.36*ripple*heat*pixel.x,0.);
        vec4 next=screenAt(v_uv+vec2(sign(shift.x)*u_texel.x,0.));
        float same=1.-smoothstep(.45,1.4,abs(next.a-mid.a)*range);
        centre+=shift*same;
        acc=mix(acc,next.rgb,min(.72,abs(shift.x)/u_texel.x)*same);
    }
    for (int i=0;i<16;++i) {
        // Four equal-area annuli with four quarter-turn copies per radius.
        // This preserves the horizontal and vertical second moments even at
        // NEAREST quantization and small radii.
        float ring=floor(float(i)*.25);
        float angle=.19+ring*2.39996323+(float(i)-ring*4.)*1.570796327;
        vec2 disk=vec2(cos(angle),sin(angle))*sqrt((ring+.5)*.25)*pixel;
        if (rad>.01) {
            vec2 at=centre+disk*rad;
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
        vec2 at=v_uv+disk*(forge ? 8. : 6.);
        vec4 b=screenAt(at);
        float separation=range*(b.a-mid.a);
        float sameLayer=1.-smoothstep(.48,1.6,max(separation,-.55*separation));
        if (forge) {
            float warm=smoothstep(.78,1.05,b.r)*smoothstep(.13,.42,b.r-b.b);
            float magic=smoothstep(.67,1.,b.b)*smoothstep(.09,.32,b.b-min(b.r,b.g));
            vec3 light=mix(b.rgb,vec3(1.,.49,.115),.34)*warm+.73*magic*b.rgb;
            glow+=light*(sameLayer*(1.-rim(at,b)));
        } else {
            float amber=smoothstep(.88,.99,b.r)*smoothstep(.18,.44,b.r-b.b);
            glow+=b.rgb*(amber*sameLayer*(1.-rim(at,b)));
        }
    }
    vec3 c=acc/weight;
    if (forge) c+=.41*(1.-protectedEdge)*glow/16.*(1.-.80*c);
    else c+=.20*(1.-protectedEdge)*glow/16.;
    vec2 edge=(v_uv/u_extent-.5)*vec2(1.04,.93);
    c*=1.-.18*smoothstep(.12,.55,dot(edge,edge));
    gl_FragColor=vec4(c,1.);
}
