attribute vec4 a_position;
attribute vec3 a_normal;
attribute vec2 a_texCoord;
uniform mat4 u_MVPMatrix, u_model;
uniform float u_kind, u_time, u_actorMirror;
varying vec3 v_world, v_normal;
varying vec2 v_uv;
varying float v_depth;
uniform vec3 u_eye, u_forward, u_right;
void main() {
    vec4 p=a_position;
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
    v_normal=mat3(u_model[0].xyz,u_model[1].xyz,u_model[2].xyz)*a_normal;
    v_depth=dot(v_world-u_eye,u_forward);
}
