// River Town, from the outer farms to the snowline. All coordinates are on a
// 320 x 180 pixel grid. Light falls from the valley opening behind the town.
function river(p,id) {
  p.layer('sky')
  const rnd=(a,b)=>p.rand(a,b), S=Math.sin, C=Math.cos, M=Math.round, pi=Math.PI
  const pixel=(x,y,c)=>p.pixel(M(x),M(y),c)
  const box=(x,y,w,h,c)=>{ if(w>0&&h>0)p.rect(M(x),M(y),M(w),M(h),c) }
  const line=(x,y,u,v,c)=>p.line(M(x),M(y),M(u),M(v),c)
  const poly=(c,...a)=>p.poly(a.map(([x,y])=>[M(x),M(y)]),c)
  const oval=(x,y,w,h,c)=>p.ellipse(M(x),M(y),M(w),M(h),c)
  const disk=(x,y,r,c)=>p.circle(M(x),M(y),M(r),c)
  const colors=s=>s.split(' ').map(k=>'#'+k)
  const mix=(a,b,t)=>'#'+[1,3,5].map(i=>M(parseInt(a.slice(i,i+2),16)*(1-t)+parseInt(b.slice(i,i+2),16)*t).toString(16).padStart(2,'0')).join('')
  const themes=[
    // high sky / low sky / rim light / cloud / peak / crag / snow / ridge / pine / water
    '3c4b79 d8a6ad ffe5a3 917e9f 81829f 5a6287 ffe0ca 434f73 27354c 466780',
    '5b3d5b f38242 ffda75 a04e4a a05356 723e52 ffd69e 53364d 302539 764957',
    '396391 90c3c7 ffe6a9 7395ad 7898af 536d96 e4f3df 394f70 20344c 235976',
    '273958 7897a1 ffcb8f 51607a 617089 405371 bad5d3 32445e 202b40 2d5062',
    '445a77 e0996c ffe79e a07680 997784 735b72 fbd5af 5f5267 343248 4e646c',
    '172a4b 7088a1 f6e5b5 4b5e82 596c96 384977 d0dcea 263651 192335 263d61',
    '15355a 70bec9 d3f6ee 447c9d 5693af 335682 d4fbff 2d4a6b 1b2e4e 205977'
  ]
  const t=[0,1,2,4,3,1,0,4,5,4,2,3,2,0,4,1,3,0,4,3,5,5,6,2,6][id]
  const [high,low,light,cloud,peak,crag,snow,ridge,pine,water]=colors(themes[t])
  const [ink,shade,log,beam,bark,wood,honey,straw,red,cloth,scarlet,flame,fire,ember]=colors(
    '171725 272332 312330 502f31 754838 a56842 d79550 f8cb69 561f2b 973333 dc4930 fff2a3 ff922d c64128')
  const stone=colors(t===6?'1c2940 283b53 3b5268 506c81 7391a0 bad8db':
    t===5?'1c1b32 2c2e47 41415c 535574 717694 b6a9a8':
    t===1?'291f2f 432a38 62404a 805355 ac7362 e7ae72':
    '211f32 363245 514552 695b5f 977665 d9ab79')
  const [dark,deep,rock,wall,edge,cap]=stone
  const cold=t===6,wet=[2,3,4,6,12,22,23].includes(id)
  const sun=[106,211,221,118,205,195,85,191,199,112,98,122,91,194,211,145,111,195,115,200,101,204,221,176,137][id]
  const sy=[26,41,20,34,23,32,32,25,22,31,16,27,20,32,33,32,22,29,24,25,20,26,21,16,24][id]
  const grad=(a,b,top,bottom,n)=>{
    for(let i=0;i<n;i++){const y=M(a+i*(b-a)/n);box(0,y,320,M(a+(i+1)*(b-a)/n)-y,mix(top,bottom,i/(n-1)))}
  }
  // Scalloped cloud masses broken into stepped, sunlit banks.
  grad(0,64,high,low,18);box(0,64,320,116,low)
  for(let r=38;r>8;r-=3) disk(sun,sy,r,mix(mix(high,low,sy/65),light,.05+.8*((38-r)/29)**1.6))
  disk(sun,sy,t===5?10:8,light)
  if(t===5)disk(sun+4,sy-3,9,mix(high,low,.30))
  for(let i=0;i<15;i++) {
    const x=rnd(-30,315),y=rnd(1,37),w=rnd(15,58)
    if(Math.abs(x+w/2-sun)<35)continue
    const v=mix(cloud,low,y/80),rim=mix(v,light,t===1?.58:.32)
    for(let j=0;j<6;j++){
      let a=rnd(0,w),b=rnd(1,4)
      oval(x+a,y-b,rnd(6,18),b+1,v)
    }
    box(x-8,y,w+12,2,v);box(x+5,y+2,w-4,1,rim)
    box(x+w-10,y+3,16,1,rim)
  }
  for(let i=0;i<10;i++)box(rnd(0,318),rnd(28,52),rnd(6,32),1,mix(low,light,.33))
  function mountain(x,y,w,depth) {
    const far=depth?mix(peak,low,.24):peak, base=depth?peak:crag
    const z=y+8, h=67-y, side=x>sun?1:-1
    const pt=(a,b)=>[x+side*a*w,y+b*h]
    poly(base,pt(-1,1),pt(-.58,.56),pt(-.44,.53),pt(-.18,.17),pt(-.1,.16),pt(0,0),pt(.3,.33),pt(.41,.32),pt(.61,.64),pt(.7,.65),pt(1,1))
    poly(far,pt(-1,1),pt(-.58,.56),pt(-.44,.53),pt(-.18,.17),pt(-.1,.16),pt(0,0),pt(-.13,.33),pt(-.02,.32),pt(-.33,.75),pt(-.37,.7),pt(-.51,.9))
    const ice=depth?mix(snow,peak,.47):snow
    poly(ice,pt(-.455,.54),pt(-.18,.17),pt(-.1,.16),pt(0,0),pt(.26,.29),pt(.13,.22),pt(.07,.29),pt(.0,.13),pt(-.12,.36),pt(-.1,.26),pt(-.26,.48),pt(-.24,.38))
    poly(mix(ice,crag,.48),pt(.0,.04),pt(.12,.17),pt(.29,.47),pt(.10,.26),pt(.07,.29))
    for(let j=0;j<6;j++) {
      let [u,v]=pt(.30+j*.031,.36+j*.043)
      line(u,v,u+side*rnd(7,15),v+rnd(8,17),far)
    }
  }
  for(let x=-10;x<355;x+=34)mountain(x,rnd(18,36),rnd(40,65),1)
  for(let x=-8;x<365;x+=84)mountain(x+rnd(0,19),rnd(cold?1:9,28),rnd(43,79),0)
  function fir(x,y,h,a,b) {
    box(x-1,y-h,2,h,a)
    for(let i=1;i<=5;i++){
      let v=y-h+h*(i*.152),w=h*(.04+.037*i)
      poly(a,[x-w,v+2],[x,v-.23*h],[x+w,v+1],[x+w*.42,v],[x+w*.65,v+3],[x,v+1],[x-w*.75,v+3])
      if(b){
        const d=sun>x?1:-1
        poly(b,[x,v-.21*h],[x+d*w,v+1],[x+d*w*.5,v-1],[x+d*w*.22,v+1])
      }
    }
  }
  for(let x=0;x<323;x+=3) {
    let y=M(57-5*C((x+17*id)/41)-4*S(x/16))
    box(x,y,4,78-y,ridge)
    fir(x,y+1,rnd(3,9),ridge)
  }
  function town(x,y,w) {
    for(let i=x;i<x+w;i+=rnd(6,12)){
      const h=rnd(8,17),d=rnd(8,15),u=y-h
      box(i,u,d,h,pine);box(i,u,2,h,mix(ridge,peak,.4))
      poly(pine,[i-2,u],[i+3,u-rnd(3,9)],[i+d-1,u-4],[i+d+2,u])
      box(i+3,u-6,2,7,pine)
      if(rnd(0,2))box(i+4,u+2,2,2,light)
    }
  }
  if(![11,14,22,23,24].includes(id)){
    town(-3,75,88);town(185,76,126)
    if([0,5,9,12,13,15,18].includes(id))town(75,74,104)
  }
  for(let x=0;x<325;x+=rnd(3,8)) {
    const y=73+4*S(x/31),d=Math.abs(sun-x)
    if(d>52)fir(x,y+3,rnd(7,Math.min(34,10+M(d/9))),pine)
  }
  box(0,73,320,32,pine)
  // Thin shelves of haze pick out the distance between roofs and foothills.
  if(!wet) {
    const lip=mix(ridge,cloud,.32)
    for(let x=0;x<320;x+=7){
      const y=69+M(S(x*.07+id)*3+C(x*.03)*4)
      box(x,y,9,25,lip)
      for(let i=0;i<6;i++)fir(x+i*2,y+10,rnd(6,15),mix(ridge,pine,.25))
    }
    for(let x=0;x<322;x+=9) {
      const y=82+M(5*S(x*.03))
      oval(x,y,14,5,mix(beam,pine,.36))
      box(x,y-4,11,1,mix(wood,ridge,.42))
    }
  }
  for(let i=0;i<4;i++){
    const x=sun+(sun>160?-1:1)*(32+i*8),y=10+M(S(id+i)*3)+i
    line(x-2,y-1,x,y+1,ridge);line(x,y+1,x+2,y-1,ridge)
  }
  if(wet){
    grad(69,99,water,mix(water,ink,.4),8)
    for(let i=0;i<175;i++){
      const x=rnd(0,319),y=rnd(69,99)
      box(x,y,rnd(2,16),1,Math.abs(sun-x)<rnd(7,35)?rnd(0,2)?light:low:rnd(0,3)?mix(water,low,.32):ridge)
    }
  }
  p.layer('scenery')
  function masonry(x,y,w,h,side=0) {
    box(x,y,w,h,dark)
    for(let j=0;j<h;j+=5) {
      for(let i=-(j%2)*6;i<w;i+=12){
        let X=Math.max(x,x+i), W=Math.min(x+w-1,x+i+11)-X
        if(W<2)continue
        const v=side?rnd(1,2):rnd(2,3)
        box(X,y+j,W,Math.min(4,h-j),stone[v])
        box(X,y+j,rnd(2,W),1,stone[v+1])
        if(v===3&&j+2<h)box(X+2,y+j+2,3,1,rock)
      }
    }
  }
  function post(x,y,h,w=5) {
    box(x,y-h,w,h,ink);box(x+1,y-h,w-2,h,beam)
    box(x+1,y-h,1,h,bark);box(x,y-h,w,1,honey)
    if(w>4){box(x,y-h+3,w,2,ink);box(x+1,y-h+3,w-2,1,rock)}
  }
  function brace(x,y,u,v,wide=2) {
    for(let i=0;i<wide;i++)line(x,y+i,u,v+i,log)
    line(x,y,u,v,bark)
  }
  function fence(x,y,w,high=15,board=false) {
    for(let i=x;i<x+w;i+=board?7:19){
      const h=high+rnd(-2,2)
      post(i,y,h,board?7:5)
      if(board)poly(beam,[i,y-h],[i+2,y-h-5],[i+6,y-h])
    }
    for(const l of [5,high-4]){ box(x,y-l,w,3,log);box(x,y-l,w,1,bark) }
  }
  function flamepit(x,y,r=1){
    const a=(u,v)=>[x+u*r,y-v*r]
    poly(ember,a(-6,2),a(-5,11),a(-3,7),a(2,21),a(2,12),a(4,9),a(6,14),a(5,2))
    poly(fire,a(-4,1),a(-4,8),a(-2,6),a(1,16),a(2,8),a(4,5),a(3,1))
    poly(flame,a(-2,0),a(-1,10),a(1,6),a(2,2),a(1,0))
    for(let i=0;i<6;i++)pixel(x+r*rnd(-6,7),y-r*rnd(11,23),i%2?honey:fire)
  }
  function brazier(x,y) {
    oval(x,y,9,2,ink);post(x-2,y,12)
    flamepit(x,y-12,.81)
    poly(ink,[x-8,y-13],[x+8,y-13],[x+5,y-7],[x-5,y-7])
    box(x-8,y-13,16,1,honey);box(x-5,y-10,10,1,beam)
  }
  function flag(x,y,h=23,d=1) {
    box(x,y-3,2,h+11,log);pixel(x,y-4,honey)
    const a=(u,v)=>[x+d*u,y+v]
    poly(red,a(0,0),a(13,2),a(27,-1),a(33,3),a(24,h*.41),a(31,h*.7),a(14,h*.81),a(0,h*.7))
    poly(cloth,a(1,1),a(14,3),a(24,1),a(28,2),a(17,6),a(9,7),a(2,5))
    line(x+d,y,x+14*d,y+2,scarlet)
    poly(honey,a(6,4),a(10,8),a(6,12),a(4,8))
  }
  function banner(x,y,w,h) {
    box(x-2,y,w+4,3,log);box(x-2,y,w+4,1,cap)
    poly(red,[x,y+2],[x+w,y+2],[x+w,y+h],[x+w*.5,y+h+7],[x,y+h])
    box(x+2,y+2,w-4,h-4,cloth)
    box(x+2,y+3,1,h-6,honey);box(x+w-3,y+3,1,h-6,honey)
    const u=x+w/2,v=y+h*.44
    poly(straw,[u-4,v],[u,v-7],[u+4,v],[u,v+8])
    box(u-1,v-2,2,5,red)
  }
  function windowAt(x,y,w=6,h=10,lit=true) {
    box(x-1,y-1,w+2,h+3,ink);box(x,y,w,h,lit?fire:deep)
    if(lit)box(x+1,y+2,w-2,h-3,flame)
    box(x+w/2,y,1,h,log);box(x,y+h*.42,w,1,log)
    box(x-2,y+h,w+4,1,edge)
  }
  function roof(x,y,w,h,color=0) {
    const ramp=[colors('301f32 582a35 8b3c33 bc5737 eb8547'),
      colors('151d2f 243044 394559 52647a 7391a0'),colors('392435 754037 a85b3e c78848 e9af58')][color]
    poly(ramp[0],[x-4,y+4],[x+w*.22,y-h-1],[x+w*.79,y-h-1],[x+w+5,y+4])
    for(let i=0;i<h;i+=4) {
      let l=M(w*.22*(h-i)/h)
      box(x+l-1,y-h+i,w-2*l+4,3,ramp[2])
      for(let j=x+l;j<x+w-l;j+=6){
        box(j,y-h+i,4,1,rnd(0,1)?ramp[3]:ramp[4])
        box(j+4,y-h+i,1,3,ramp[1])
      }
    }
    box(x+w*.21,y-h-1,w*.6,2,cold?snow:ramp[4])
    box(x-4,y,w+9,3,log);box(x-4,y,w+9,1,cold?snow:ramp[3])
    line(x-3,y,x+w*.22,y-h,cold?snow:ramp[4])
  }
  function house(x,y,w,h,c=0) {
    let z=y-h
    masonry(x,y-13,w,13)
    box(x,z,w,h-12,beam);box(x+2,z+1,w-5,h-16,c===1?wall:edge)
    box(x+w-8,z,8,h-9,log)
    for(let i=3;i<w-5;i+=15) {
      post(x+i-2,y-12,h-12,4)
      if(i+13<w&&h>25)windowAt(x+i+4,z+6,6,9,rnd(0,2)>0)
    }
    if(h>38){
      box(x,z+21,w,4,log);box(x,z+21,w,1,bark)
      for(let i=x+5;i<x+w-17;i+=15)brace(i,y-16,i+10,z+24,3)
    }
    box(x+w*.42,y-18,12,18,ink);box(x+w*.42+2,y-16,7,16,log)
    masonry(x+w-14,z-20,7,22,1);box(x+w-15,z-21,9,2,edge)
    roof(x,z,w,Math.max(12,4*M(w*.077)),c)
  }
  function tower(x,y,w,h,spire=false) {
    const z=y-h
    masonry(x,z,w,h);masonry(x+w*.68,z,w*.32,h,1)
    for(let i=8;i<h-7;i+=16){
      box(x+6,z+i,3,8,ink);box(x+7,z+i+2,1,4,i===8?fire:bark)
      box(x+w-8,z+i,3,8,ink)
    }
    box(x-3,z,w+6,5,dark);box(x-3,z,w+6,2,cold?snow:edge)
    for(let i=0;i<w;i+=9){box(x+i-2,z-7,7,8,rock);box(x+i-2,z-7,7,2,cold?snow:cap)}
    if(spire) {
      post(x+w/2-1,z,31,3)
      poly(ink,[x-6,z-5],[x+w/2,z-29],[x+w+6,z-5])
      poly(rock,[x-4,z-6],[x+w/2,z-28],[x+w/3,z-6])
      line(x-6,z-5,x+w/2,z-29,cold?snow:edge)
      box(x-5,z-6,w+11,2,cold?snow:edge)
    }
  }


  function arch(x,y,w,h,open=false){
    const r=w/2,cy=y-h
    if(!open){box(x-r,cy,w,h,ink);disk(x,cy,r,ink)}
    for(let j=0;j<15;j++){
      const a=j*pi/15,b=a+pi/15,d=j===7?10:7
      const pt=(a,r)=>[x+r*C(a),cy-r*S(a)]
      poly(stone[j%2?3:2],pt(a,r),pt(a,r+d),pt(b,r+d),pt(b,r))
      line(...pt(a,r+d),...pt(b,r+d),cold?snow:cap)
      line(...pt(a,r),...pt(a,r+d),deep)
    }
    for(let a of [x-r-7,x+r])masonry(a,cy,8,h)
  }
  function keep(x,w,h,towers=true) {
    masonry(x,98-h,w,h);box(x,98-h,w,3,cap)
    for(let i=x;i<x+w;i+=13){masonry(i,91-h,8,7);box(i,91-h,8,1,cold?snow:cap)}
    if(towers){tower(x-9,98,34,h+20);tower(x+w-26,98,34,h+20)}
    arch(x+w/2,98,36,h-29)
    for(let u=x+w/2-15;u<x+w/2+16;u+=5) {
      const b=98-h+25-M(Math.sqrt(18*18-(u-x-w/2)**2))
      box(u,b,2,16,beam);line(u,b,u,b+17,edge)
    }
    banner(x+12,99-h,13,h*.53);banner(x+w-24,99-h,13,h*.53)
    if(towers)flag(x+3,54-h)
  }
  function arcbridge(y,w,h,count) {
    for(let i=0;i<count;i++)arch(4+w/2+(w+16)*i,y+h,w,h-w/2-6,true)
    box(0,y-7,320,7,dark);masonry(0,y-10,320,8)
    for(let x=0;x<320;x+=21)masonry(x,y-16,7,11)
    box(0,y-16,320,2,edge)
  }
  function wheel(x,y,r,n=11){
    for(let j=r+2;j>=r-2;j--){
      const col=[ink,bark,wood,beam,log][j-r+2]
      for(let i=0;i<48;i++) {
        let a=i*pi/24,b=(i+1)*pi/24
        line(x+j*C(a),y+j*S(a),x+j*C(b),y+j*S(b),col)
      }
    }
    for(let j=0;j<n;j++){
      let a=j*2*pi/n
      brace(x,y,x+r*C(a),y+r*S(a),r>17?3:1)
      if(r>17)box(x+r*C(a)-2,y+r*S(a)-1,5,3,j>n/2?honey:bark)
    }
    disk(x,y,r/5,ink);disk(x,y,r/7,wood);disk(x,y,r/10,log)
  }
  function hay(x,y,w,h) {
    const ramps=colors('724126 9f5626 c17e2d e7a939 f6cb56 fce587')
    oval(x,y,w,h,ramps[0])
    for(let i=0;i<5;i++){
      let j=i*.125
      oval(x-w*j*.32,y-h*(j+.05),w*(1-j),h*(.94-j),ramps[i])
    }
    for(let j=0;j<w*2;j++){
      const d=rnd(-w+2,w-2),a=Math.sqrt(1-(d/w)**2),v=rnd(-M(h*a),M(h*a*.67))
      line(x+d,y+v,x+d+M(d*.13)-1,y+v+rnd(2,5),ramps[Math.min(5,Math.max(0,M(2-v*3/h)+rnd(-1,1)))])
    }
  }
  function cart(x,y) {
    oval(x,y,44,4,dark)
    wheel(x-23,y-10,10,8)
    hay(x+4,y-30,34,20);hay(x+14,y-44,21,14);hay(x-13,y-39,16,10)
    for(let u of [-16,14]){
      line(x+u-3,y-49,x+u,y-20,beam);line(x+u-2,y-50,x+u+1,y-20,honey)
    }
    brace(x-32,y-16,x-66,y-3,4)
    for(let i=0;i<4;i++){
      box(x-35-i,y-15-i*4,70+i*2,4,log)
      box(x-34-i,y-15-i*4,66+i*2,3,i%2?bark:beam)
      box(x-34-i,y-15-i*4,66+i*2,1,wood)
    }
    for(let i=-34;i<38;i+=21)post(x+i,y-14,21,5)
    wheel(x+5,y-13,14,10);pixel(x+5,y-13,honey)
  }
  function smoke(x,y,r) {
    for(let j=0;j<9;j++){
      const k=r+M(j/2),u=x+M(j*j*.7),v=y-M(j*r*.9)
      oval(u,v,k+3,k,mix(shade,cloud,.2+.07*j))
      oval(u+3,v-2,k-1,k-2,mix(shade,cloud,.3+.07*j))
    }
  }
  function apple(x,y,h){
    const leaves=colors('222735 384138 5f5931 8d7234 c68a32 eaaa42')
    post(x,y,h,9)
    for(let i=-1;i<=1;i++){
      const X=x+i*18,Y=y-h+(i?7:0)
      brace(x+3,y-12,X,Y,5)
      for(let j=0;j<10;j++){
        const u=X+rnd(-13,11),v=Y+rnd(-8,7)
        oval(u,v,12,10,leaves[0]);oval(u,v-4,12,9,leaves[rnd(1,2)])
        oval(u-2,v-9,9,5,leaves[rnd(2,3)]);box(u-6,v-14,8,2,leaves[4])
        disk(u+1,v,2,red);box(u,v-1,2,2,scarlet)
      }
    }
  }
  function boat(x,y,w,h,left) {
    let d=left?-1:1
    post(x-1,y-1,h,3)
    const pt=(a,b)=>[x+d*a*w,y-b*h]
    poly(beam,pt(-.58,.18),pt(.57,.18),pt(.4,0),pt(-.35,0))
    line(...pt(-.58,.18),...pt(.57,.18),honey)
    poly(edge,pt(.03,.91),pt(.4,.28),pt(.02,.23))
    poly(cap,pt(.05,.89),pt(.29,.36),pt(.04,.3))
    poly(light,pt(-.04,.8),pt(-.38,.25),pt(-.04,.33))
    line(...pt(-.58,.18),...pt(0,.94),log)
    line(...pt(.58,.18),...pt(0,.94),log)
    box(x-w*.36,y+2,w*.7,1,low)
  }
  function rope(x,y,u,v,d) {
    let a=x,b=y
    for(let j=1;j<=12;j++) {
      let l=j/12,xx=x+(u-x)*l,yy=y+(v-y)*l+S(pi*l)*d
      line(a,b,xx,yy,log);a=xx;b=yy
    }
  }
  function crate(x,y,w=16) {
    box(x,y-w,w,w,ink);box(x+1,y-w+1,w-2,w-2,beam)
    for(let j=2;j<w-2;j+=4)box(x+j,y-w+1,2,w-1,bark)
    box(x,y-w,w,2,wood);brace(x+1,y-3,x+w-2,y-w+1,3)
    box(x,y-2,w,2,log)
  }
  function stall(x,y,w,c) {
    for(let i of [x+3,x+w-9])post(i,y,49)
    box(x,y-16,w,16,log);box(x-3,y-16,w+6,3,wood)
    for(let j=0;j<w;j+=5){disk(x+j,y-20,3,j%3===0?cloth:wood);disk(x+j,y-21,2,j%3===0?scarlet:honey)}
    for(let i=0;i<8;i++) {
      const u=x+w*i/8,v=u+w/8
      const col=i%2?cap:c
      poly(col,[u+7, y-55],[v+7,y-55],[v,y-38],[u,y-38])
      box(u,y-38,w/8,6,i%2?edge:red);line(u,y-38,v,y-38,i%2?light:scarlet)
      poly(i%2?edge:red,[u,y-33],[v,y-33],[(u+v)/2,y-29])
    }
  }
  function watch(x,y,h) {
    for(let u of [x,x+34])post(u,y,h,8)
    brace(x+5,y-7,x+37,y-h+12,4);brace(x+37,y-7,x+4,y-h+12,4)
    house(x-4,y-h+19,49,30,1)
    box(x-10,y-h+9,63,5,log);box(x-10,y-h+9,63,1,honey)
    banner(x+22,y-h+9,13,23)
    flag(x+18,y-h-40,18)
  }
  function falls(x,y,w) {
    for(let side of [-1,1]){
      let d=x+side*(w/2-2)
      for(let j=0;j<5;j++){
        const v=y+rnd(-12,6),u=d+side*(13*j+8)
        poly(j%2?pine:ridge,[u-15,86],[u-10,v+8],[u,v],[u+10,v+3],[u+16,86])
        fir(u,v+5,rnd(12,29),dark,pine)
      }
    }
    for(let i=0;i<w;i++) {
      const u=x-w/2+i
      let c=i%5===1?snow:i%3===1?low:peak
      box(u,y+rnd(0,4),1,85-y,c)
      box(u,rnd(y+3,75),1,rnd(3,13),snow)
    }
    for(let i=0;i<14;i++)oval(x+rnd(-w,w),rnd(78,86),rnd(5,16),rnd(1,3),i%2?snow:low)
  }
  function steps(x,y,w,count){
    for(let i=0;i<count;i++){
      let u=x-i*4,v=y+i*5
      box(u,v,w+i*8,5,deep);box(u,v,w+i*8,2,edge);box(u,v+2,w+i*8,1,wall)
      for(let j=rnd(3,17);j<w+i*8;j+=28)box(u+j,v,1,2,rock)
    }
  }
  function barrel(x,y,s=1) {
    const u=(dx,dy)=>[x+dx*s,y+dy*s]
    oval(x,y,12*s,3*s,ink)
    poly(log,u(-8,-24),u(8,-24),u(11,-12),u(8,0),u(-8,0),u(-11,-12))
    for(let i=-7;i<7;i+=3){
      const col=i<2?bark:beam
      for(let j=0;j<2;j++){
        line(...u(i+j,-23),...u(i*1.22+j,-12),col)
        line(...u(i*1.22+j,-12),...u(i+j,-2),col)
      }
    }
    oval(x,y-23*s,8*s,2*s,wood);oval(x,y-23*s,6*s,s,log)
    for(let v of [-19,-8]){box(...u(-10,v),21*s,3*s,ink);box(...u(-9,v),13*s,1,rock)}
  }
  function sheaf(x,y,h){
    for(let i=0;i<7;i++){
      let u=x+rnd(-5,5),v=y-rnd(4,h)
      line(x,y,u,v,bark);line(u,v,u-1,v-4,honey)
    }
  }
  function fieldedge() {
    box(0,83,320,14,'#79503b')
    for(let i=0;i<155;i++){
      const x=rnd(0,319),y=rnd(84,98)
      box(x,y,rnd(3,12),1,i%3?bark:wood)
      if(x<121||x>184)sheaf(x,y,rnd(4,12))
    }
  }
  if([0,1,5,9,14].includes(id))fieldedge()
  switch(id) {
    case 0:
      tower(96,79,19,23,true);tower(184,77,17,19,true)
      for(let x of [7,32,56,268,292,308])fir(x,96,rnd(48,91),dark,ridge)
      fence(0,91,96);fence(230,88,90)
      post(71,96,58,6)
      for(let j=0;j<3;j++){
        let x=73,y=44+j*11,d=j===1?-1:1
        poly(log,[x-d*8,y],[x+d*24,y],[x+d*29,y+4],[x+d*24,y+8],[x-d*8,y+8])
        poly(bark,[x-d*7,y+1],[x+d*22,y+1],[x+d*27,y+4],[x+d*22,y+7],[x-d*7,y+7])
        line(x-d*8,y,x+d*24,y,honey);pixel(x,y+3,cap)
        line(x+d*8,y+3,x+d*18,y+3,beam)
      }
      for(let x=188;x<273;x+=11)fir(x,89,rnd(22,35),pine,rock)
      fence(214,94,94);wheel(248,86,10,8)
      break
    case 1:
      fence(90,92,245,21)
      smoke(39,37,8);house(6,94,87,49,0)
      for(let i=0;i<5;i++)flamepit(27+i*10,44-i*2,1.3)
      hay(224,84,28,13);hay(265,76,27,21);hay(287,88,32,12)
      break
    case 2:
      boat(244,85,75,64,false);boat(98,76,31,27,true)
      for(let x of [2,19,76,293])post(x,97,rnd(18,28),7)
      rope(22,74,79,77,9);rope(271,82,296,70,7)
      break
    case 3:
      boat(84,82,84,59,true);boat(187,73,50,37,true)
      post(256,97,86,11);brace(217,22,307,13,7);brace(221,26,258,64,6)
      box(224,24,1,40,ink);box(232,24,1,40,ink);crate(219,71,18);crate(279,98,22)
      break
    case 4:
      masonry(0,44,320,52);tower(14,98,42,73,true);tower(237,98,42,75)
      for(let x of [88,152,211]){
        arch(x,94,36,19)
        for(let u=x-15;u<x+18;u+=6)post(u,93,30,3)
        box(x-17,85,35,9,water)
        for(let j=0;j<7;j++)box(x+rnd(-15,8),rnd(85,93),8,1,low)
      }
      break
    case 5:
      fence(0,92,126,21,true);fence(212,91,108,19,true)
      smoke(33,27,6);watch(23,95,55)
      post(92,96,41,8);brace(95,63,142,26,5)
      for(let j=0;j<5;j++)for(let v=0;v<4;v++)
        line(99+j*9,60-j*7+v,104+j*9,56-j*7+v,v?cloth:straw)
      rope(61,43,94,55,9);post(200,95,31,5)
      for(let i=0;i<3;i++) {
        const x=139+i*15,y=87
        brace(x-5,y,x+5,y-10,3);brace(x-5,y-10,x+5,y,2)
      }
      cart(263,96);brazier(83,97);barrel(47,95,.87);crate(14,95,18)
      rope(163,86,201,70,5)
      break
    case 6:
      arcbridge(64,47,29,5);house(3,66,58,29,0);house(54,66,43,23,1)
      tower(259,94,37,56,true);banner(267,43,15,28);steps(270,71,55,6)
      break
    case 7:
      masonry(0,53,320,45);keep(75,164,49)
      flag(248,11,20,-1);brazier(57,96);brazier(264,96)
      break
    case 8:
      for(let x of [12,27,211,279,298])fir(x,95,rnd(32,80),dark,ridge)
      masonry(40,35,87,63);poly(wall,[40,35],[80,6],[105,25],[96,25],[117,36])
      line(40,35,80,6,cap);tower(20,95,27,60)
      disk(80,37,14,dark);disk(80,37,12,cap);disk(80,37,10,'#75486c')
      for(let j=0;j<8;j++)line(80,37,80+10*C(j*pi/4),37+10*S(j*pi/4),fire)
      disk(80,37,4,flame);arch(80,98,23,26)
      masonry(224,77,96,27);tower(261,98,26,37)
      break
    case 9:
      poly(ridge,[0,43],[314,88],[320,100],[0,99])
      fence(0,97,320)
      for(let x of [16,77,107,229,282,311])apple(x,91,x<30||x>280?60:37)
      break
    case 10:
      masonry(0,68,320,30);apple(42,89,56);apple(281,93,60)
      keep(150,91,48,false);apple(101,94,32)
      break
    case 11:
      fence(0,94,320,28,true);watch(217,98,56);watch(44,95,40)
      rope(39,64,213,56,11);crate(20,98,27)
      break
    case 12:
      house(192,90,97,49,0);house(261,95,55,33,1);wheel(198,65,31,14)
      box(0,68,162,9,log);box(0,66,165,4,wood)
      for(let x=24;x<150;x+=38)post(x,94,24)
      break
    case 13:
      house(11,76,55,39,1);house(67,77,58,29,0);house(93,84,57,30,2)
      house(207,82,62,44,0);house(261,95,57,62,1)
      masonry(0,74,105,23);steps(113,65,84,7)
      break
    case 14:
      fence(0,91,320);tower(67,98,34,61,true)
      for(let i=0;i<4;i++){
        let a=.43+pi*i/2,d=i===3?14:45
        const pt=(u,v)=>[83+u*C(a)-v*S(a),43+u*S(a)+v*C(a)]
        poly(cap,pt(10,1),pt(d,1),pt(d,12),pt(12,7))
        brace(...pt(0,0),...pt(d+3,0),3)
        for(let k=12;k<d;k+=8)line(...pt(k,0),...pt(k,7),bark)
      }
      disk(83,43,6,log);disk(83,43,3,wood);hay(228,88,31,18)
      break
    case 15:
      house(18,82,55,36,1);house(241,79,54,41)
      stall(32,96,72,cloth);stall(211,91,72,pine);crate(286,97,16)
      break
    case 16:
      smoke(217,41,8);masonry(214,18,29,78)
      house(183,98,107,37,1);arch(225,98,35,13)
      for(let i=0;i<3;i++)flamepit(214+i*10,96,1.45)
      for(let j=0;j<5;j++)brace(180+j*5,64,194+j*8,32+j,4)
      fence(0,98,122,22,true);crate(35,98,24);wheel(76,81,13,7)
      break
    case 17:
      masonry(0,73,320,24);steps(114,42,95,12)
      for(let x of [76,232]){tower(x,85,22,50);banner(x+4,36,14,29);brazier(x+9,94)}
      break
    case 18:
      for(let i=0;i<5;i++)house(2+i*65,95,58,rnd(25,45),i%3)
      for(let x of [17,41,61,222,247,281])crate(x,96,23)
      crate(29,73,22);crate(238,74,20)
      break
    case 19:
      masonry(0,51,320,48);tower(13,96,42,66,true);house(212,96,74,40,1)
      for(let x of [74,86,98,110,122]){
        post(x,92,48,3);poly(cap,[x-2,46],[x+1,34],[x+4,46])
      }
      for(let x of [72,94,116]){disk(x,78,12,ink);disk(x,78,11,cap);disk(x,78,9,red);disk(x,78,3,honey)}
      banner(26,38,15,29);banner(181,53,15,28)
      break
    case 20:
      tower(38,91,23,53,true);tower(242,89,22,56,true)
      steps(0,83,320,4)
      for(let k=0;k<3;k++){
        const y=85-k*20,w=63-21*k
        box(111,y-19,12,20,wall);oval(117,y,w,9,dark);oval(117,y-5,w,8,edge);oval(117,y-6,w-4,5,water)
        for(let x of [117-w+6,120+w-11])box(x,y-5,4,17,snow)
      }
      break
    case 21:
      tower(204,96,55,46);masonry(207,21,9,33);masonry(246,11,11,43)
      brace(204,16,257,12,5);rope(151,67,211,34,22)
      post(229,35,19,3);oval(231,33,10,9,honey)
      poly(honey,[221,31],[241,31],[245,43],[217,43]);box(219,40,22,3,beam);disk(231,46,3,wood)
      fir(24,99,73,pine,ridge);house(67,93,45,30,1)
      break
    case 22:
      arcbridge(39,59,52,5);tower(22,74,25,54);tower(281,75,25,55)
      flag(306,5,17,-1);fir(16,102,60,dark,ridge);fir(303,95,61,dark,ridge)
      break
    case 23:
      falls(76,26,54);falls(223,41,31)
      for(let x of [0,13,27,279,306,318])fir(x,101,rnd(48,80),dark,ridge)
      break
    case 24:
      for(let x=0;x<320;x+=11)fir(x,92,rnd(21,51),dark,peak)
      masonry(0,68,320,32);box(0,66,320,4,snow)
      keep(79,151,50)
      for(let x of [61,246]){
        tower(x,98,33,68,true);banner(x+9,34,15,34)
        brazier(x+17,94)
      }
      for(let x of [7,21,300,319])fir(x,100,74,dark,snow)
      for(let x of [29,118,182,286]) {
        for(let j=0;j<6;j++){
          const a=x+j*3,y=x===118||x===182?50:69
          poly(j%2?snow:peak,[a,y],[a+3,y],[a+1,y+rnd(4,12)])
        }
      }
      steps(136,90,36,3)
      break
  }


  p.layer('ground')
  const planks=[2,3,6,12,22].includes(id),field=[0,1,5,9,14,23].includes(id)
  const road=cold?colors('849eb4 64809f 476386 3b506f 283956 1e2c4a'):
    field?colors('916044 805038 644038 523337 3b2b34 272130'):
    planks?colors('775045 624138 573637 422c32 332534 201c29'):
    [mix(wall,cap,.15),wall,mix(rock,wall,.45),rock,deep,dark]
  grad(97,180,road[0],road[4],12)
  if(field) {
    const grass=id===23?colors('263842 354b44 537456 8fa65e'):
      colors('372738 543630 76502b b17b34')
    const path=id===0?[[58,95],[97,95],[159,114],[211,94],[251,94],[188,125],[223,180],[83,180],[126,124]]:null
    if(path){
      poly(grass[2],[0,93],[85,93],[142,121],[89,180],[0,180])
      poly(grass[2],[320,93],[222,93],[171,121],[248,180],[320,180])
      poly(grass[2],[96,96],[215,96],[158,112])
      poly(road[0],...path)
      poly(road[1],[127,128],[183,128],[223,179],[86,179])
    }else{
      poly(grass[2],[0,93],[83,93],[0,154]);poly(grass[2],[320,91],[226,91],[320,161])
      for(let side of [-1,1]){
        const x=150+side*19,d=side*21
        poly(road[2],[x,97],[x+4,97],[x+d+29,179],[x+d+20,179])
        line(x,101,x+d+18,174,road[0])
      }
    }
    for(let i=0;i<145;i++) {
      const x=rnd(0,317),y=rnd(96,174),j=Math.floor((y-95)/22)
      if(x<80-y+82||x>145+y)box(x,y,rnd(3,13),2,grass[rnd(0,2)])
      else box(x,y,rnd(2,9),rnd(1,2),road[rnd(j,j+1)])
    }
    // Low raking light along both verges; broken edges cut into the road.
    for(let j=0;j<44;j++){
      const y=97+j
      for(let dir of [-1,1]){
        const x=id===0?M(157+dir*(j<26?98-j*2.65:32+(j-26)*.74)):
          M(155+dir*(72+1.27*j))
        const u=x+rnd(-8,8)
        box(u,y,rnd(3,13),1,j%3===1?grass[1]:grass[3])
        if(j%2===0)box(u+dir*12,y+1,7,1,grass[0])
      }
    }
    for(let i=0;i<80;i++){
      const y=rnd(100,150),x=rnd(73,236)
      const tone=y<122?1:2,w=rnd(2,6)
      box(x,y,w,1,road[tone]);box(x-2,y+1,w+1,1,road[tone+1])
      if(i%4===0)box(x+1,y,w-1,1,wood)
    }
    for(let i=0;i<58;i++) {
      const x=rnd(0,34),y=rnd(92,129),u=rnd(0,1)?x:320-x
      for(let j=0;j<4;j++)line(u,y,u+rnd(-4,4),y-rnd(3,12),grass[j])
    }
    if(id===5||id===1)for(let i=0;i<32;i++){
      const x=rnd(205,311),y=rnd(96,123)
      line(x,y,x+rnd(2,8),y+rnd(-2,2),rnd(0,2)?honey:wood)
    }
  } else {
    let y=97,row=0
    const vanishing=113+id*17%93
    while(y<180){
      const height=planks?5+row:4+row, width=planks?66+row*10:20+id%7+row*5
      for(let i=-10;i<=10;i++){
        const x=vanishing+(i+(row%2?.48:0))*width
        if(x>319||x+width<0)continue
        const h=(x-vanishing)*height/(y-36)
        const k=Math.min(4,M((y-97)/21)),lit=rnd(0,5)>3
        const col=lit?road[k+1]:road[k]
        poly(col,[x,y],[x+width,y],[x+width+h+2,y+height],[x+h,y+height])
        line(x,y,x+h,y+height,road[Math.min(5,k+2)])
        box(x,y,width,1,road[Math.min(5,k+2)])
        box(x+2,y+1,width-rnd(4,9),1,mix(col,cap,planks?.22:.16))
        box(x+rnd(4,12),y+height-2,rnd(5,width/2|0),1,road[k+1])
        if(planks){pixel(x+4,y+2,ink);box(x+15,y+height*.5,rnd(17,32),1,road[k+1])}
      }
      y+=height;row++
    }
    for(let i=0;i<35;i++){
      const y=rnd(103,139),x=rnd(0,314)
      box(x,y,rnd(2,9),1,road[y<125?2:3])
      if(id%3===1)box(x+1,y-1,2,1,stone[3])
    }
  }
  if(cold) {
    for(let i=0;i<32;i++){
      const x=rnd(0,319), y=rnd(95,102)
      oval(x,y,rnd(5,23),rnd(1,3),i%3===1?peak:snow)
    }
    for(let i=0;i<14;i++) {
      const x=rnd(0,319), y=rnd(111,139)
      box(x,y,8,1,peak)
    }
  }
  for(let j=0;j<2;j++){
    const x=j?320:0,k=j?-1:1
    const wide=52+((id+3)*(j+1)*21)%78
    poly(road[4],[x,115],[x+k*25,123],[x+k*24,128],[x+k*52,133],
      [x+k*44,138],[x+k*wide,142],[x+k*wide*.84,151],[x+k*(wide+45),179],[x,179])
    poly(road[5],[x,129],[x+k*35,139],[x+k*25,145],[x+k*70,154],[x+k*84,179],[x,179])
    for(let i=0;i<17;i++) {
      const u=rnd(2,49),v=rnd(129,158)+M(.36*u),z=x+k*u
      if(field) {
        line(z,v,z+rnd(-6,6),v-rnd(6,18),i%2?ink:road[5])
        line(z,v,z-7,v-rnd(4,11),beam)
      } else {
        oval(z,v,8,3,road[5]);box(z-4,v-4,9,2,road[3])
      }
    }
  }
  if([0,5,9,14].includes(id)){
    for(let x of [12,34,286,302])sheaf(x,124,rnd(12,19))
    for(let x of [9,289]) {
      const d=x<150?1:-1
      for(let i=0;i<18;i++)box(x+rnd(-7,17),rnd(130,149),rnd(3,8),2,road[5])
      brace(x+10,125,x+60*d,151,6)
      brace(x,113,x+46*d,136,7)
      post(x+5,141,39,8)
    }
  }
  if([3,6,15,16,18,19].includes(id)){
    crate(id%2?290:1,127,27)
    barrel(id%2?16:301,132,1.2)
  }
  if(id===24||id===23){
    for(let d of [-1,1]){
      for(let j=0;j<6;j++){
        const x=160+d*(156-j*9),y=128+j*4
        poly(dark,[x-14,y+4],[x-7,y-13],[x+4,y-18],[x+13,y],[x+12,y+4])
        poly(rock,[x-6,y-12],[x+4,y-17],[x+8,y-5],[x,y])
        if(cold)poly(snow,[x-7,y-12],[x+4,y-18],[x+7,y-12],[x+2,y-14])
      }
    }
  }
  if(planks){
    for(let x of [1,307]){
      post(x,151,41,12);box(x-1,116,14,7,log)
      for(let j=0;j<3;j++)box(x-1,116+j*2,14,1,bark)
    }
  }
  if(id===0||id===5||id===24) {
    for(let i=0;i<2;i++){
      let x=i?315:1
      post(x,129,50,7)
      box(x-2,80,11,6,ink);flamepit(x+4,82,.62)
      if(id===5)rope(x,91,i?335:-15,123,9)
    }
  }
}
