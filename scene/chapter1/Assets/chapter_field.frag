#ifdef GL_ES
precision highp float;
#endif
uniform sampler2D u_texture;
uniform float u_clock;
varying vec2 v_uv;
void main(){
    vec2 uv=v_uv;
    vec3 color=texture2D(u_texture,uv).rgb;
    // The right-hand torn pennant is attached at the pole; only its free end flutters.
    if(uv.x>.883 && uv.x<.978 && uv.y>.198 && uv.y<.315){
        float loose=1.0-smoothstep(.888,.974,uv.x);
        float shift=floor(1.8*loose*sin(u_clock*2.8+uv.x*93.0)+.5);
        vec3 moved=texture2D(u_texture,uv+vec2(0,shift/360.0)).rgb;
        float red=max(color.r-color.g,moved.r-moved.g);
        color=mix(color,moved,smoothstep(.045,.12,red));
    }
    vec2 hearth=(uv-vec2(.654,.333))*vec2(640.,360.);
    color+=vec3(.091,.038,.009)*exp(-dot(hearth,hearth)*.030)*(.81+.19*sin(8.4*u_clock));
    for(int i=0;i<4;++i){
        float fi=float(i);float t=fract(u_clock*(.43+.026*fi)+.253*fi);
        vec2 spark=vec2(.654+(.0016*sin(4.1*t+fi)+t*.003),.327-.018*t);
        vec2 d=abs(floor(uv*vec2(640.,360.))-floor(spark*vec2(640.,360.)));
        if(max(d.x,d.y)<.5)color=mix(color,vec3(.93,.58,.28),.55*(1.-t));
    }
    gl_FragColor=vec4(color,1.);
}

