#ifdef GL_ES
precision highp float;
#endif
uniform sampler2D u_texture, u_sunDepth, u_floorAO, u_actorAtlas;
uniform vec3 u_light, u_lightU, u_lightV, u_shadowOrigin, u_feet, u_right, u_eye;
uniform vec4 u_shadowAtlas, u_aoBounds, u_tint;
uniform vec2 u_frame, u_diffuseSize;
uniform float u_time, u_kind, u_premultiplied, u_hasAO, u_actorGrounded;
uniform vec4 u_fireA,u_fireB,u_fireC,u_fireD,u_fireE,u_fireF,u_fireG,u_fireH;
uniform vec4 u_fireI,u_fireJ,u_fireK,u_fireL,u_fireM,u_fireN,u_fireO,u_fireP;
uniform vec4 u_fireQ,u_fireR,u_fireS,u_fireT,u_fireU,u_fireV,u_fireW,u_fireX;
varying vec3 v_world, v_normal;
varying vec2 v_uv;
varying float v_depth;

float depthTap(vec2 p) {
    vec2 enc=texture2D(u_sunDepth,p).rg;
    return dot(enc,vec2(65280.,255.))/65535.;
}
vec2 visibility(vec3 n) {
    vec3 q=v_world-u_shadowOrigin+n*.056;
    vec2 at=.5+vec2(dot(q,u_lightU),dot(q,u_lightV))/u_shadowAtlas.xy;
    if (min(at.x,at.y)<.003 || max(at.x,at.y)>.997) return vec2(1.,0.);
    float ref=.5+dot(q,u_light)/u_shadowAtlas.z+.00069;
    vec2 d=vec2(1.08/u_shadowAtlas.w,0.);
    vec4 depths=vec4(depthTap(at+d.xy),depthTap(at-d.xy),depthTap(at+d.yx),depthTap(at-d.yx));
    float centre=depthTap(at);
    float sun=(2.*step(centre,ref)+dot(step(depths,vec4(ref)),vec4(1.)))/6.;
    vec4 gap=(depths-ref)*u_shadowAtlas.z;
    // Near blockers in the shadow field put local ambient occlusion at rock
    // feet, under overhangs and between fencing and the road.
    float contact=dot(smoothstep(.09,.30,gap)*(1.-smoothstep(.8,2.9,gap)),vec4(.25));
    return vec2(sun,contact);
}
float travellerShadow(vec3 normal) {
    if (u_actorGrounded<.5 || normal.y<.48) return 0.;
    vec3 groundRay=u_light/u_light.y;
    vec3 front=vec3(-u_right.z,0.,u_right.x);
    float denom=dot(front,groundRay);
    vec3 d=v_world-u_feet;
    float support=1.-smoothstep(.32,.86,abs(d.y));
    if (dot(d.xz,d.xz)>23.) return 0.;
    float contact=.42*support*exp(-dot(d.xz,d.xz*vec2(14.,24.)));
    if (abs(denom)<.025) return contact;
    float h=-dot(d,front)/denom;
    float x=dot(d+groundRay*h,u_right);
    vec2 uv=vec2(.5+x/1.824,1.-(h+d.y+.076)/1.90);
    if (h<-.12 || min(uv.x,uv.y)<0. || max(uv.x,uv.y)>=1.) return contact;
    return max(contact,.54*support*step(.5,texture2D(u_actorAtlas,(uv+u_frame)*.25).a));
}
float lamp(vec4 source, vec3 n) {
    vec3 delta=source.xyz-v_world;
    float d2=dot(delta,delta);
    if (source.w<=0. || d2>=49.) return 0.;
    float flicker=.92+.079*sin(u_time*6.3+source.x)+.035*sin(u_time*13.1+source.z*.5);
    float falloff=1.-d2/49.;
    return source.w*flicker*max(.17,dot(n,delta*inversesqrt(max(d2,.001))))*
           falloff*falloff*2.65/(1.+.63*d2);
}
float practicals(vec3 n) {
    return lamp(u_fireA,n)+lamp(u_fireB,n)+lamp(u_fireC,n)+lamp(u_fireD,n)+
           lamp(u_fireE,n)+lamp(u_fireF,n)+lamp(u_fireG,n)+lamp(u_fireH,n)+
           lamp(u_fireI,n)+lamp(u_fireJ,n)+lamp(u_fireK,n)+lamp(u_fireL,n)+
           lamp(u_fireM,n)+lamp(u_fireN,n)+lamp(u_fireO,n)+lamp(u_fireP,n)+
           lamp(u_fireQ,n)+lamp(u_fireR,n)+lamp(u_fireS,n)+lamp(u_fireT,n)+
           lamp(u_fireU,n)+lamp(u_fireV,n)+lamp(u_fireW,n)+lamp(u_fireX,n);
}
float grain(vec2 p) { return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453); }
void main() {
    if (u_kind==14.) {
        // Inner one-texel rim; guard the frame rectangle so neighbouring
        // atlas cells can never contribute to the silhouette.
        vec2 texel=1./u_diffuseSize;
        vec2 lo=u_frame*.25+.5*texel, hi=(u_frame+1.)*.25-.5*texel;
        vec2 uv=clamp((v_uv+u_frame)*.25,lo,hi);
        vec4 sprite=texture2D(u_texture,uv);
        if (sprite.a<.5) discard;
        float interior=min(
            min(texture2D(u_texture,clamp(uv+vec2(texel.x,0.),lo,hi)).a,
                texture2D(u_texture,clamp(uv-vec2(texel.x,0.),lo,hi)).a),
            min(texture2D(u_texture,clamp(uv+vec2(0.,texel.y),lo,hi)).a,
                texture2D(u_texture,clamp(uv-vec2(0.,texel.y),lo,hi)).a));
        float edge=1.-step(.5,interior);
        vec3 pigment=sprite.rgb/mix(1.,max(sprite.a,.01),u_premultiplied);
        vec3 ivory=mix(vec3(1.,.88,.69),pigment,.34);
        gl_FragColor=vec4(mix(ivory,vec3(1.,.69,.24),edge),mix(.48,.88,edge));
        return;
    }
    if (u_kind==13.) {
        // The world target's alpha stores depth, so even effects are
        // depth-tested, unblended silhouettes with a tapered colour tail.
        float wind=step(2.,v_uv.y), across=v_uv.y-wind*2.;
        if (abs(across-.5)>(1.-v_uv.x)*.5) discard;
        vec3 tip=mix(vec3(1.,.78,.34),vec3(.87,.97,1.),wind);
        vec3 tail=mix(vec3(.96,.28,.06),vec3(.50,.67,.80),wind);
        gl_FragColor=vec4(mix(tip,tail,v_uv.x),clamp(v_depth/120.0,.005,1.));
        return;
    }
    vec2 uv=v_uv;
    if (u_kind==3.) uv=(clamp(uv,.00025,.99975)+u_frame)*.25;
    if (u_kind==5.) uv=fract(v_uv+vec2(floor(u_time*4.)/128.,floor(u_time*2.)/128.));
    if (u_kind==6.) uv=fract(v_uv+vec2(0.,-floor(u_time*6.)/128.));
    if (u_kind==11. || u_kind==12.) {
        float tick=mod(floor(u_time*8.+floor(v_world.z*.29)),6.);
        uv=vec2((clamp(uv.x,.006,.994)+tick)/6.,clamp(uv.y,.005,.995));
    }
    vec4 tex=texture2D(u_texture,uv);
    // Same Closest-first sampling as the town, with a small derivative footprint
    // only for minified repeating surfaces. Near pixel edges stay untouched.
    if (u_kind==0. || u_kind==9. || u_kind==5. || u_kind==6.) {
        vec2 dx=dFdx(v_uv),dy=dFdy(v_uv);
        float amount=smoothstep(1.1,2.8,max(length(dx*u_diffuseSize),length(dy*u_diffuseSize)));
        if (amount>.001) {
            vec2 a=.31*(dx+dy), b=.31*(dx-dy);
            tex=mix(tex,.25*(texture2D(u_texture,uv+a)+texture2D(u_texture,uv-a)+
                             texture2D(u_texture,uv+b)+texture2D(u_texture,uv-b)),amount);
        }
    }
    if (u_kind==8.) {
        // Alpha is depth, never blend coverage into it. Mist is a soft colour grade
        // on the far cards with low-coverage pixels rejected instead.
        if (tex.a<.39) discard;
    } else if (tex.a<.5) discard;
    vec3 base=tex.rgb/mix(1.,max(tex.a,.01),u_premultiplied)*u_tint.rgb;
    vec3 col;
    if (u_kind==2. || u_kind==8.) {
        col=mix(base*vec3(.74,.86,1.01),vec3(.255,.36,.49),u_kind==8. ? .37 : .23);
    } else if (u_kind==7. || u_kind==11. || u_kind==12.) {
        float pulse=.96+.095*sin(u_time*9.4+v_world.x)+.045*sin(u_time*16.1);
        col=base*vec3(1.34,1.18,.99)*pulse+vec3(.16,.042,.008);
    } else {
        vec3 n=normalize(v_normal);
        if (u_kind==9.) {
            n=normalize(mix(n,vec3(.05,1.,-.035),.74*smoothstep(.29,.87,n.y)));
            // Low-contrast wind packs texture into the lit/shaded snow instead of large flat facets.
            float frost=.035*sin(v_world.x*.84+v_world.z*.69)+.022*sin(v_world.z*1.23-v_world.x*.22);
            base*=1.+frost;
        }
        vec2 shade=visibility(n);
        float direct=max(0.,dot(n,u_light));
        float slope=smoothstep(-.3,1.,n.y);
        float ao=(.77+.23*slope)*(1.-.26*shade.y);
        vec2 aoUV=(vec2(v_world.x,-v_world.z)-u_aoBounds.xy)/u_aoBounds.zw;
        if (u_hasAO>.5 && min(aoUV.x,aoUV.y)>=0. && max(aoUV.x,aoUV.y)<=1.)
            ao=mix(ao,max(.23,texture2D(u_floorAO,vec2(aoUV.x,1.-aoUV.y)).r),
                   .78*smoothstep(.24,.86,n.y));
        float person=u_kind==3. || u_kind==4. ? 0. : travellerShadow(n);
        vec3 sky=mix(vec3(.30,.36,.47),vec3(.48,.57,.705),slope);
        vec3 key=vec3(.48,.48,.46)*direct*(.23+.77*shade.x)*(1.-person);
        float fire=practicals(n);
        col=base*(sky*ao+key+vec3(1.21,.51,.151)*fire)*(1.-person*.69);
        if (u_kind==3. || u_kind==4.)
            col=base*(vec3(.80,.84,.92)+.14*shade.x+vec3(.74,.34,.12)*fire);
        if (u_kind==10.) {
            float window=smoothstep(.10,.53,base.r-base.b);
            col+=base*window*(.69+.075*sin(u_time*7.1+v_world.x));
        }
        if (u_kind==5. || u_kind==6.) {
            float ripple=grain(floor(uv*126.))*.028;
            col=mix(col,base*vec3(.58,.83,1.02)+vec3(.013,.027,.048)+ripple,.40);
            if (u_kind==5.) {
                float warm=clamp(fire*.52,0.,.65);
                col+=vec3(.24,.10,.026)*warm;
            }
        }
        float peak=max(col.r,max(col.g,col.b));
        if (u_kind!=10.) col/=1.+.64*max(0.,peak-.83);
        float mist=smoothstep(28.,83.,v_depth)*.45;
        col=mix(col,vec3(.30,.40,.535),mist);
    }
    gl_FragColor=vec4(col,clamp(v_depth/120.0,.005,1.));
}
