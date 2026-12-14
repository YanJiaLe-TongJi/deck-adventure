#ifdef GL_ES
precision highp float;
#endif
uniform sampler2D u_texture, u_sunDepth, u_floorAO, u_actorAtlas;
uniform vec3 u_light, u_lightU, u_lightV, u_shadowOrigin, u_feet, u_right, u_eye;
uniform vec4 u_foeA, u_foeB, u_foeC;
uniform vec4 u_impact; // Anvil position and short-lived reflected heat.
uniform vec4 u_shadowAtlas, u_aoBounds, u_tint, u_runeCenter, u_runeGlow;
uniform float u_chapterTheme, u_lavaMode;
uniform vec2 u_frame, u_diffuseSize;
uniform float u_time, u_kind, u_premultiplied, u_hasAO, u_actorGrounded;
uniform vec4 u_fireA,u_fireB,u_fireC,u_fireD,u_fireE,u_fireF,u_fireG,u_fireH;
uniform vec4 u_fireI,u_fireJ,u_fireK,u_fireL,u_fireM,u_fireN,u_fireO,u_fireP;
uniform vec4 u_fireQ,u_fireR,u_fireS,u_fireT,u_fireU,u_fireV,u_fireW,u_fireX;
varying vec3 v_world, v_normal;
varying vec2 v_uv;
varying float v_depth;
varying float v_sealed;

