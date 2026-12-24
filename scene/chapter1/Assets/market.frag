#ifdef GL_ES
precision highp float;
#endif
uniform sampler2D u_texture;
uniform sampler2D u_sunDepth;
uniform sampler2D u_actorAtlas;
uniform sampler2D u_floorAO;
uniform sampler2D u_groundHeight;
uniform vec4 u_groundBounds, u_aoBounds;
uniform vec2 u_heightRange;
uniform float u_aoFlip, u_aoPackedHeight;
uniform sampler2D u_guardAtlas;
uniform sampler2D u_baseCurrent;
uniform vec3 u_guardFeet;
uniform vec4 u_foeA, u_foeB, u_foeC;
uniform vec3 u_light;
uniform vec3 u_lightU;
uniform vec3 u_shadowAtlas;
uniform vec3 u_lightV;
uniform vec4 u_fireA;
uniform vec4 u_fireB;
uniform vec4 u_fireC;
uniform vec4 u_fireD;
uniform vec4 u_fireE;
uniform vec4 u_fireF;
uniform vec4 u_fireG;
uniform vec4 u_fireH;
uniform vec4 u_fireI;
uniform vec4 u_fireJ;
uniform vec4 u_fireK;
uniform vec4 u_fireL;
uniform vec4 u_fireM;
uniform vec4 u_fireN;
uniform vec4 u_fireO;
uniform vec4 u_fireP;
uniform vec4 u_fireQ;
uniform vec4 u_fireR;
uniform vec4 u_fireS;
uniform vec4 u_fireT;
uniform vec4 u_fireU;
uniform vec4 u_fireV;
uniform vec4 u_fireW;
uniform vec4 u_fireX;
uniform vec3 u_feet;
uniform vec3 u_right;
uniform vec2 u_frame;
uniform float u_kind;
uniform float u_roofCut;
uniform float u_watchGrade;
uniform vec3 u_eye;
uniform float u_paving;
uniform float u_time;
uniform vec2 u_diffuseSize;
varying vec3 v_world;
varying vec3 v_normal;
varying vec2 v_uv;
varying float v_depth;

