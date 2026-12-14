attribute vec4 a_position;
attribute vec3 a_normal;
attribute vec2 a_texCoord;
uniform mat4 u_MVPMatrix, u_model;
uniform float u_kind, u_time, u_actorMirror;
uniform float u_chapterTheme;
// Signed radii encode the state of the actual pad, including distant pads.
uniform vec4 u_altars[7];
varying vec3 v_world, v_normal;
varying vec2 v_uv;
varying float v_depth;
varying float v_sealed;
uniform vec3 u_eye, u_forward, u_right;
// Local OBJ -> normalized distance along the span. Non-bridge draws use zero.
uniform vec4 u_bridgeSpan;
uniform vec3 u_bridgeAxis;
uniform vec4 u_bridgeMotion; // sin(roll), 1-cos(roll), heave, midpoint sag
vec3 rollDelta(vec3 v) {
    return cross(u_bridgeAxis,v)*u_bridgeMotion.x+
           (u_bridgeAxis*dot(u_bridgeAxis,v)-v)*u_bridgeMotion.y;
}
void main() {
    vec4 p=a_position;
    vec3 normal=a_normal;
    if (dot(u_bridgeSpan.xy,u_bridgeSpan.xy)>0.) {
        // Keep both sockets still. Mirror kinetic::BridgeVerticalOffset,
        // including rotation of the already bowed deck below the pivot.
        float u=clamp(dot(vec3(p.xz,1.),u_bridgeSpan.xyz),0.,1.);
        float d=min(u,1.-u)-u_bridgeSpan.w;
        float pin=smoothstep(0.,.16,d);
        float flex=u_bridgeSpan.w>0. ? smoothstep(0.,.04,d) : 1.;
        p.xyz+=pin*rollDelta(p.xyz);
        p.y+=pin*u_bridgeMotion.z+sin(3.14159265*u)*u_bridgeMotion.w*flex;
        normal+=pin*rollDelta(normal);
    }
    v_uv=a_texCoord;
    if ((u_kind==3.0 || u_kind==14.0) && u_actorMirror>.5) v_uv.x=1.-v_uv.x;
    if (u_kind==7.0) {
        // World-stable gusts move the tips of the exported flame tongues, not their bases.
        float seed=dot(floor(p.xyz*1.7),vec3(.73,.16,1.1));
        p.xyz+=vec3(.021*sin(u_time*8.4+seed),.035*sin(u_time*10.7+seed),
                    .018*cos(u_time*7.7+seed));
    }
    if (u_kind==1.0) {
        p.x+=.055*pow(1.-clamp(a_texCoord.y,0.,1.),2.)*sin(u_time*2.3+p.x*.37+p.z*.59);
    }
    if (u_kind==11.0) {
        float tip=1.-a_texCoord.y;
        p.xyz+=u_right*((a_texCoord.x-.5)*a_normal.x+.045*tip*sin(u_time*7.+p.x));
        p.y+=tip*a_normal.y;
    }
    if (u_kind==13.0) {
        float i=a_normal.x, wind=a_normal.y;
        float seed=fract(sin(i*16.71)*3151.13);
        float age=fract(u_time*mix(5.,2.8,wind)+i*.618);
        float x=mix(-age*1.12,2.8-age*7.4,wind);
        float side=mix((seed-.5)*age*.8,sign(seed-.5)*(.68+fract(i*.763)*.88),wind);
        float y=mix((seed-.42)*age*.55-age*age*.24,-.27-fract(i*.321)*1.65,wind);
        float fade=1.-age;
        float len=mix(.11+age*.21,.53+seed*.86,wind)*(.3+.7*fade);
        float width=mix(.025,.026,wind)*fade;
        p.xyz+=vec3(x-a_texCoord.x*len,y+(a_texCoord.y-.5)*width,side);
        v_uv.y+=2.*wind;
    }
    gl_Position=u_MVPMatrix*p;
    v_world=(u_model*p).xyz;
    v_normal=mat3(u_model[0].xyz,u_model[1].xyz,u_model[2].xyz)*normal;
    // Unlit cards store a shared animation phase in the unused normal Z.
    if (u_kind==11. || u_kind==12.)
        v_normal.z=mod(floor(u_time*9.+a_normal.z),6.);
    v_depth=dot(v_world-u_eye,u_forward);
    v_sealed=0.;
    if (u_chapterTheme>2.5 && u_kind>=19. && u_kind<=21.) {
        for (int i=0; i<7; ++i) {
            vec3 d=v_world-u_altars[i].xyz;
            if (u_altars[i].w<0. && dot(d,d)<u_altars[i].w*u_altars[i].w)
                v_sealed=1.;
        }
    }
}