float depthTap(vec2 p) {
    vec2 enc=texture2D(u_sunDepth,p).rg;
    return dot(enc,vec2(65280.,255.))/65535.;
}
vec2 visibility(vec3 n) {
    float pitch=max(u_shadowAtlas.x,u_shadowAtlas.y)/u_shadowAtlas.w;
    float mu=clamp(dot(n,u_light),.12,1.);
    float slope=sqrt(max(0.,1.-mu*mu))/mu;
    float bias=.006+pitch*min(.75,.16+.28*slope);
    vec3 q=v_world-u_shadowOrigin+n*pitch*(.065+.20*(1.-mu));
    vec2 at=.5+vec2(dot(q,u_lightU),dot(q,u_lightV))/u_shadowAtlas.xy;
    if (min(at.x,at.y)<.003 || max(at.x,at.y)>.997) return vec2(1.,0.);
    float ref=.5+(dot(q,u_light)+bias)/u_shadowAtlas.z;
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
float foeContact(vec4 foot) {
    vec3 d=v_world-foot.xyz;
    if (foot.w<=0. || abs(d.y)>.36 || dot(d.xz,d.xz)>1.25) return 0.;
    vec2 p=vec2(dot(d.xz,u_right.xz),dot(d.xz,vec2(-u_right.z,u_right.x)))/foot.w;
    return .56*(1.-smoothstep(.08,.36,abs(d.y)))*exp(-dot(p,p*vec2(5.,17.)));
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
    if (u_chapterTheme>2.5) {
        if (source.w<=0. || d2>=72.25) return 0.;
        // The forge rig folds the three flicker frequencies into power
        // once per active light. Only the receiver varies per fragment.
        float facing=dot(n,delta*inversesqrt(max(d2,.001)));
        float wrap=max(.105,.23+.77*facing);
        float fade=1.-d2/72.25;
        return source.w*wrap*fade*fade*2.85/(1.+.71*d2);
    }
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
// Both depressions are in Cocos metres. The main bowl is centred on the
// vault, with the long, narrower spillway under the gear bridge and altar.
float magmaBounce(vec3 n) {
    vec2 bowl=vec2(0.,-6.9)-v_world.xz;
    vec2 trench=vec2(0.,clamp(v_world.z,5.7,40.))-v_world.xz;
    float pit=1.-smoothstep(11.,28.,length(bowl));
    float run=(1.-smoothstep(4.,19.,length(trench)))*smoothstep(-3.,11.,v_world.z);
    vec2 toHeat=mix(bowl,trench,smoothstep(.0,.65,run-pit+.32));
    float down=1.-smoothstep(-.2,.85,n.y);
    float facing=max(0.,dot(n.xz,toHeat*inversesqrt(.5+dot(toHeat,toHeat))));
    // A pillar inside the pool receives light from all sides.
    float surround=1.-smoothstep(5.,14.,length(toHeat));
    float height=1.-smoothstep(1.,34.,v_world.y);
    float pulse=.94+.085*sin(1.53*u_time+.43*v_world.x+.17*v_world.z)
                   +.046*sin(.91*u_time-.33*v_world.z);
    return max(pit,run)*height*pulse*
           (.024+down*(.12+.37*max(surround,facing)+.46*max(-n.y,0.)));
}
vec3 magma(vec2 uv) {
    // Only the leading layer defines plate silhouettes. A faster counterflow
    // perturbs the incandescent seams without bleaching the solid crust.
    float t=u_time;
    vec2 wobble=.013*vec2(sin(uv.y*8.+.73*t)+.48*sin(uv.x*16.-.4*t),
                          cos(uv.x*7.-.51*t)+.36*cos(uv.y*19.+.5*t));
    // OBJ V is flipped by ReadObj. Increasing world drop therefore has
    // increasing v_uv.y: a negative V offset sends the painted jets down.
    vec2 flow=u_lavaMode==3. ? vec2(.002,-.32) :
              u_lavaMode==1. ? vec2(.004,-.115) : vec2(.017,-.012);
    vec3 a=texture2D(u_texture,uv+wobble+t*flow).rgb;
    vec3 b=texture2D(u_texture,uv*1.61-wobble*1.4+vec2(-.026,.009)*t).rgb;
    float surge=.5+.32*sin(1.86*t+v_world.x*.84+v_world.z*.55)+.18*sin(3.15*t+8.*b.r);
    float heat=smoothstep(.46,.97,a.r)*.68+.32*smoothstep(.12,.84,a.g);
    // Tap and chute paint is largely saturated red. The green channel
    // carries the dark bands and the hotter, faster threads in the stream.
    if (u_lavaMode==1.) heat=.18+.24*smoothstep(.53,.97,a.r)+.53*smoothstep(.16,.9,a.g);
    if (u_lavaMode==2.) heat*=.43;
    if (u_lavaMode==3.) heat=.10+.44*smoothstep(.36,1.,a.r)+.5*smoothstep(.16,.9,a.g);
    heat*=.88+.21*b.r+.16*surge;
    vec3 crust=a*vec3(.46,.40,.45)+vec3(.032,.011,.016);
    vec3 vein=mix(vec3(.43,.026,.005),vec3(1.31,.28,.012),smoothstep(.12,.68,heat));
    vein=mix(vein,vec3(1.61,1.04,.53),smoothstep(.65,1.13,heat));
    return mix(crust,vein*(.87+.28*surge),smoothstep(.045,.32,heat));
}
vec3 forgeAir() {
    return mix(vec3(.26,.10,.06),vec3(.11,.08,.09),smoothstep(-4.,34.,v_world.y));
}
// A common shoulder retains hue. RGBA8 clips only the very hottest cores
// on store; the lens starts collecting the surrounding light well below 1.
vec3 forgeShoulder(vec3 c) {
    float peak=max(c.r,max(c.g,c.b));
    bool solid=u_kind==0. || u_kind==15. || u_kind==16.;
    float knee=solid ? .58 : .72;
    float excess=max(0.,peak-knee);
    float rolloff=solid ? 2.20 : (u_kind==18. || u_kind==22.) ? 1.12 : 1.66;
    return c*((min(peak,knee)+excess/(1.+rolloff*excess))/max(.0001,peak));
}
uniform float u_soleUV, u_depthRange;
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
        // The transparent quad extends below the foot pivot. A floor contact
        // must not light a gold line under the boots on unobstructed terrain.
        float cover=1.-smoothstep(u_soleUV-.04,u_soleUV,v_uv.y);
        gl_FragColor=vec4(mix(ivory,vec3(1.,.69,.24),edge),cover*mix(.48,.88,edge));
        return;
    }
    if (u_kind==13.) {
        // The world target's alpha stores depth, so even effects are
        // depth-tested, unblended silhouettes with a tapered colour tail.
        float wind=step(2.,v_uv.y), across=v_uv.y-wind*2.;
        if (abs(across-.5)>(1.-v_uv.x)*.5) discard;
        vec3 tip=mix(vec3(1.,.78,.34),vec3(.87,.97,1.),wind);
        vec3 tail=mix(vec3(.96,.28,.06),vec3(.50,.67,.80),wind);
        gl_FragColor=vec4(mix(tip,tail,v_uv.x),clamp(v_depth/u_depthRange,.005,1.));
        return;
    }
    bool forge=u_chapterTheme>2.5;
    bool town=u_chapterTheme<1.5;
    if (forge && u_kind==17.) {
        vec3 lava=forgeShoulder(magma(v_uv));
        float haze=.38*smoothstep(35.,98.,v_depth);
        gl_FragColor=vec4(mix(lava,forgeAir(),haze),clamp(v_depth/u_depthRange,.005,1.));
        return;
    }
    vec2 uv=v_uv;
    if (u_kind==3.) uv=(clamp(uv,.00025,.99975)+u_frame)*.25;
    if (u_kind==5.) uv=fract(v_uv+vec2(floor(u_time*4.)/128.,floor(u_time*2.)/128.));
    if (u_kind==6.) uv=fract(v_uv+vec2(0.,-floor(u_time*6.)/128.));
    if (town && (u_kind==5. || u_kind==6.)) {
        vec2 ripple=vec2(sin(v_world.z*3.1+u_time*2.1),cos(v_world.x*4.3-u_time*1.6));
        uv=fract(v_uv+.006*ripple+u_time*(u_kind==5. ? vec2(.013,.035) : vec2(.0,-.25)));
    }
    if (u_kind==11. || u_kind==12.) {
        // Phase is assigned to the entire authored triangle, including
        // crossed flame cards. Clamp each tap inside its six-frame cell.
        float frame=floor(v_normal.z+.5);
        vec2 halfPixel=vec2(3.,.5)/u_diffuseSize;
        uv=clamp(v_uv,halfPixel,1.-halfPixel);
        uv.x=(uv.x+frame)/6.;
    }
    vec4 tex=texture2D(u_texture,uv);
    // Same Closest-first sampling as the town, with a small derivative footprint
    // only for minified repeating surfaces. Near pixel edges stay untouched.
    if (u_kind==0. || u_kind==9. || u_kind==5. || u_kind==6. || u_kind==15. || u_kind==16.) {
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
        if (forge) {
            col=mix(base*vec3(.72,.51,.54),forgeAir(),.42);
        } else col=mix(base*vec3(.74,.86,1.01),vec3(.255,.36,.49),u_kind==8. ? .37 : .23);
    } else if (u_kind==7. || u_kind==11. || u_kind==12.) {
        float pulse=.96+.095*sin(u_time*9.4+v_world.x)+.045*sin(u_time*16.1);
        col=base*vec3(1.34,1.18,.99)*pulse+vec3(.16,.042,.008);
        if (forge) col=forgeShoulder(base*vec3(1.48,1.13,.88)*pulse+vec3(.19,.045,.004));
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
        float person=0.;
        if (u_kind!=3. && u_kind!=4. && n.y>.48) {
            person=travellerShadow(n);
            if (u_foeA.w+u_foeB.w+u_foeC.w>0.)
                person=max(person,max(foeContact(u_foeA),max(foeContact(u_foeB),foeContact(u_foeC))));
        }
        vec3 sky=mix(vec3(.30,.36,.47),vec3(.48,.57,.705),slope);
        vec3 key=vec3(.48,.48,.46)*direct*(.23+.77*shade.x)*(1.-person);
        float fire=practicals(n);
        if (forge) {
            sky=mix(vec3(.135,.092,.108),vec3(.255,.178,.172),slope);
            key=vec3(.429,.418,.461)*direct*(.27+.73*shade.x)*(1.-person);
            if (u_kind==15. || u_kind==16.)
                base=max(vec3(.025),(base-.32)*1.10+.32);
            float bounce=magmaBounce(n);
            vec3 under=vec3(1.05,.28,.05)*bounce;
            // Closely spaced fire baskets must still leave the grilles and
            // hammer marks readable. Roll off accumulated irradiance first.
            float excess=max(fire-.47,0.);
            fire=min(fire,.47)+excess/(1.+1.05*excess);
            float diffuseFire=u_kind==16. ? fire/(1.+.91*fire) : fire;
            col=base*(sky*ao*(1.-person*.56)+key+vec3(1.58,.66,.20)*diffuseFire);
            // Patinated iron reflects a tighter rim than porous red rock.
            // Retain the dark hammer marks between the copper glints.
            vec3 receiver=u_kind==16. ? .05+.78*base : .21+1.32*base;
            col+=under*receiver*(.64+.36*ao);
            if (u_kind==16.) {
                vec3 eye=normalize(u_eye-v_world);
                float glint=pow(max(0.,dot(n,normalize(u_light+eye))),32.)*(.18+.82*shade.x);
                float fresnel=pow(1.-min(abs(dot(n,eye)),1.),3.);
                float reflected=pow(max(0.,dot(n,normalize(eye+vec3(0.,-1.,0.)))),18.);
                col+=vec3(.45,.32,.19)*glint+reflected*under*vec3(.83,1.12,1.5)
                     +fresnel*(vec3(.082,.059,.052)+.34*under+vec3(.22,.12,.045)*min(fire,1.));
            }
            if (u_kind==18. || u_kind==22.) {
                float pulse=.99+.103*sin(u_time*6.3+v_world.x)+.047*sin(u_time*13.1+v_world.z*.5);
                float core=smoothstep(.4,.94,base.r);
                vec3 white=vec3(.082,.155,.145)*smoothstep(.60,.93,base.g);
                vec3 mouth=base*vec3(1.46,1.,.52)+vec3(.38,.156,.02)*core;
                vec3 mica=base*vec3(1.35,1.,.60)+vec3(.30,.16,.06)*core;
                col=mix(col,((u_kind==22. ? mica : mouth)+white)*pulse,smoothstep(.16,.54,base.r));
            }
            if (u_kind>=19. && u_kind<=21.) {
                vec3 rune=u_kind==19. ? vec3(.294,.784,.847) :
                          u_kind==20. ? vec3(.847,.604,.235) : vec3(.659,.435,.831);
                float breathe=1.01+.095*sin(u_time*2.6+u_kind);
                col=v_sealed>.5 ? base*vec3(.13,.115,.105) : rune*breathe+base*.095;
            }
            if (u_impact.w>0.) {
                vec3 d=u_impact.xyz-v_world;
                float d2=dot(d,d);
                float facing=.32+.68*max(0.,dot(n,d)*inversesqrt(.02+d2));
                float flash=u_impact.w*facing*(1.-smoothstep(.2,8.,d2))/(.28+d2);
                col+=vec3(2.5,1.02,.24)*flash*(base+.12);
            }
            if (u_runeGlow.w>0.) {
                vec3 q=v_world-u_runeCenter.xyz;
                float spill=1.-smoothstep(1.,3.4,dot(q,q)*.38);
                col+=u_runeGlow.rgb*u_runeGlow.w*spill*base*(.45+.55*abs(n.y));
            }
        } else if (town) {
            vec3 dusk=mix(vec3(.215,.262,.365),vec3(.36,.413,.536),slope);
            vec3 rim=vec3(.565,.474,.389)*direct*(.22+.78*shade.x)*(1.-person);
            float gold=fire/(1.+.41*fire);
            col=base*(dusk*ao*(1.-person*.56)+rim+vec3(1.76,.874,.28)*gold);
            col+=vec3(.053,.024,.008)*gold;
        } else {
            col=base*(sky*ao*(1.-person*.57)+key+vec3(1.21,.51,.151)*fire);
            if (u_impact.w>0.) {
                vec3 d=v_world-u_impact.xyz;
                float line=exp(-abs(d.x)*7.-abs(d.z)*2.1)*step(0.,d.y)*(1.-smoothstep(4.,6.,d.y));
                float spill=1./(1.+dot(d,d)*.65);
                col+=vec3(1.,.31,.052)*(1.7*line+spill*(.22+base))*u_impact.w;
            }
        }
        if (u_kind==3. || u_kind==4.) {
            if (forge) fire=min(fire,.58);
            col=base*(vec3(.80,.84,.92)+.14*shade.x+vec3(.74,.34,.12)*fire);
        }
        if (u_kind==10.) {
            float window=smoothstep(.10,.53,base.r-base.b);
            col+=base*window*(.69+.075*sin(u_time*7.1+v_world.x));
        }
        if (u_kind==5. || u_kind==6.) {
            float ripple=grain(floor(uv*126.))*.028;
            if (forge) col=mix(col,base*vec3(.46,.62,.65)+ripple,.36);
            else col=mix(col,base*vec3(.58,.83,1.02)+vec3(.013,.027,.048)+ripple,.40);
            if (u_kind==5.) {
                float warm=clamp(fire*.52,0.,.65);
                col+=vec3(.24,.10,.026)*warm;
                if (town) {
                    vec2 p=floor(v_world.xz*17.)/17.;
                    float glint=sin(7.*p.y+u_time*2.4+sin(p.x*2.6-1.7*u_time));
                    glint*=cos(11.*p.y-2.1*u_time+sin(p.x*1.8));
                    col+=smoothstep(.74,.99,glint)*mix(vec3(.20,.29,.31),vec3(.6,.37,.13),warm);
                }
            }
        }
        float peak=max(col.r,max(col.g,col.b));
        bool emitter=u_kind==10. || u_kind==17. || u_kind==18. || u_kind==22.;
        if (!forge && !emitter) {
            col/=1.+.64*max(0.,peak-.83);
            if (col.r-col.b>.18) col*=min(1.,.874/max(.001,col.r));
        }
        if (forge) {
            float dust=smoothstep(31.,88.,v_depth)*(emitter ? .35 : .68);
            col=mix(forgeShoulder(col),forgeAir(),dust);
        } else col=mix(col,town ? vec3(.285,.35,.475) : vec3(.30,.40,.535),
                       smoothstep(28.,83.,v_depth)*(town ? .58 : .45));
    }
    gl_FragColor=vec4(col,clamp(v_depth/u_depthRange,.005,1.));
}
