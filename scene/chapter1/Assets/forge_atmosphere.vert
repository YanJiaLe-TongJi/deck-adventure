// Immutable emitter quads, animated in metres. The same time and camera
// produce the same vertices on every visit, including streaming comparisons.
attribute vec3 a_position, a_color;
attribute vec2 a_texCoord;
attribute vec4 a_motion;  // effect, unique seed, spread, rise
uniform mat4 u_MVPMatrix;
uniform vec3 u_right, u_up, u_feet, u_eye;
uniform float u_time;
uniform vec4 u_impact; // impact point and age, seconds
uniform vec4 u_transfer; // centre, signed power (-depart / +arrive)
varying vec2 v_local;
varying vec4 v_color;
varying vec2 v_fx;

float hash(float x) { return fract(sin(x*51.97+13.2)*2147.145); }
float envelope(float a) { return smoothstep(0.,.14,a)*(1.-smoothstep(.64,1.,a)); }
vec2 turn(float a) { return vec2(cos(a),sin(a)); }
void main() {
    float kind=a_motion.x, seed=a_motion.y, radius=a_motion.z, rise=a_motion.w;
    float f=hash(seed), g=hash(seed+42.), h=hash(seed+91.);
    vec3 p=a_position, rgb=a_color;
    vec2 uv=a_texCoord, size=vec2(0.);
    float alpha=1.;
    v_local=uv;
    v_fx=vec2(kind,0.);
    if (kind<1.5) {
        float cycle=fract(seed*.618034+u_time*(.099+.11*g));
        float angle=6.283*f+(kind<.5 ? cycle*(3.8+3.5*h) : u_time*(.58+.35*h));
        vec2 drift=turn(angle)*(.16+.55*g)+turn(angle*1.72)*.18;
        if (kind<.5) {
            p.xz+=radius*sqrt(h)*turn(f*6.283)+drift;
            p.y+=cycle*rise;
            alpha=envelope(cycle);
        } else {
            // Periodic world coordinates avoid a cloud glued to the player.
            // A particle wraps only after fading out at the volume boundary.
            vec3 cell=vec3(2.*radius,rise,2.*radius);
            vec3 home=vec3(f,h,g)*cell+vec3(drift.x,u_time*(.74+.84*g),drift.y);
            vec3 delta=mod(home-u_feet+.5*cell,cell)-.5*cell;
            p=u_feet+delta;
            vec3 fade=1.-smoothstep(vec3(.32),vec3(.5),abs(delta)/cell);
            alpha=fade.x*fade.y*fade.z*smoothstep(.9,2.7,length(delta.xz));
        }
        float flash=.5+.34*sin(seed+5.6*u_time)+.16*sin(seed*2.7+10.4*u_time);
        rgb=mix(vec3(1.,.17,.017),vec3(1.,.80,.25),flash);
        size=vec2(.077+.077*g,.112+.118*g)*(.86+.27*flash);
        uv.x+=uv.y*.24*sin(angle);
        alpha*=.50+.46*flash;
    } else if (kind<2.5) {
        // A stack of independently expanding, rotating wisps per vent.
        float a=fract(seed*.618034+u_time*(.128+.045*h));
        float angle=6.283*f+a*1.58;
        p.y+=a*rise;
        p.xz+=radius*(turn(angle)*(.12+.32*a)+vec2(.51,.13)*a*a);
        size=radius*(.28+.99*a)*vec2(.91,1.17);
        vec2 spin=turn(angle);
        v_local=vec2(dot(uv,spin),dot(uv,vec2(-spin.y,spin.x)));
        bool sealed=a_color.r<.1;
        alpha=(sealed ? .48 : .27)*envelope(a);
        if (sealed) rgb+=vec3(.21,.20,.21)*smoothstep(.12,.84,a);
        else rgb+=vec3(.31,.084,.016)*(1.-smoothstep(.03,.68,a));
    } else if (kind<6.5) {
        float close=1.-smoothstep(1.6,5.5,distance(p,u_feet));
        float event=distance(p,u_transfer.xyz)<.5 ? u_transfer.w : 0.;
        float charge=abs(event);
        float beat=.5+.5*mix(sin(1.81*u_time+seed),sin(4.35*u_time+seed),close);
        float power=.52+.23*close+.22*beat+.55*charge;
        v_fx.y=event;
        if (kind<3.5) {
            p.xz+=uv*radius*1.18;
            p.y+=.153;
            alpha=power;
        } else if (kind<4.5) {
            float age=fract(f+u_time*(.29+.20*h));
            p.xz+=radius*(.53+.4*g-.23*age)*turn(seed*2.4+age*1.73);
            p.y+=.18+age*rise*(.62+.50*g);
            size=vec2(.086,.139)*(.72+.6*h);
            alpha=envelope(age)*power;
        } else if (kind<5.5) {
            // Shell fragments accelerate into the gate, then fan out at landing.
            float t=event<0. ? charge : 1.-charge;
            float r=event<0. ? 1.31-.96*t : .32+2.28*t;
            p.xz+=turn(seed*2.4+g+t*.75)*r*(.46+.61*f);
            p.y+=.18+rise*t*(.24+.76*g)-1.25*t*t;
            size=vec2(.12,.24)*(.52+.61*h);
            alpha=min(1.,charge*2.4);
        } else {
            p.y+=.14+(uv.y+1.)*.5*rise;
            p+=u_right*uv.x*radius*(1.13-.41*charge);
            alpha=charge;
        }
    } else if (kind<7.5) {
        // Small, depth-tested aureoles also cover a lantern seen against a
        // deep background where the lens must reject cross-layer samples.
        p+=normalize(u_eye-p)*.17;
        size=vec2(radius);
        alpha=rise*(.94+.11*sin(u_time*6.3+p.x)+.045*sin(u_time*13.1+p.z*.5));
    } else if (kind<8.5) {
        // Ballistic slag. Stretch each hot core along its projected velocity.
        float t=u_impact.w;
        float life=radius*(.58+.42*f);
        // The pressure kick clears the anvil lip before drag slows the spray.
        vec2 lateral=turn(seed*2.39996+g*.38)*(2.3+2.3*h);
        float drag=exp(-4.8*t), vertical=2.4+4.9*g;
        p=u_impact.xyz;
        p.xz+=lateral*(1.-drag);
        p.y+=vertical*t-12.8*t*t;
        lateral*=4.8*drag;
        vec3 velocity=vec3(lateral.x,vertical-25.6*t,lateral.y);
        vec2 d=vec2(dot(u_right,velocity),dot(u_up,velocity));
        vec2 dir=normalize(d+vec2(.0001));
        float hot=1.-smoothstep(.025,life,t);
        rgb=mix(vec3(1.,.19,.018),vec3(1.,.87,.32),hot*(.64+.36*h));
        alpha=1.-smoothstep(.45*life,life,t);
        uv=dir*(uv.y*(.105+.017*length(d)))+vec2(-dir.y,dir.x)*uv.x*(.046+.027*f);
        size=vec2(.68+.32*hot);
    } else if (kind<9.5) {
        p=u_impact.xyz;
        p+=normalize(u_eye-p)*.22;
        float heat=clamp(1.-u_impact.w/radius,0.,1.);
        size=vec2(1.52,.94)*(.64+.36*heat);
        alpha=heat*heat;
    }
    else if (kind<13.5) {
        // Phase is spatial, so lateral camera motion has real parallax.
        float t=u_time;
        vec3 cell=vec3(2.*radius,rise,2.*radius);
        vec3 home=vec3(f,h,g)*cell;
        if (kind<10.5) {
            home+=vec3(.73*sin(seed+t),.33*cos(seed+1.26*t),.65*cos(seed+.7*t));
            size=vec2(.104+.09*g);
            alpha=(.46+.39*sin(seed+t*2.6))*(1.-u_transfer.w);
        } else if (kind<11.5) {
            home+=vec3(-t*(.93+g)+sin(seed+1.33*t),-t*(1.65+1.4*h),.44*cos(seed+t));
            size=vec2(.068,.10)*(.61+.77*h);
            alpha=clamp(abs(u_transfer.w),0.,1.)*(.31+.54*g);
        } else if (kind<12.5) {
            home+=vec3(-t*8.3,-.74*t+.27*sin(seed+t),.83*cos(seed+t));
            size=vec2(.53+.76*h,.025);
            uv.y+=uv.x*2.4;
            alpha=.16;
        } else {
            home.x+=t*.68;
            size=vec2(6.3,1.21)*(.8+.58*g);
            alpha=.065+.08*u_transfer.w;
        }
        vec3 delta=mod(home-u_feet+.5*cell,cell)-.5*cell;
        vec3 fade=1.-smoothstep(vec3(.32),vec3(.50),abs(delta)/cell);
        alpha*=fade.x*fade.y*fade.z;
        p=u_feet+delta;
        if (kind<10.5 || kind>12.5) p.y+=1.65;
    } else {
        float age=fract(seed*.631+u_time*(.34+.58*g));
        p=u_transfer.xyz+vec3((h-.5)*(.14+1.84*age),age*rise,.31+age*g*2.41);
        size=vec2(.067,.15)*(.58+f);
        alpha=envelope(age)*max(0.,-1.-u_transfer.w);
    }
    // Cull all four corners together, even for a tilted or tall primitive.
    float range=distance((kind==3. || kind==6.) ? a_position : p,u_eye);
    alpha*=smoothstep(4.,13.,range)*(1.-smoothstep(57.,86.,range));
    v_color=vec4(rgb,alpha);
    p+=u_right*(uv.x*size.x)+u_up*(uv.y*size.y);
    gl_Position=u_MVPMatrix*vec4(p,1.);
    if (alpha<.002) gl_Position=vec4(2.,2.,2.,1.);
}
