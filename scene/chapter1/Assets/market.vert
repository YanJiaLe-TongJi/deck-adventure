#ifdef GL_ES
precision highp float;
#endif
attribute vec4 a_position;
attribute vec3 a_normal;
attribute vec2 a_texCoord;
uniform mat4 u_MVPMatrix;
uniform vec3 u_origin;
uniform vec3 u_right;
uniform vec3 u_eye;
uniform vec3 u_forward;
uniform float u_kind;
uniform float u_time;
uniform vec4 u_rotation;
uniform vec3 u_spinAxis;
varying vec3 v_world;
varying vec3 v_normal;
varying vec2 v_uv;
varying float v_depth;
void main() {
    gl_Position = u_MVPMatrix * a_position;
    v_world = a_position.xyz;
    v_normal = a_normal;
    if(abs(u_rotation.w)>.001) {
        float a=u_time*u_rotation.w;
        vec3 k=normalize(u_spinAxis), r=v_world-u_rotation.xyz;
        v_world=u_rotation.xyz+r*cos(a)+cross(k,r)*sin(a)+k*dot(k,r)*(1.-cos(a));
        v_normal=v_normal*cos(a)+cross(k,v_normal)*sin(a)+k*dot(k,v_normal)*(1.-cos(a));
        gl_Position=u_MVPMatrix*vec4(v_world,1.);
    }
    if (u_kind>11.5 && u_kind<13.5) {
        float weight=pow(max(0.,1.-a_texCoord.y),2.);
        if (u_kind>12.5)weight=a_texCoord.x;
        v_world.x+=.046*weight*sin(2.4*u_time+.40*v_world.x+.66*v_world.z);
        gl_Position=u_MVPMatrix*vec4(v_world,1.);
    }
    if (u_kind>13.5 && u_kind<14.5) {
        float hem=a_texCoord.y*a_texCoord.y;
        v_world.z+=.055*hem*sin(2.1*u_time+4.2*a_texCoord.x+1.1*hem);
        gl_Position=u_MVPMatrix*vec4(v_world,1.0);
    }
    if (u_kind>7.5 && u_kind<8.5) {
        float i=floor(a_texCoord.x*.5);
        float t=fract(u_time*(.49+.032*i)+i*.217);
        v_world+=vec3(t*.17+sin(5.4*t+i*2.1)*.09,t*(.81+.06*i),t*.075);
        gl_Position=u_MVPMatrix*vec4(v_world,1.0);
    }
    if ((u_kind > 2.5 && u_kind < 3.5) || (u_kind>8.5 && u_kind<9.5)) {
        v_world = u_origin + u_right * a_position.x + vec3(0.0,a_position.y,0.0);
        v_normal = vec3(-u_right.z,0.0,u_right.x);
    }
    v_depth = dot(v_world - u_eye, u_forward);
    v_uv = a_texCoord;
}

