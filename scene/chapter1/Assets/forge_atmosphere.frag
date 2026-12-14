#ifdef GL_ES
precision highp float;
#endif
uniform sampler2D u_texture;
uniform float u_time;
varying vec2 v_local;
varying vec4 v_color;
varying vec2 v_fx;

float line(float d,float width) {
    return 1.-smoothstep(width*.45,width+max(.002,.56*fwidth(d)),abs(d));
}
// Engraved diamonds, short bars and counter-rotating breaks. Local UV
// lies in the horizontal XZ plane, so all strokes foreshorten together.
float seal(vec2 p) {
    float r=length(p);
    float a=atan(p.y,p.x+.00001);
    float outer=a-.23*u_time, inner=a+.35*u_time;
    float tooth=abs(fract(outer*1.909859+.5)-.5);
    float ticks=line(r-.837,.008)*smoothstep(.055,.103,tooth);
    float diamond=line(abs(r-.827)+.33*tooth-.045,.009);
    float middle=line(r-.531,.010)*smoothstep(-.66,-.32,cos(inner*6.));
    float rune=abs(fract(inner*1.2732395+.5)-.5);
    float bars=line(r-.47,.054)*line(rune,.038);
    float notch=line(abs(r-.45)-.12*rune,.012)*(1.-smoothstep(.15,.23,rune));
    float halo=.21*exp(-16.*abs(r-.72))+.14*exp(-8.*abs(r-.50));
    float wave=.0;
    if (abs(v_fx.y)>.001) {
        float front=v_fx.y<0. ? .88+.67*v_fx.y : .2+.78*(1.-v_fx.y);
        wave=abs(v_fx.y)*line(r-front,.029);
    }
    return halo+.71*ticks+.85*diamond+.64*middle+.82*max(bars,notch)+wave;
}
void main() {
    vec2 p=v_local;
    float k=floor(v_fx.x+.5), r2=dot(p,p), f;
    vec3 tint=v_color.rgb;
    if (k==2. || k==13.) {
        f=texture2D(u_texture,.5+.5*p).a;
    } else if (k==3.) {
        f=seal(p);
    } else if (k==6.) {
        float y=p.y*.5+.5;
        float shaft=exp(-p.x*p.x*2.8);
        float rib=pow(.5+.5*cos(29.*p.x+2.*sin(3.*y-u_time*8.)),7.);
        f=(.41+.44*rib)*shaft*(1.-smoothstep(.06,.97,y));
        f+=.40*line(abs(p.x)-.70+.14*y,.018)*(1.-y);
        f*=1.-smoothstep(.88,1.,abs(p.x));
    } else if (k==8.) {
        float streak=exp(-8.*p.x*p.x)*(1.-smoothstep(.12,1.,abs(p.y)));
        f=streak+.42*exp(-3.8*r2);
        tint=mix(tint,vec3(1.,.94,.54),.86*streak);
    } else if (k==7. || k==9.) {
        f=exp(-4.9*r2)*(1.-smoothstep(.69,1.,r2));
    } else {
        float core=1.-smoothstep(.09,.28,abs(p.x)+.82*abs(p.y));
        f=core+.33*exp(-5.4*r2);
        tint=mix(tint,vec3(1.,.96,.8),core*.24);
    }
    gl_FragColor=vec4(tint,min(1.,v_color.a*f));
}
