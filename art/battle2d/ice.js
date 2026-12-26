function ice(p, id) {
  p.layer('sky');
  // Dawn, apricot dusk, polar blue, mauve, aurora, snow squall, cavern.
  const mode = [0,0,1,5,2,0,1,5,3,4,0,5,6,0,2,1,3,0,1,2,4,1,3,0,6][id];
  const [zen, mid, haze, edge, lit, ice, shade, deep, dark, ink, glow] = [
    '355c88 739fc0 f4d6b3 fff4ce c8e2ee 86b4d4 52789d 345373 243653 141f35 f2b867',
    '413d65 986670 ffc684 fff1be ffd5b0 b98f96 7a637f 534969 342e4e 181e35 ffaa52',
    '0d1d3e 1f4f80 69b8cc c4f8f1 8ac7e0 5399c9 386798 23446e 162b4f 0b142b f4a759',
    '261b42 64355c c0656b ffca8c d7a5b7 98769b 615581 42365e 281f42 140f29 f59545',
    '071a35 164564 51a39d bdfddd 77dbda 4496ae 326680 22426a 12294a 091529 ecaa6a',
    '38516e 7895a7 b4c9d4 f0f1ea c3dce7 8dabc1 5a7996 405776 253550 111d34 ffb364',
    '090f28 193659 397a90 cefff1 78e9ec 3fa7c5 296486 1c3d61 142340 090f24 fbb268'
  ][mode].split(' ').map(s => '#' + s);
  const f = Math.floor, R = (a,b) => p.rand(a,b);
  const dot = (x,y,c) => p.pixel(f(x),f(y),c);
  const box = (x,y,w,h,c) => { if (w>0 && h>0) p.rect(f(x),f(y),Math.ceil(w),Math.ceil(h),c); };
  const L = (x,y,u,v,c) => p.line(f(x),f(y),f(u),f(v),c);
  const O = (x,y,r,c) => p.circle(f(x),f(y),f(r),c);
  const P = (c,...v) => {
    const a = [];
    for(let i=0;i<v.length;i+=2) a.push([f(v[i]),f(v[i+1])]);
    p.poly(a,c);
  };
  const mix = (a,b,t) => {
    let s = '#';
    for (const i of [1,3,5]) s += Math.round(parseInt(a.slice(i,i+2),16)*(1-t) +
        parseInt(b.slice(i,i+2),16)*t).toString(16).padStart(2,'0');
    return s;
  };
  const bark = mix(dark,'#925742',.42), wood = mix(shade,'#be7750',.47);
  const red = mode===6 ? '#544471' : '#923947', trim = '#ecae61';
  const flag = (x,y,w,h,side=1) => {
    L(x,y-3,x,y+h+3,ink); dot(x,y-4,trim);
    P(ink,x,y+1,x+w*side,y-2,x+(w-5)*side,y+4,x+w*side,y+h-3,x,y+h);
    P(red,x,y,x+w*side,y-3,x+(w-6)*side,y+3,x+(w-1)*side,y+h-5,x,y+h-1);
    L(x,y+1,x+(w-3)*side,y-2,'#cd6654');
    L(x+2*side,y+h-3,x+(w-6)*side,y+h-6,glow);
  };
  function glint(x,y,c) {
    L(x,y-2,x,y+2,c); L(x-1,y,x+1,y,c); dot(x,y,edge);
  }
  function lantern(x,y) {
    box(x-3,y-4,7,9,ink); box(x-2,y-3,5,6,'#a54c2e');
    box(x-1,y-3,3,5,glow); box(x,y-2,1,3,'#fff3ad');
    L(x-4,y-4,x+4,y-4,wood); L(x-3,y-5,x+2,y-5,lit);
    dot(x,y+4,trim);
  }
  function pine(x,y,h,c,cap) {
    box(x-1,y-h,2,h,c);
    for(let i=1;i<=4;i++) {
      const b=y-h+f(h*i*.215), a=b-f(h*.36), w=Math.max(2,f(i*h*.052));
      P(c,x,a,x+w-1,b-3,x+w,b,x+1,b-2,x-1,b,x-w-1,b+1,x-w+1,b-2);
      if(cap) {
        const r=mix(c,cap,.57);
        P(r,x,a+1,x-w-1,b-1,x-3,b-3,x,b-6,x+w,b-2,x+w-1,b-5);
        L(x,a+2,x-w,b-2,cap);
        L(x-w,b-2,x-1,b-4,cap);
        L(x-1,a+4,x+f(w*.45),b-6,r);
        dot(x+1,b-5,cap);
      }
    }
  }
  function hut(x,y) {
    box(x-9,y-9,19,10,deep);box(x-8,y-8,14,9,dark);
    box(x-6,y-6,3,3,glow);box(x-2,y-6,3,3,glow);box(x+3,y-7,3,8,bark);
    box(x+5,y-18,3,9,deep);
    P(deep,x-13,y-9,x-1,y-17,x+12,y-9);
    P(ice,x-12,y-10,x-1,y-18,x+13,y-10,x+4,y-12,x,y-14,x-7,y-10);
    L(x-13,y-10,x-1,y-18,lit);
    box(x-9,y-1,4,1,ice);
  }
  function ridge(x,y,w,base,far) {
    const h=base-y, a=far?mix(haze,mid,.5):mix(ice,shade,.52), b=far?mix(haze,shade,.50):shade;
    const c=far?mix(haze,lit,.46):lit, d=far?mix(haze,ice,.54):ice;
    const s=x+f(w*.35);
    P(a,x-w,base,x-w*.76,y+h*.59,x-w*.56,y+h*.55,x-w*.3,y+h*.29,
      x-w*.2,y+h*.28,x,y,x+w*.17,y+h*.22,s,y+h*.27,x+w*.58,y+h*.63,x+w*.78,y+h*.68,x+w,base);
    P(b,x,y,x+w*.17,y+h*.22,s,y+h*.27,x+w*.58,y+h*.63,x+w*.78,y+h*.68,
      x+w,base,x+w*.25,base,x+w*.07,y+h*.4);
    P(c,x,y,x-w*.2,y+h*.28,x-w*.3,y+h*.29,x-w*.56,y+h*.55,x-w*.31,y+h*.43,
      x-w*.37,y+h*.6,x-w*.1,y+h*.26,x-w*.16,y+h*.47,x,y+h*.21,x+w*.1,y+h*.37);
    P(d,x,y,x+w*.17,y+h*.22,s,y+h*.27,s+6,y+h*.44,x+w*.11,y+h*.29,x+w*.08,y+h*.32);
    P(d,x+w*.44,y+h*.53,x+w*.61,y+h*.65,x+w*.8,y+h*.72,x+w*.57,y+h*.68,x+w*.66,y+h*.8);
    for(let i=0;i<5;i++) {
      let q=R(1,7)/10, u=x-f(q*w), v=y+f(q*h)+R(1,6);
      L(u,v,u-4,v+4,d); L(u-3,v+3,u-7,v+5,c);
    }
  }
  function cliff(x,y,w,dir,far=false) {
    const a=far?shade:dark, b=far?deep:ink, c=far?ice:deep, X=u=>x+u*dir;
    P(b,x,y-9,X(w*.45),y-4,X(w*.7),y,X(w),y+3,X(w),y+17,X(w-6),y+27,
      X(w-4),y+43,X(w+12),111,x,111);
    for(let i=0;i<w-5;) {
      const q=R(6,14), t=y+f(i*10/w)-8, z=t+R(29,77);
      P(a,X(i),t,X(i+q),t+4,X(i+q-1),z-10,X(i+2),z,X(i),z+8);
      P(c,X(i+q-5),t+5,X(i+q),t+4,X(i+q-1),t+R(14,25),X(i+q-4),t+32);
      L(X(i+1),t+11,X(i+q-6),t+8,b); L(X(i+4),t+17,X(i+q-5),t+15,b);
      i+=q;
    }
    P(ice,x,y-11,X(w*.4),y-8,X(w*.7),y-3,X(w+1),y,X(w+1),y+5,
      X(w*.8),y+4,X(w*.65),y+8,X(w*.27),y+1,x,y+2);
    P(lit,x,y-11,X(w*.4),y-8,X(w*.7),y-3,X(w+1),y,X(w-3),y+2,X(w*.6),y-1,X(w*.3),y-4,x,y-5);
    for(let i=0;i<6;i++){
      const q=R(3,w-3),t=y-4+f(q*8/w);
      P(ice,X(q),t,X(q+3),t+1,X(q),t+R(5,16));
    }
  }
  function crystal(x,y,h,w,tilt=0) {
    const a=x+tilt,b=y-h, m=b+f(h*.23);
    P(dark,x-w,y,a-w,m,a,b-2,a+w+1,m+2,x+w+1,y);
    P(shade,x-w,y,a-w,m,a,b,a+w,m+1,x+w,y);
    P(ice,x-w,y,a-w,m,a,b,a-1,m+3,x-1,y-2);
    P(lit,a-w,m,a,b,a+w,m+1,a-1,m+4);
    L(a,b,a-w,m,edge); L(a-1,m+4,x-2,y-5,lit);
    L(a+w,m+2,x+w,y-4,deep);
    if(h>24) {
      const u=(x+a)/2, v=(b+y)/2;
      P(mix(ice,lit,.47),a-w,m,a-1,m+4,u-w+1,v+2);
      P(deep,u+w-2,v-2,x+w-1,y-4,x,y-1);
      L(u-w+2,v+3,u+3,v-3,lit);L(u-w+1,v+7,u-1,v+3,shade);
      glint(a-w+1,m+1,lit);
    }
  }
  function rock(x,y,w,h,c=dark) {
    P(ink,x-w,y,x-w+2,y-h*.53,x-3,y-h,x+w*.55,y-h*.84,x+w,y-5,x+w-2,y);
    P(c,x-w+2,y-1,x-w+4,y-h*.55,x-2,y-h+1,x+w*.6,y-h*.74,x+w-2,y-6,x+2,y);
    P(deep,x-w+2,y-2,x-w+4,y-h*.54,x-3,y-h+1,x+4,y-h*.61,x-2,y-h*.46);
    P(ice,x-w+2,y-h*.51,x-3,y-h-1,x+w*.6,y-h*.8,x+w*.73,y-h*.56,x,y-h*.64,x-2,y-h*.48);
    L(x-w+5,y-h*.67,x-3,y-h-1,lit); L(x-2,y-h,x+w*.53,y-h*.8,lit);
  }
  function curtain(x,y,w,h) {
    box(x,y,w,h,shade);
    for(let i=0;i<w-1;) {
      const a=R(2,6),d=R(3,12);
      box(x+i,y,a,h-d,ice);
      box(x+i+1,y+R(0,4),1,h-d-3,lit);
      P(ice,x+i,y+h-d-2,x+i+a-1,y+h-d-2,x+i+1,y+h+R(0,8));
      i+=a+1;
    }
    L(x-2,y-1,x+w+2,y-1,lit);
    for(let i=0;i<6;i++)box(x+R(-3,w-7),y+h+R(-2,4),R(5,13),1,ice);
  }
  function cable(x1,y1,x2,y2,sag,c,mode=0) {
    const height=i=>f(y1+(y2-y1)*i+4*sag*i*(1-i));
    for(let x=x1;x<=x2;x++) {
      const y=height((x-x1)/(x2-x1));
      box(x,y,1,mode===2?3:2,c);
      if(mode===2 && x%5<3) box(x,y+1,1,1,shade);
      if(mode===1 && (x-x1)%17===0) L(x,y,x,94,c);
      if(x%13<8) dot(x,y-1,mode===2?wood:ice);
    }
  }
  function spar(x,y,h) {
    box(x-5,y-h,11,h,ink); box(x-4,y-h+1,7,h-1,bark);
    box(x-4,y-h+2,2,h-4,wood);
    for(let i=y-h+3;i<y;i+=14) {
      box(x-6,i,13,4,ink); L(x-5,i,x+5,i,deep); dot(x-3,i+1,ice);
      L(x+1,i+5,x,i+9,dark);
    }
    box(x-6,y-h-1,13,2,ice);box(x-4,y-h-2,8,1,lit);
  }
  function banner(x,y,w,h) {
    const m=f(w/2);
    P(ink,x-1,y-1,x+w+1,y-1,x+w+1,y+h-4,x+m,y+h+3,x-1,y+h-4);
    P(red,x,y,x+w,y,x+w,y+h-5,x+m,y+h+1,x,y+h-5);
    L(x+2,y+1,x+2,y+h-6,trim);L(x+w-2,y+1,x+w-2,y+h-6,trim);
    L(x+m,y+4,x+m,y+h-4,trim);
    P(trim,x+m-4,y+10,x+m,y+5,x+m+4,y+10,x+m,y+17);
    P(red,x+m-2,y+10,x+m,y+8,x+m+2,y+10,x+m,y+13);
    box(x-2,y-1,w+5,2,wood);
  }
  function wall(x,y,w,h,near=false) {
    const a=near?dark:deep,b=near?ink:dark;
    box(x,y,w,h,b);
    for(let j=0;j<h;j+=6) {
      for(let i=x-(j%12?6:0);i<x+w;i+=13) {
        let l=Math.max(x,i),r=Math.min(x+w,i+12);
        box(l,j+y,r-l,5,R(0,3)?a:mix(a,shade,.25));
        L(l,y+j,r-1,y+j,mix(a,shade,.35));
      }
    }
    for(let i=x;i<x+w-3;i+=11){
      box(i,y-7,7,7,a);box(i+5,y-7,2,7,b);box(i-1,y-8,8,2,ice);box(i,y-9,5,1,lit);
    }
    box(x-1,y,w+2,4,b); box(x-1,y-1,w+2,2,shade);
    for(let i=x;i<x+w-6;i+=13)box(i,y-2,R(5,12),2,ice);
  }
  function tower(x,y,w,h,roof=true) {
    const m=x+f(w/2);
    wall(x,y,w,h);
    box(x+w-6,y,6,h,dark); box(x+1,y,2,h,shade);
    box(x-2,y+4,w+4,4,dark);box(x-2,y+3,w+4,2,shade);
    for(let v=y+12;v<y+h-4;v+=15)for(let u=x+6;u<x+w-4;u+=8){
      box(u,v,3,7,ink); if(R(0,3)===0)box(u+1,v+1,1,4,glow);
    }
    if(roof) {
      P(ink,x-4,y-4,m,y-w-6,x+w+4,y-4);
      P(dark,x-2,y-5,m,y-w-5,m+2,y-5);
      P(shade,x-2,y-6,m,y-w-4,x+5,y-6);
      L(x-3,y-6,m,y-w-5,ice);L(m,y-w-5,x+w+2,y-6,deep);
      box(x-4,y-6,w+8,2,ice);
      for(let i=0;i<3;i++) L(x+2+i*4,y-4,x+2+i*4,y+R(0,5),ice);
      L(m,y-w-10,m,y-w-4,dark);dot(m,y-w-10,trim);
    }
  }
  function arch(x,y,w,h,bars=false) {
    const m=x+w/2;
    for(const [i,c] of [[7,ink],[6,shade],[4,deep],[2,dark],[0,ink]]) {
      P(c,x-i,y+h,x-i,y+12,x+4-i,y+5,m,y-i,x+w-4+i,y+5,x+w+i,y+12,x+w+i,y+h);
    }
    for(let u=x+3;u<x+w;u+=6) {
      let a=y+4+Math.abs(u-m)*.5, b=bars?y+h:y+20;
      box(u,a,3,b-a,deep); L(u,a,u,b,shade); P(deep,u,b-1,u+3,b-1,u+1,b+5);
    }
    box(x,y+15,w,3,dark); L(x,y+15,x+w,y+15,wood);
    P(wood,m-4,y-7,m+4,y-7,m+2,y+2,m-2,y+2);
    dot(m,y-4,trim);
  }

  // Long horizons interrupted by windblown streamers, and two ranks of peaks.
  p.band(0,179,[zen,mix(zen,mid,.34),mix(zen,mid,.7),mid,mix(mid,haze,.3),mix(mid,haze,.65),haze,
    haze,ice,shade,deep,dark,dark,ink,ink,ink,ink,ink,ink,ink,ink,ink,ink,ink]);
  if ([2,3,4,6].includes(mode)){
    for(let i=0;i<43;i++)dot(R(0,319),R(0,42),R(0,3)?ice:lit);
    if(mode===4 || id===19) {
      for(let x=0;x<320;x++) {
        const y=17+f(7*Math.sin(x*.045)+3*Math.sin(x*.093));
        const n=8+f(6*Math.sin(x*.075));
        for(let i=0;i<n;i++) dot(x,y-i,mix(mid,haze,.65-.10*f(i*5/n)));
        if(x%5!==0)dot(x,y,mix(haze,lit,.4));
      }
    }
  }
  const sun=(id%3===0)?229:95, day=mode===1||mode===0;
  if (mode!==5 && mode!==6){
    O(sun,27,day?15:11,mix(haze,mid,.52));O(sun,27,day?12:9,mix(haze,edge,.48));O(sun,27,day?10:8,edge);
    if(!day) {box(sun-5,24,3,2,lit);box(sun-2,22,2,2,lit);box(sun+3,30,2,1,lit);}
  }
  for(let i=0;i<14;i++){
    const x=R(-30,302),y=R(5,52),w=R(14,52),c=y<28?mix(mid,zen,.16):mix(haze,mid,.41);
    box(x,y,w,2,c);box(x+7,y-1,w/2,1,c);box(x-5,y+3,w/3,1,c);
    box(x+w-6,y+2,14,1,mix(c,haze,.4));
  }
  for(let x=-2;x<352;x+=R(38,61))ridge(x,R(15,43),R(40,72),89,true);
  for(let x=-15;x<362;x+=R(54,87))ridge(x,R(22,54),R(46,83),93,false);
  for(let i=0;i<21;i++){
    const x=R(-25,318),y=R(58,85),w=R(12,53);
    box(x,y,w,1,ice);box(x+7,y-1,w/3,1,ice);
  }
  P(deep,0,72,33,65,81,78,141,87,207,79,274,59,320,66,320,107,0,107);
  for(let x=0;x<330;x+=R(3,7))pine(x,92-Math.abs(x-160)*.10,R(7,18),deep);
  p.layer('scenery');
  // Each vignette follows the chapter map's node index.
  const water=()=> {
    p.band(73,98,[shade,deep,shade,ice,shade,deep]);
    for(let i=0;i<40;i++) box(R(-8,310),R(73,96),R(3,27),1,R(0,2)?ice:lit);
  };
  const floes=()=>{
    water();
    for(let i=0;i<19;i++){
      let x=R(-12,299),y=R(75,92),w=R(6,30);
      P(deep,x,y,x+w,y,x+w+4,y+3,x+w-2,y+5,x+1,y+5);
      P(ice,x-3,y,x+w-6,y-2,x+w+4,y,x+w-2,y+2,x+1,y+2);
      L(x,y,x+w-6,y-2,lit);
    }
  };
  function cave() {
    P(ink,0,0,319,0,319,63,281,42,225,20,206,26,124,16,79,29,33,44,0,97);
    for(let x=-4;x<330;x+=R(6,15)){
      const y=f(8+.23*Math.abs(x-167))+R(-5,5);
      P(dark,x,-1,x+11,0,x+13,y-9,x+1,y);
      P(deep,x+1,y-8,x+9,y-13,x+3,y+R(6,26));
      L(x+3,y-6,x+3,y+4,shade);
      if(x%4===0) P(ice,x+7,y-10,x+10,y-11,x+7,y+12);
    }
  }
  function torches() { for(const x of [13,306]) {spar(x,98,29);lantern(x,61);} }
  function track(x,y,w,n,rise){
    for(let i=0;i<n;i++){
      const a=x+i*w,b=y-i*rise;
      box(a,b,w+1,99-b,dark);box(a,b,w+1,rise,deep);
      for(let dy=6;dy<97-b;dy+=9){
        L(a,b+dy,a+w-1,b+dy,deep);L(a+2,b+dy,a+2,b+dy+4,deep);
      }
      L(a,b,a+w,b,ice); L(a+2,b-1,a+w,b-1,lit);
      if(i%4===0)spar(a+2,b,11);
    }
  }
  function skybridge(a,b,y,s) {
    for(let x=a;x<=b;x+=3){
      const q=(x-a)/(b-a),v=f(y+4*s*q*(1-q));
      box(x,v,3,3,dark);box(x,v-1,3,1,ice);
      if((x-a)%12===0)L(x,v,x,v-11,dark);
    }
    cable(a,y-13,b,y-13,s,dark);
  }
  switch(id) {
    case 0: // Snow boundary marker and old patrol cairns
      cliff(0,48,62,1); cliff(319,56,60,-1);
      for(const x of [7,27,43,282,301,316])pine(x,96,R(28,61),dark,ice);
      hut(212,83);pine(192,82,19,dark,ice);
      P(ink,63,93,68,36,76,26,87,30,93,93);
      P(deep,65,92,69,36,77,27,82,31,81,92);
      P(lit,66,37,75,26,88,29,89,33,75,31);
      P(wood,70,51,75,42,80,51,75,66);P(ice,72,51,75,46,78,51,75,58);
      rock(72,98,21,15);flag(87,42,30,10);rock(245,96,24,18);rock(241,82,10,8);
      break;
    case 1:
      cliff(0,54,78,1,true);cliff(319,46,51,-1,true);floes();
      hut(257,74);hut(234,76);pine(275,75,23,dark,ice);pine(222,77,19,dark,ice);
      for(const x of [13,34,51,248,287,305])crystal(x,94,R(11,28),R(5,10),R(-8,5));
      break;
    case 2:
      cliff(319,18,104,-1);cliff(0,49,46,1);
      track(79,94,8,23,3);tower(256,28,27,39,false);flag(269,9,25,8);
      rock(42,97,29,23);break;
    case 3:
      water();for(const [x,y,w,h] of [[38,83,43,49],[84,91,29,35],[261,88,30,52],[303,85,37,67],
        [16,96,24,28],[235,97,26,24],[110,96,24,12]])rock(x,y,w,h);
      crystal(55,85,27,7,11);break;
    case 4:
      cliff(0,24,119,1);cliff(319,34,97,-1);water();
      curtain(26,20,70,61);curtain(237,31,31,50);curtain(278,30,22,49);
      for(let i=0;i<13;i++)crystal(R(8,117),92,R(10,33),R(2,6),R(-7,7));
      rock(291,96,37,22);break;
    case 5:
      cliff(0,1,80,1); cliff(319,49,67,-1,true);skybridge(43,264,62,11);
      spar(19,98,70);spar(58,98,59);cable(16,29,112,1,7,dark);flag(58,32,27,8);
      break;
    case 6:
      cliff(0,62,91,1,true); cliff(319,66,111,-1);
      for(let x of [228,259])spar(x,94,65);
      for(let t=0;t<3;t++){
        L(228+t,54,259+t,88,wood);L(259+t,54,228+t,88,bark);
      }
      tower(226,41,36,22,true);flag(244,6,42,10,-1);lantern(242,52);
      pine(291,97,56,ink,shade);pine(312,94,76,dark,ice);break;
    case 7:
      floes();wall(0,57,61,39);wall(247,55,75,41);
      skybridge(34,122,58,6);skybridge(203,284,55,5);
      L(122,59,134,79,bark);L(124,61,125,78,dark);L(203,55,185,74,dark);
      rock(31,94,20,17);rock(284,96,21,20);break;
    case 8:
      cliff(0,43,69,1);cliff(319,45,74,-1);
      tower(46,27,28,74,false);tower(250,30,27,70,false);
      cable(61,36,262,39,32,ink,2);cable(61,44,262,32,15,ink,2);
      banner(50,37,17,34);banner(256,40,16,34);torches();break;
    case 9:
      cliff(319,58,78,-1,true);water();
      for(let i=0;i<9;i++)crystal(11+i*10,94,R(17,56),R(6,12),R(-15,0));
      for(let i=0;i<7;i++)crystal(234+i*14,97,R(16,43),R(5,11),R(4,21));
      break;
    case 10:
      cave();cliff(0,14,67,1);cliff(319,26,48,-1);
      for(const x of [32,95,228,286]) {spar(x,99,78);lantern(x+6,47);}
      box(0,16,320,9,bark);L(0,17,319,17,wood);L(0,25,319,25,ink);
      for(const x of [32,95,228,286]){for(let j=0;j<4;j++){L(x-j,45,x-21-j,24,bark);L(x+j,45,x+21+j,24,bark);}}
      break;
    case 11:
      cliff(0,38,76,1,true);cliff(319,30,60,-1,true);
      curtain(33,36,21,51);curtain(274,29,15,56);
      for(let i=0;i<29;i++){let x=R(0,317), y=R(8,80);L(x,y,x-R(4,13),y+2,lit);}
      for(let x of [51,271]) {box(x,59,7,38,deep);box(x-2,58,11,3,ice);}
      skybridge(54,273,68,14);
      cable(-2,1,321,2,64,dark,1);cable(20,13,297,13,57,bark);
      for(const x of [19,299]){
        spar(x,99,93);spar(x+(x<60?13:-13),98,76);
        flag(x,11,34,9,x<60?1:-1);lantern(x,45);
        L(x,19,x<60?53:267,98,bark);
      }
      break;
    case 12:
      cave();floes();cliff(319,12,45,-1);
      P(ink,30,60,109,72,139,63,124,88,52,90);
      for(let i=0;i<4;i++)L(41+i*3,68+i*5,126,75+i*3,wood);
      for(const x of [66,79,91,106]){O(x,79,3,ink);O(x,79,2,wood);O(x,79,1,glow);}
      L(29,57,108,69,ice);L(109,69,139,61,ice);
      P(ink,129,68,137,51,141,53,136,71);L(137,51,144,52,lit);
      L(77,78,99,18,wood);L(76,78,98,18,bark);L(93,29,44,65,dark);
      P(ice,95,26,75,62,48,59,72,39);P(shade,80,41,76,60,51,59,67,55);
      flag(98,18,24,7);rock(63,95,24,15);spar(233,94,23);lantern(233,64);
      P(deep,196,91,217,63,247,91);P(dark,196,91,217,63,220,91);
      L(196,91,217,63,ice);L(217,63,247,91,shade);lantern(233,64);
      crystal(285,96,48,11,13);break;
    case 13:
      water();cliff(0,6,113,1);cliff(319,3,109,-1);
      cliff(0,51,79,1);cliff(319,60,60,-1);
      tower(101,54,15,45);tower(202,47,17,52);cable(109,69,211,60,10,dark,2);
      break;
    case 14:
      cliff(0,57,93,1,true);cliff(319,47,76,-1,true);
      for(let x of [35,285]){tower(x-13,46,26,55,false);lantern(x,38);}
      cable(-2,15,321,11,33,ink,2);cable(-2,20,321,15,55,ink,2);
      for(let x=4;x<320;x+=23) L(x,17+f(128*x/320*(1-x/320)),x,95,dark);
      break;
    case 15:
      cliff(319,0,60,-1);cliff(0,65,55,1,true);
      for(let i=0;i<4;i++) {L(228+i,44,285+i,89,bark);L(210+i,44,268+i,88,dark);}
      box(197,39,124,6,bark);box(197,38,124,2,lit);
      for(let x=200;x<310;x+=25)spar(x,39,15);
      cable(0,85,249,20,3,dark);cable(0,88,249,23,3,dark);lantern(202,50);break;
    case 16:
      for(let x=0;x<320;x+=8){const y=R(58,70);box(x,y,7,40,bark);P(dark,x,y,x+3,y-9,x+6,y);L(x,y,x,96,wood);}
      for(let x of [69,230,280]){
        P(dark,x-39,88,x,39,x+35,90);P(red,x-36,85,x,43,x-6,87);P(ink,x-8,87,x,61,x+5,87);
        L(x-37,86,x,41,ice);flag(x,25,28,10);
      }
      torches(); break;
    case 17:
      wall(0,36,320,61);water();
      for(let x of [20,81,191,253]){arch(x,48,44,32,true);curtain(x+2,66,40,24);}
      for(let x of [5,131,304])tower(x-9,24,19,72,false);
      break;
    case 18:
      cliff(0,29,43,1);cliff(319,31,41,-1);
      wall(49,30,213,66);arch(77,48,50,47,true);arch(196,48,49,47,true);
      tower(40,25,27,75);tower(252,26,27,74);banner(45,35,16,38);banner(258,35,16,38);
      cable(18,18,101,39,8,ink,2); cable(218,40,311,4,12,ink,2);
      break;
    case 19:
      for(const [x,y,w] of [[94,36,19],[191,35,22],[114,40,24],[177,41,15]])tower(x,y,w,59);
      wall(0,55,320,48);arch(127,61,66,39,true);
      for(const x of [67,111,203,256]) {
        box(x,52,5,48,dark);box(x+1,52,2,48,shade);L(x-2,57,x+7,57,ice);
      }
      for(const x of [82,221]) {
        L(x,8,x,19,deep);P(ice,x-2,13,x,5,x+2,13);
      }
      for(const x of [16,75,214,276]){
        const outer=x===16||x===276, y=outer?42:24, w=outer?29:34;
        tower(x,y,w,103-y,false);flag(x+9,y-21,24,8,x>160?-1:1);
        banner(x+6,y+13,w-12,36);lantern(x+w-3,y+14);
        for(let k=0;k<4;k++)L(x+k*6,y-2,x+k*6,y+R(2,8),ice);
        for(let k=0;k<3;k++) {
          const b=x+w*.5-6+6*k;
          L(b,y+42,b,y+53,k===1?trim:wood);
          dot(b,y+44,lit);
        }
      }
      crystal(9,98,36,7,-7);crystal(310,99,42,8,5);
      break;
    case 20:
      cliff(0,47,51,1); cliff(319,35,42,-1);
      p.band(53,98,[shade,ice,shade,deep]);
      for(let x=3;x<320;x+=16) {
        const y=R(63,85);
        P(ice,x,93,x+5,y,x+12,95);L(x+5,y,x+8,y+9,lit);
      }
      wall(0,45,320,12);
      for(let x=-13;x<314;x+=57){
        P(dark,x,54,x+54,54,x+53,109,x+47,109,x+45,73,x+35,63,x+22,63,x+9,74,x+6,109,x,109);
        for(const b of [56,58,73,76,87]){
          L(x+2,b,x+6,b,deep);L(x+48,b,x+52,b,deep);
        }
        L(x,53,x+54,53,shade);L(x+23,59,x+34,59,deep);
        L(x+9,74,x+22,63,ice);L(x+22,63,x+35,63,ice);
      }
      for(const x of [8,298])crystal(x,99,61,13,x>160?-11:11);
      break;
    case 21:
      cliff(319,67,63,-1,true);
      for(const x of [8,32,52,259,275,310])pine(x,94,R(35,74),dark,ice);
      for(const x of [53,217]){
        spar(x,97,62);spar(x+39,97,62);box(x-8,29,56,6,red);box(x-9,27,58,3,lit);
        box(x-3,42,46,3,bark);cable(x+2,45,x+37,45,7,wood);lantern(x+19,56);
      }
      break;
    case 22:
      wall(11,40,297,65);
      for(let x of [28,96,190,258]) tower(x,33,33,75,true);
      for(let x of [68,225]){tower(x,19,26,85,false);banner(x+5,29,16,42);}
      for(const x of [104,184])arch(x,60,32,42,true);
      torches();break;
    case 23:
      for(let x of [10,54,224,269]){
        wall(x,20,19,83,true);P(ink,x+4,20,x+10,5,x+15,20);
        box(x+6,32,6,25,ink);box(x+8,36,2,16,ice);
        box(x+4,41,10,3,ink);
        if(x<160)flag(x+9,12,22,8);else flag(x+9,12,22,8,-1);
      }
      wall(0,83,320,21,true);
      break;
    case 24:
      p.band(0,96,[ink,dark,deep,dark,ink]);
      for(let x=0;x<320;x+=17) {
        P(deep,x,0,x+14,0,x+17,36,x+9,R(40,91));L(x+9,13,x+10,41,shade);
      }
      cave();
      for(const i of [12,8,5,2,0]){
        const c=i===12?ink:i===8?shade:i===5?deep:i===2?ice:ink;
        P(c,91-i,99,91-i,53,105-i,30,139,18-i,181,18-i,215+i,30,229+i,53,229+i,99);
      }
      // A split, vaulted door cut from black ice. The crown stays behind
      // the card lane, while the two complete wards sit outside it.
      for (const d of [-1,1]) {
        const X=k=>160+k*d;
        P(dark,X(1),21,X(21),21,X(52),33,X(64),54,X(64),97,X(1),97);
        for(let i=6;i<54;i+=9){
          const y=21+Math.max(0,f((i-20)*.42));
          L(X(i),y,X(i),94,deep); L(X(i+1),y+1,X(i+1),94,ink);
        }
        for(const i of [8,16,24]){
          L(X(i),78,X(i+12),66,shade); L(X(i),78,X(i+12),90,deep);
          L(X(i),50,X(i+10),40,deep);
        }
        P(deep,X(26),12,X(45),19,X(39),28,X(24),20);
        L(X(28),14,X(43),19,ice);
        L(X(14),17,X(23),9,wood);L(X(23),9,X(40),16,wood);
        for(let i=0;i<6;i++) {
          const t=6*i;
          L(X(13+t),20+Math.max(0,(t-5)*.42),X(14+t),12+Math.max(0,(t-5)*.42),ink);
        }
        for(let i=0;i<5;i++){
          const y=36+i*10;
          L(X(66),y,X(75),y+5,deep);L(X(73),y-3,X(78),y+1,shade);
        }
      }
      for(const x of [110,210]){
        for(const [r,c] of [[23,dark],[21,ice],[20,shade],[18,ink],[15,wood],[14,dark],[9,ice],[8,deep]]) O(x,58,r,c);
        for(let i=0;i<12;i++){
          const a=i*Math.PI/6;L(x+16*Math.sin(a),58+16*Math.cos(a),x+18*Math.sin(a),58+18*Math.cos(a),trim);
        }
        P(lit,x,44,x+5,58,x,72,x-5,58);P(ice,x,48,x+2,58,x,68,x-2,58);glint(x,58,edge);
        if(x<160)cable(13,14,88,56,10,ink,2);
        else cable(232,56,307,14,10,ink,2);
      }
      for (const d of [-1,1]) {
        const X=u=>d<0?319-u:u;
        for(const [x,h,w,q] of [[18,48,11,-10],[37,75,12,7],[63,53,8,17],[47,32,9,11],
                                 [28,25,6,-4],[68,24,5,12],[4,18,5,8]]){
          crystal(X(x),98,h,w,d*q);
        }
        rock(X(43),99,21,18);
        for(const [x,y] of [[21,34],[52,28],[78,55],[68,68],[28,61]])glint(X(x),y,lit);
      }
      break;
  }

  p.layer('ground');
  const deck=[5,7,11,14,15].includes(id), river=[1,3,4,9,12,13,17].includes(id);
  const front=deck?mix(bark,shade,.41):river?mix(deep,ice,.42):mix(shade,deep,.56);
  const rim=deck?wood:river?ice:shade;
  p.band(95,179,[front,front,front,mix(front,dark,.16),mix(front,dark,.27),mix(front,dark,.45),deep,dark,ink]);
  if(deck){
    for(let x=0;x<321;x+=13){
      const z=x+(x-160)*.35;
      L(x,96,z,145,ink); L(x+1,96,z+1,145,mix(wood,deep,.45));
      for(let i=0;i<6;i++){
        const y=R(96,136),a=x+R(2,10)+(y-96)*(x-160)/140;
        L(a,y,a+(x-160)*.03,y+R(1,5),R(0,1)?bark:mix(front,wood,.3));
      }
      dot(x+4,102,ink);dot(x+6,103,wood);
    }
    for(let x=0;x<320;x+=34) {
      box(x,87,5,13,bark);box(x+3,88,2,11,ink);box(x-1,86,6,2,ice);
      if(id===14)cable(x,87,x+34,87,4,ink,2);
      else cable(x,88,x+34,88,4,dark);
    }
    box(0,135,320,9,ink);box(0,136,320,2,bark);
    for(let x=0;x<320;x+=33){
      box(x,137,2,2,wood);box(x+3,143,7,39,dark);
      P(ink,x+5,143,x+10,143,x+38,179,x+32,179);
      L(x+4,144,x+4,179,bark);L(x+5,146,x+28,176,dark);
    }
    for(let x=0;x<320;x+=R(6,18)){
      const w=R(2,5);
      P(shade,x,141,x+w,141,x+1,R(144,154));
      L(x,141,x+w,141,ice);
    }
  }else if(river){
    for(let i=0;i<35;i++){
      const x=R(-31,313),y=R(95,151),w=R(10,47);
      P(mix(front,ice,.20),x,y,x+w,y-R(1,4),x+w+9,y,x+11,y+2);
      box(x+3,y,w/2,1,mix(front,ice,.34));
    }
    for(const side of [1,-1]){
      const x=side===1?0:319;
      P(deep,x,102,x+side*64,122,x+side*41,125,x+side*122,132,x+side*136,151,x+side*77,135,x+side*23,129,x+side*37,119);
      L(x,101,x+side*64,121,mix(shade,ice,.5));L(x+side*41,124,x+side*121,131,shade);
    }
  }else{
    for(let j=0,y=96;y<185;j++){
      const h=5+j*3,w=23+j*10;
      for(let x=(j%2?-w/2:0);x<320;x+=w) {
        const d=(x-160)/17, q=y+h-1;
        const tint=mix(front,dark,Math.min(.8,.16*(f(j*.75)+R(0,1))));
        const lip=mix(tint,rim,.53), seam=mix(tint,dark,.48);
        P(tint,x,y,x+w-1,y,x+w+d-1,q,x+d,q);
        L(x,y,x+d,q,seam);L(x+d,q,x+w+d,q,seam);
        L(x+2,y,x+w-4,y,lip);L(x+1,y+1,x+d+1,q-2,lip);
        L(x+w*.6,y+1,x+w*.89,y+1,mix(lip,tint,.5));
        if(R(0,2)===1){L(x+3,y+1,x+7,y+3,seam);L(x+7,y+3,x+6,y+5,seam);}
        if(j>1 && R(0,1)===1) {
          const t=R(7,w-17),z=y+R(2,h-4);
          box(x+t,z,R(4,11),1,seam);L(x+t-2,z+1,x+t+4,z+1,lip);
          box(x+t+5,z+2,3,1,seam);
        }
      }
      y+=h;
    }
  }
  if(id===24){
    for(const [r,b,c] of [[92,16,shade],[89,15,deep],[70,12,wood],[68,11,dark],[58,9,shade],[53,8,deep]]) {
      p.ellipse(160,137,r,b,c);
    }
    for(let i=0;i<24;i++){
      const a=Math.PI*i/12;
      L(160+Math.cos(a)*73,137+Math.sin(a)*12,160+Math.cos(a)*87,137+Math.sin(a)*14,ice);
    }
    P(shade,116,137,160,131,204,137,160,143); P(ink,124,137,160,132,196,137,160,142);
    P(ice,142,137,160,134,178,137,160,140);
  }
  if(!deck){
    // Frost follows the shore or the courtyard lip, leaving the foot line calm.
    for(const d of [-1,1]) {
      const X=u=>d===1?u:319-u, a=R(0,14);
      for(let i=0;i<3;i++){
        const x=14+a+i*14,y=119+i*6;
        P(mix(front,shade,.67),X(x-17),y-2,X(x+2),y-4,X(x+R(22,32)),y+1,X(x+5),y+2);
        L(X(x-10),y-3,X(x+2),y-4,mix(ice,shade,.58));
        box(X(x+13),y-1,6,1,shade);
      }
    }
  }
  for(let x=-8;x<322;x+=R(15,26)){
    const y=R(93,96),w=R(10,33);
    P(shade,x,y,x+w,y,x+w-3,y+3,x+7,y+5);
    P(ice,x-1,y,x+7,y-2,x+w,y,x+w-5,y+2,x+4,y+2);
    if(x<22 || x>288) box(x+4,y-1,8,1,lit);
  }
  for(let side of [1,-1]){
    const x=side===1?0:319;
    const X=u=>x+side*u, a=R(0,9), b=R(4,15);
    P(dark,x,116+a,X(16),120+a,X(58),140+b,X(107),151,X(129),180,x,180);
    P(ink,x,126+a,X(28),137+a,X(65),151,X(90),180,x,180);
    if(deck) {
      spar(X(11),168,46);
      if(side===1)cable(12,128,119,184,13,ink,2);
      else cable(200,184,309,128,13,ink,2);
    } else if([8,16,17,18,19,22,23].includes(id)) {
      for(let j=4;j>=0;j--){
        const y=117+j*10+R(1,6), q=21+j*15;
        P(ink,X(0),y+6,X(q-18),y-4,X(q),y+3,X(q),y+21,X(0),y+27);
        P(dark,X(0),y+3,X(q-18),y-4,X(q),y+3,X(q-19),y+8,X(0),y+13);
        L(X(q-18),y-4,X(q),y+3,deep);L(X(q),y+4,X(q-19),y+9,shade);
        L(X(q-19),y+9,X(q-19),y+17,deep);
      }
      if(id===19||id===8)spar(X(8),160,53);
    } else {
      rock(X(12),155,20+b,31+a);rock(X(32+b),161+a,24,20+b);
      if(mode===6||river)crystal(X(14),168,37+a,8,side*b);
      else if(id%3!==2) pine(X(4),178,52+a,ink,deep);
      for(let j=0;j<5;j++){
        const u=R(12,73), y=R(160,178);
        P(ink,X(u),y,X(u+13),y-6,X(u+26),y+2,X(u+17),y+9);
        L(X(u+7),y-3,X(u+13),y-6,deep);
      }
    }
  }
}