float depthTap(vec2 p, float reference) {
    vec2 enc = texture2D(u_sunDepth,p).rg;
    float first = dot(enc,vec2(65280.0,255.0)) / 65535.0;
    return step(first,reference);
}
float visibility(vec3 n) {
    vec3 q = v_world + n * .020;
    vec2 uv = vec2(.5+dot(q,u_lightU)/u_shadowAtlas.x,.5-dot(q,u_lightV)/u_shadowAtlas.x);
    if(min(uv.x,uv.y)<0. || max(uv.x,uv.y)>1.) return 1.;
    float ref = .5+dot(q,u_light)/u_shadowAtlas.y + .00055;
    vec2 d = vec2(.90/u_shadowAtlas.z,0.0);
    return (2.0*depthTap(uv,ref) + depthTap(uv+d.xy,ref) + depthTap(uv-d.xy,ref)
           +depthTap(uv+d.yx,ref)+depthTap(uv-d.yx,ref))/6.0;
}
float lamp(vec4 source, vec3 n) {
    vec3 delta = source.xyz - v_world;
    float d2 = dot(delta,delta);
    if(source.w<=0. || d2>=43.) return 0.;
    float angle = max(.13,dot(n,normalize(delta+vec3(0.0,.001,0.0))));
    float falloff = max(0.0, 1.0-d2/43.0);
    return source.w * (0.94+.045*sin(u_time*6.3+source.x)+.02*sin(u_time*13.1)) *
           angle * falloff*falloff * 2.9/(1.0+.72*d2);
}
// Project onto the receiver itself so a stair edge can never expose a floating
// dithered quad or replace the depth of the ground under a standee.
float foeContact(vec4 foot) {
    vec3 d=v_world-foot.xyz;
    if (foot.w<=0. || abs(d.y)>.36 || dot(d.xz,d.xz)>1.25) return 0.;
    vec2 p=vec2(dot(d.xz,u_right.xz),dot(d.xz,vec2(-u_right.z,u_right.x)));
    return .63*foot.w*(1.-smoothstep(.08,.36,abs(d.y)))*exp(-dot(p,p*vec2(5.,17.)));
}
// Intersect the key-light ray with the upright animated cutout. Its shadow
// follows the same atlas row, stride and world dimensions as the actor.
float travellerShadow(vec3 normal) {
    if (normal.y < .8 || abs(v_world.y-u_feet.y) > .30) return 0.0;
    vec3 groundRay = u_light/u_light.y;
    vec3 front = vec3(-u_right.z,0.0,u_right.x);
    float denom = dot(front,groundRay);
    vec3 d = v_world-u_feet;
    float contact = .33*exp(-dot(d.xz,d.xz*vec2(10.0,21.0)));
    if (abs(denom)<.025) return contact;
    float h = -dot(d,front)/denom;
    float x = dot(d+groundRay*h,u_right);
    vec2 uv = vec2(.5+x/1.824,1.0-(h+v_world.y-u_feet.y+.076)/1.90);
    if (min(uv.x,uv.y)<.0 || max(uv.x,uv.y)>=1.0) return contact;
    return max(contact,.43*step(.5,texture2D(u_actorAtlas,(uv+u_frame)*.25).a));
}
uniform float u_soleUV, u_depthRange;
void main() {
    if (u_kind==25.) {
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
        vec3 pigment=sprite.rgb/max(sprite.a,.01);
        vec3 ivory=mix(vec3(1.,.88,.69),pigment,.34);
        // The transparent quad extends below the foot pivot. A floor contact
        // must not light a gold line under the boots on unobstructed terrain.
        float cover=1.-smoothstep(u_soleUV-.04,u_soleUV,v_uv.y);
        gl_FragColor=vec4(mix(ivory,vec3(1.,.69,.24),edge),cover*mix(.48,.88,edge));
        return;
    }
    if ((u_roofCut>.5 && u_roofCut<1.5 && u_feet.y>3.52 && u_feet.x<5.3) || u_roofCut>1.5) {
        vec3 head=u_feet+vec3(0.,1.09,0.);
        vec3 axis=normalize(head-u_eye);
        vec3 d=v_world-head;
        float t=dot(d,axis);
        float r=length(d-axis*t);
        if (t<.12 && r<1.11) {
            float pixels=fract(dot(floor(v_world*24.),vec3(.7549,.5698,.4931)));
            if (pixels>.05+.95*smoothstep(.76,1.11,r)) discard;
        }
    }
    vec2 uv = fract(v_uv);
    if (u_kind > .5) uv=clamp(v_uv,.00025,.99975);
    if(u_kind>9.5 && u_kind<10.5) {
        float tick=floor(u_time*7.0);
        uv=fract(v_uv+vec2(floor(1.5*sin(tick*.39+floor(v_uv.y*7.)))/64.0,-tick/64.));
    }
    if(u_kind>10.5 && u_kind<11.5) uv=fract(v_uv+vec2(0.,-floor(u_time*14.)/64.));
    if (u_kind>1.5 && u_kind<2.5) uv.x=(uv.x+mod(floor(u_time*8.0),6.0))/6.0;
    if (u_kind>2.5 && u_kind<3.5) uv=(uv+u_frame)*.25;
    if(u_kind>14.5 && u_kind<15.5) uv.x=(uv.x+mod(floor(u_time*7.),4.))/4.;
    if(u_kind>15.5 && u_kind<16.5) uv.x=(uv.x+mod(floor(u_time*7.),8.))/8.;
    if(u_kind>16.5 && u_kind<17.5) {
        float tick=floor(u_time*9.);
        uv=fract(v_uv+vec2(floor(1.4*sin(tick*.37+v_uv.y*3.))/96.,tick/96.));
    }
    if(u_kind>19.5 && u_kind<21.5) {
        float rate=u_kind<20.5 ? .95/2.80 : .98/2.15;
        uv=fract(v_uv-vec2(0.,rate*u_time));
    }
    if(u_kind>21.5 && u_kind<22.5) uv=fract(v_uv+vec2(.023,-.031)*u_time);
    if(u_kind>22.5 && u_kind<23.5) uv=fract(v_uv-vec2(0.,u_time*.70));
    if(u_kind>23.5) uv=vec2(clamp(v_uv.x,.001,.999),fract(v_uv.y-u_time*.54));
    vec4 tex=texture2D(u_texture,uv);
    // Closest remains exact around the player. Average the pixel footprint
    // only when multiple source texels are smaller than one screen pixel.
    if(u_kind<.5 || (u_kind>19.5 && u_kind<23.5)) {
        vec2 dx=dFdx(v_uv), dy=dFdy(v_uv);
        float footprint=max(length(dx*u_diffuseSize),length(dy*u_diffuseSize));
        float amount=smoothstep(.88,2.3,footprint);
        if(amount>.001) {
            vec2 a=.31*(dx+dy),b=.31*(dx-dy);
            vec4 filtered=(texture2D(u_texture,fract(uv+a))+texture2D(u_texture,fract(uv-a))+
                           texture2D(u_texture,fract(uv+b))+texture2D(u_texture,fract(uv-b)))*.25;
            tex=mix(tex,filtered,amount);
        }
    }
    if(u_kind>22.5 && u_kind<23.5) {
        vec2 quiet_uv=vec2(v_world.x/2.56,v_world.z/2.80-u_time*(.95/2.80));
        vec4 quiet=texture2D(u_baseCurrent,fract(quiet_uv));
        float t=v_uv.y;
        float eddy=.08*sin(v_world.x*4.1)*sin(3.14159*clamp(t,0.,1.));
        float whitewater=smoothstep(0.,.36,t+eddy)*(1.-smoothstep(.57,1.,t+eddy));
        tex=mix(quiet,tex,.78*whitewater);
    }
    if (tex.a<.5) discard;
    vec3 base=tex.rgb/max(tex.a,.01);
    if (u_paving>.5) {
        vec2 at=floor(v_world.xz*30.0)/30.0;
        float worn=1.0-smoothstep(.55,4.25,abs(at.x+.46*sin(at.y*.43)));
        float patch=.5+.5*sin(at.x*.73+at.y*.31)*cos(at.y*.83);
        base*=vec3(.91,.935,.95)+vec3(.13,.112,.058)*worn+vec3(.046,.072,.045)*patch;
        base=mix(base,vec3(.25,.265,.179),.112*(1.0-worn)*patch);
    }
    vec3 n=normalize(v_normal);
    float direct=max(0.0,dot(n,u_light));
    float shadow=visibility(n);
    vec2 xy=vec2(v_world.x,-v_world.z);
    vec2 aoUV=(xy-u_aoBounds.xy)/u_aoBounds.zw;
    vec2 groundUV=(xy-u_groundBounds.xy)/u_groundBounds.zw;
    float groundMix=0., contact=1.;
    bool inGrid=all(greaterThanEqual(groundUV,vec2(0.))) && all(lessThanEqual(groundUV,vec2(1.)));
    if(u_kind<.5 && n.y>.5 && all(greaterThanEqual(aoUV,vec2(0.))) && all(lessThanEqual(aoUV,vec2(1.))) &&
       (u_aoPackedHeight>.5 || inGrid)) {
        if (u_aoFlip>.5) aoUV.y=1.-aoUV.y;
        vec3 receiver=texture2D(u_floorAO,aoUV).rgb;
        contact=receiver.r;
        // Linear filtering commutes with this 16-bit decode. A zero code
        // denotes unbaked space. Reject it before mixing ambient visibility.
        vec2 unpack16=vec2(65280.,255.)/65535.;
        float ground, valid;
        if (u_aoPackedHeight>.5) {
            float h=dot(receiver.gb,unpack16);
            ground=h*64.-16.;
            valid=step(.5/65535.,h);
        } else {
            vec3 support=texture2D(u_groundHeight,groundUV).rgb;
            ground=u_heightRange.x+u_heightRange.y*dot(support.rg,unpack16);
            valid=support.b;
        }
        vec2 border=min(aoUV,1.-aoUV)*u_aoBounds.zw;
        groundMix=smoothstep(.5,.95,n.y)*(1.-smoothstep(.14,.74,abs(v_world.y-ground)));
        groundMix*=valid*smoothstep(0.,.45,min(border.x,border.y));
    }
    float actorShadow=travellerShadow(n);
    if (n.y>.48 && u_foeA.w+u_foeB.w+u_foeC.w>0.)
        actorShadow=max(actorShadow,max(foeContact(u_foeA),max(foeContact(u_foeB),foeContact(u_foeC))));
    if (n.y>.8 && abs(v_world.y-u_guardFeet.y)<.14) {
        vec3 g=v_world-u_guardFeet;
        actorShadow=max(actorShadow,.34*exp(-dot(g.xz,g.xz*vec2(10.0,18.0))));
        vec3 facing=vec3(-u_right.z,0.0,u_right.x);
        vec3 ray=u_light/u_light.y;
        float denom=dot(facing,ray);
        if(abs(denom)>.025) {
            float h=-dot(g,facing)/denom;
            vec2 at=vec2(.5+dot(g+ray*h,u_right)/1.44,1.0-(h+g.y)/1.65);
            if(min(at.x,at.y)>=0.0 && max(at.x,at.y)<1.0)
                actorShadow=max(actorShadow,.43*step(.5,texture2D(u_guardAtlas,at).a));
        }
    }
    float air=clamp(length(v_normal),.39,1.);
    vec3 lighting=vec3(.49,.54,.685)*air*mix(1.0,contact,groundMix)*(1.0-.48*actorShadow)
         +vec3(.56,.475,.37)*direct*shadow*(1.0-actorShadow);
    float fire=lamp(u_fireA,n)+lamp(u_fireB,n);
    if(u_fireC.w>0.)fire+=lamp(u_fireC,n);
    if(u_fireD.w>0.)fire+=lamp(u_fireD,n);
    if(u_fireE.w>0.)fire+=lamp(u_fireE,n);
    if(u_fireF.w>0.)fire+=lamp(u_fireF,n);
    if(u_fireG.w>0.)fire+=lamp(u_fireG,n);
    if(u_fireH.w>0.)fire+=lamp(u_fireH,n);
    if(u_fireI.w>0.)fire+=lamp(u_fireI,n);
    if(u_fireJ.w>0.)fire+=lamp(u_fireJ,n);
    if(u_fireK.w>0.)fire+=lamp(u_fireK,n);
    if(u_fireL.w>0.)fire+=lamp(u_fireL,n);
    if(u_fireM.w>0.)fire+=lamp(u_fireM,n);
    if(u_fireN.w>0.)fire+=lamp(u_fireN,n);
    if(u_fireO.w>0.)fire+=lamp(u_fireO,n);
    if(u_fireP.w>0.)fire+=lamp(u_fireP,n);
    if(u_fireQ.w>0.)fire+=lamp(u_fireQ,n);
    if(u_fireR.w>0.)fire+=lamp(u_fireR,n);
    if(u_fireS.w>0.)fire+=lamp(u_fireS,n);
    if(u_fireT.w>0.)fire+=lamp(u_fireT,n);
    if(u_fireU.w>0.)fire+=lamp(u_fireU,n);
    if(u_fireV.w>0.)fire+=lamp(u_fireV,n);
    if(u_fireW.w>0.)fire+=lamp(u_fireW,n);
    if(u_fireX.w>0.)fire+=lamp(u_fireX,n);
    vec3 col=base*(lighting+vec3(1.12,.58,.245)*fire);
    if ((u_kind>2.5 && u_kind<3.5) || (u_kind>8.5 && u_kind<9.5)) {
        col=base*(vec3(.75,.78,.84)+vec3(.34,.30,.24)*shadow+vec3(.9,.41,.16)*fire);
    }
    if (u_kind>3.5 && u_kind<4.5) col=base*(vec3(.88,.93,1.04));
    if ((u_kind>1.5 && u_kind<2.5) || (u_kind>4.5 && u_kind<5.5)) {
        col=base*(vec3(1.23,1.12,.97)+.07*sin(u_time*5.3));
    }
    if (u_kind>5.5 && u_kind<7.5) {
        float amber=smoothstep(.12,.37,base.r-base.b)*smoothstep(.24,.67,base.r);
        if(u_kind<6.5) {
            bool glass=(uv.x>.655 && uv.x<.795 && uv.y>.547 && uv.y<.75) ||
                       (uv.x>.687 && uv.x<.782 && uv.y>.14 && uv.y<.287);
            if(!glass) amber=0.0;
        } else {
            if(uv.x<.32 || uv.x>.685 || uv.y<.16 || uv.y>.73) amber=0.0;
        }
        col+=amber*vec3(.58,.29,.075);
    }
    if (u_kind>7.5 && u_kind<8.5) col=vec3(1.0,.57,.17);
    if(u_kind>9.5 && u_kind<11.5) {
        col=mix(col,base*vec3(.68,.88,1.05),.52);
        if(u_kind>10.5)col+=vec3(.045,.066,.078);
    }
    if (u_watchGrade>.5 && (u_kind<1.5 || u_kind>13.5)) {
        col *= vec3(1.085,1.056,1.035);
    }
    if(u_kind>14.5 && u_kind<15.5) col=base*vec3(1.18,1.09,.99);
    if(u_kind>15.5 && u_kind<16.5) col=base*vec3(.87,.90,1.05);
    if(u_kind>16.5 && u_kind<17.5) {
        col=mix(col,base*vec3(.69,.87,.99),.55);
        col=col*vec3(.70,.80,.91)+vec3(.013,.011,.012);
        float distanceFade=smoothstep(25.,55.,v_depth);
        col=mix(col,vec3(.128,.255,.327),.41*distanceFade);
    }
    if(u_kind>17.5 && u_kind<18.5) col=base*(.79+.13*sin(u_time*4.1+2.6*v_world.x));
    if(u_kind>18.5 && u_kind<19.5) {
        float glow=.92+.06*sin(u_time*6.3)+.04*sin(u_time*12.3);
        col+=base*vec3(.57,.22,.047)*glow;
    }
    if(u_kind>19.5) {
        col=mix(col,base*vec3(.78,.95,1.04),.40);
        if(u_kind>21.5 && u_kind<22.5) col+=vec3(.011,.028,.037);
    }
    float mist=smoothstep(34.0,60.0,v_depth)*.31;
    col=mix(col,vec3(.275,.322,.40),mist);
    // Reserve the top warm highlight band for authored emissive materials.
    bool emitter=u_kind==2. || (u_kind>=5. && u_kind<=8.) || u_kind==15. || u_kind==19.;
    if (!emitter && col.r-col.b>.18) col*=min(1.,.874/max(.001,col.r));
    gl_FragColor=vec4(col,clamp(v_depth/u_depthRange,.005,1.0));
}

