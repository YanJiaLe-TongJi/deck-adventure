// 地窟三层。巷道的冷灯、锻坊的赤铜与深渊的熔海各有自己的色阶。
// Every ornament is built on the 320 × 180 grid. No textures or external assets.
function forge(p,id){
  p.layer('sky')
  const R=(x,y,w,h,c)=>{if(w>0&&h>0)p.rect(Math.round(x),Math.round(y),Math.round(w),Math.round(h),c)}
  const P=(c,...xy)=>{let v=[];for(let i=0;i<xy.length;i+=2)v.push([Math.round(xy[i]),Math.round(xy[i+1])]);p.poly(v,c)}
  const L=(x,y,u,v,c)=>p.line(Math.round(x),Math.round(y),Math.round(u),Math.round(v),c)
  const E=(x,y,a,b,c)=>p.ellipse(Math.round(x),Math.round(y),Math.round(a),Math.round(b),c)
  const C=(x,y,r,c)=>p.circle(Math.round(x),Math.round(y),Math.round(r),c)
  const rnd=(a,b)=>p.rand(a,b)
  const mix=(a,b,t)=>{let z='#';for(let i=1;i<7;i+=2)z+=Math.round(parseInt(a.slice(i,i+2),16)*(1-t)+parseInt(b.slice(i,i+2),16)*t).toString(16).padStart(2,'0');return z}
  const schemes=[
   // ceiling, distant glow, wall, stone, lit rim, dark bronze, bright bronze
   ['#14182c','#65848b','#222536','#34364a','#627388','#783e34','#d3824c'],
   ['#24162b','#ea6537','#2c1d2a','#432734','#9a5140','#8f3726','#f99844'],
   ['#171a36','#447e9f','#162436','#253950','#5b7286','#754133','#d98747'],
   ['#221431','#945681','#281e35','#3d3049','#785578','#7b383c','#dc8853'],
   ['#141e29','#43847b','#192938','#29404b','#527874','#775139','#e4a452'],
   ['#211421','#dc983c','#2b1f29','#463037','#93604a','#8b492c','#f1b84d']
  ]
  const [sky,haze,d,s,m,b,t]=schemes[[2,0,4,2,3,2,0,4,5,1,2,1,3,5,2,3,1,4,0,1,3,2,5,1,1,5][id]]
  const k='#0c0d19',n='#151524',g='#ffac43',h='#ffed94',o='#ec572d',u='#a72e2b',q='#63d5db',i='#d5f9ee',a='#29859b'
  const rear=mix(sky,haze,.28), far=mix(sky,haze,.48), steel=mix(m,'#b1bca9',.32)
  const hot=[9,11,16,19,20,22,23,24].includes(id)
  const faint=mix(sky,haze,.16), smoke=mix(sky,haze,.38)
  // A cavern mouth of stepped strata. Haze silhouettes stay above the floor.
  p.band(0,105,Array.from({length:14},(_,j)=>mix(sky,haze,Math.min(1,j/10))))
  function rock(x,y,w,H,c,edge){
    let l=x-w/2,r=x+w/2,v=y+H
    P(c,l,v,l,y+H*.37,x-w*.18,y,x+w*.16,y,r,y+H*.21,r,v)
    P(edge,x-w*.18,y,x+w*.16,y,x+w*.08,y+H*.42,l,v,l,y+H*.37)
    L(x-w*.18,y,x+w*.16,y,mix(c,edge,.75))
  }
  for(let x=-16;x<350;x+=rnd(11,29)){
    let w=rnd(19,43),top=rnd(28,71)
    rock(x,top,w,100-top,far,mix(far,haze,.25))
  }
  for(let x=-18;x<348;x+=rnd(10,22)){
    let y=rnd(39,76),w=rnd(13,30)
    R(x,y,w,97-y,smoke);R(x-2,y+4,w+5,2,rear)
    R(x+3,y-5,4,6,smoke)
    for(let j=0;j<4;j++)if(rnd(0,2))R(x+j*4+1,y+8,2,rnd(2,7),haze)
  }
  for(let x=-15;x<340;x+=rnd(13,35)){
    let y=rnd(2,14)+Math.floor(Math.abs(x-160)/18),w=rnd(8,21)
    P(rear,x-w,0,x+w,0,x+w,y-4,x+4,y+2,x,y+rnd(4,21),x-4,y,x-w,y-4)
    P(faint,x-w-4,0,x+w-2,0,x+2,y-2,x,y+9,x-5,y-3)
  }
  function span(x,y,w,c,trim){
    R(x,y,w,5,c);R(x,y,w,1,trim);R(x+1,y+4,w-2,1,k)
    for(let j=x+3;j<x+w-2;j+=9)R(j,y+2,1,1,trim)
  }
  function truss(x,y,X,Y,depth,c=d,trim=m){
    let count=Math.max(1,Math.round(Math.abs(X-x)/(depth*1.35)))
    let yy=j=>y+(Y-y)*j/count,xx=j=>x+(X-x)*j/count
    for(let j=0;j<count;j++){
      let z=j%2?depth:0
      for(let r=-1;r<2;r++)L(xx(j)+r,yy(j)+z,xx(j+1)+r,yy(j+1)+depth-z,c)
      L(xx(j),yy(j),xx(j),yy(j)+depth,c)
      R(xx(j)-1,yy(j)+z-1,3,3,trim)
    }
    for(let j of [0,depth])for(let r=-1;r<=2;r++)L(x,y+j+r,X,Y+j+r,r===-1?trim:c)
  }
  function chain(x,y,end,w=2,c=n,edge=m){
    for(let j=y;j<end;j+=w*3+2){
      R(x-w,j,w*2+1,w*2+2,c);R(x-w,j+1,1,w*2-1,edge)
      R(x-w+1,j+1,w*2-1,w*2,sky);R(x-1,j+w+1,3,w*2+2,c);R(x-1,j+w+2,1,w,edge)
    }
  }
  function lamp(x,y,cold=false){
    let colors=cold?[a,q,i]:[o,g,h]
    R(x-3,y-3,7,9,k);R(x-4,y-3,9,2,b);R(x-2,y-1,5,6,colors[0])
    R(x-1,y-1,3,5,colors[1]);R(x,y,1,3,colors[2]);R(x-3,y+4,7,1,b)
    R(x-2,y+6,5,1,colors[0]);L(x,y+7,x,y+9,b)
  }
  function post(x,y,w,H,c=d,edge=m){
    R(x,y,w,H,k);R(x+1,y,w-3,H,c)
    R(x+2,y,2,H,edge);R(x+w-5,y,2,H,s);R(x+w-3,y,1,H,b)
    for(let v of [y,y+H-7]){
      R(x-2,v,w+4,7,k);span(x-2,v,w+4,s,edge);R(x+3,v+5,w-5,1,b)
    }
    for(let v=y+12;v<y+H-9;v+=14){R(x+3,v,2,2,k);R(x+3,v,1,1,steel)}
  }
  function gem(x,y,r,cold=false){
    for(let [size,color] of [[r+4,k],[r+3,b],[r+1,d],[r,cold?a:o],[r*.64,cold?q:g],[r*.25,cold?i:h]])
      P(color,x-size*.72,y,x,y-size,x+size*.72,y,x,y+size)
    L(x,y-r+1,x,y+r-1,cold?q:h)
  }
  function wheel(x,y,r,copper=false,phase=0){
    let f=copper?b:s,e=copper?t:m
    let step=Math.PI/(r>24?12:8)
    function polar(rad,ang){return [x+Math.cos(ang)*rad,y+Math.sin(ang)*rad]}
    for(let ang=phase;ang<Math.PI*2+phase-.001;ang+=2*step){
      let box=(lo,hi,off)=>[...polar(lo,ang-off),...polar(hi,ang-off*.73),...polar(hi,ang+off*.73),...polar(lo,ang+off)]
      P(k,...box(r*.72,r+1,step*.74));P(f,...box(r*.75,r,step*.55))
      L(...polar(r,ang-step*.4),...polar(r,ang+step*.4),e)
    }
    for(let z=0;z<8;z++){
      let v=z*Math.PI/4+phase
      P(k,...polar(r*.78,v-.16),...polar(r*.78,v+.16),...polar(2,v+1),...polar(2,v-1))
      P(f,...polar(r*.78,v-.10),...polar(r*.78,v+.10),...polar(3,v+.7),...polar(3,v-.7))
      L(...polar(r*.76,v-.09),...polar(r*.18,v-.19),e)
    }
    let ring=(rad,color)=>{
      let pts=Math.max(48,Math.ceil(r*3))
      for(let j=0;j<pts;j++)L(...polar(rad,Math.PI*2*j/pts),...polar(rad,Math.PI*2*(j+1)/pts),color)
    }
    let outer=Math.round(r*.87),inner=Math.round(r*.64)
    for(let j=inner;j<=outer;j++)ring(j,j===outer||j===inner?k:j===outer-1?e:f)
    for(let z=0;z<8;z++)R(...polar(r*.75,z*Math.PI/4+phase),2,2,e)
    C(x,y,r*.32,k);C(x,y,r*.27,e);C(x,y+1,r*.24,f);C(x,y,r*.14,n);R(x-1,y-1,3,3,t)
  }
  function pool(y,cold=false){
    const colors=cold?[s,'#205370',a,'#49b4c5',q]:['#7c2531','#b03429','#db4b22','#fa8433',g]
    R(0,y,320,102-y,colors[0])
    for(let z=1;z<5;z++){
      R(0,y,320,4,colors[z])
      for(let j=0;j<54;j++)R(rnd(0,318),rnd(y,y+16-z*2),rnd(2,19),1,colors[z])
    }
    for(let j=0;j<14;j++){
      let l=rnd(0,319),v=rnd(y+5,92)
      R(l,v,24,1,colors[1]);R(l+3,v,11,1,colors[2])
      R(l+6,v-2,6,1,colors[3]);R(l-8,v+1,7,1,colors[1])
    }
  }
  function falls(x,y,w,end,cold=false){
    let colors=cold?['#244765',a,'#52bfd4','#a2ebdf']:['#b22027','#eb4420','#ff8a27','#ffdb65']
    R(x-3,y,w+6,end-y,mix(d,colors[0],.7))
    for(let j=0;j<4;j++)R(x+j*2,y,w-j*4,end-y,colors[j])
    for(let j=0;j<w;j++){
      let a0=rnd(0,3),top=rnd(y,end-4)
      R(x+j,top,rnd(1,2),rnd(2,Math.min(18,end-top)),colors[a0])
      R(x+j,y,1,rnd(2,9),colors[2])
    }
    for(let z=0;z<17;z++)R(x+rnd(-5,w+5),end-rnd(0,4),rnd(2,6),1,colors[rnd(1,3)])
  }
  function sparks(x,y,w,count=22,cold=false){
    for(let z=0;z<count;z++){
      let v=rnd(0,w),j=x+rnd(-w,w)+Math.floor(v*.4)
      R(j,y-v,1,rnd(1,3),cold?[a,q,i][rnd(0,2)]:[o,g,h][rnd(0,2)])
    }
  }
  function stairs(x,y,dx,dy,count){
    let X=x+dx*count,Y=y+dy*count
    for(let z=0;z<5;z++)L(x,y+2+z,X,Y+2+z,z===4?k:d)
    for(let j=0;j<count;j++){
      let u=x+j*dx,v=y+j*dy
      R(Math.min(u,u+dx)-1,v,Math.abs(dx)+2,4,n)
      R(Math.min(u,u+dx)-1,v,Math.abs(dx)+2,1,b)
      if(j%3===0)L(u,v,u,v-9,d)
    }
    L(x,y-9,X,Y-9,s);L(x,y-10,X,Y-10,t)
  }
  function furnace(x,y,w,height,cold=false){
    let l=x-w/2,r=x+w/2
    P(k,l,y,x-w*.29,y-height,r-w*.21,y-height,r,y)
    P(b,l+3,y,l+7,y-height*.66,r-7,y-height*.66,r-3,y)
    P(d,l+6,y,l+10,y-height*.6,x,y-height*.77,r-10,y-height*.6,r-6,y)
    for(let j=-2;j<=2;j++){
      let top=y-height*.54+Math.abs(j)*4
      R(x+j*w*.1-1,top,3,y-top-2,cold?a:u)
      R(x+j*w*.1,top+2,1,y-top-5,cold?q:g)
    }
    span(l+6,y-height,w-12,s,m);span(l+3,y-height*.72,w-6,b,t);span(l-1,y-4,w+2,d,t)
  }
  function cart(x,y,metal=false){
    for(let dx of [-9,9]){C(x+dx,y-3,4,k);C(x+dx,y-3,2,m)}
    for(let j=0;j<7;j++)rock(x+rnd(-9,9),y-rnd(16,21),7,8,metal?a:b,metal?q:m)
    P(k,x-16,y-15,x+16,y-15,x+12,y-5,x-12,y-5)
    P(s,x-13,y-14,x+13,y-14,x+10,y-7,x-10,y-7)
    R(x-16,y-16,33,2,m);R(x-11,y-9,23,1,b)
    for(let z of [-8,0,8])R(x+z,y-14,2,8,d)
  }
  function anvil(x,y,w){
    P(k,x-w*.48,y,x-w*.2,y-6,x-w*.18,y-12,x-w*.42,y-14,x-w*.7,y-21,x+w*.5,y-21,x+w*.45,y-14,x+w*.24,y-13,x+w*.24,y-6,x+w*.42,y)
    R(x-w*.64,y-21,w*1.14,2,t);R(x-w*.39,y-19,w*.84,3,s)
    R(x-w*.16,y-14,w*.28,10,d);span(x-w*.4,y-5,w*.8,s,m)
  }
  function pipe(x,y,end,width=7){
    R(x,y,width,end-y,n);R(x+1,y,width-3,end-y,b);R(x+2,y,1,end-y,t)
    for(let j=y+5;j<end-2;j+=15){R(x-1,j,width+2,4,n);R(x,j,width,2,m)}
  }
  function shrine(x,y,w,H,cold){
    let l=x-w/2,r=x+w/2
    for(let z of [0,4,8,11,15]){
      let e=[k,m,s,k,d][[0,4,8,11,15].indexOf(z)]
      P(e,l+z,y,l+z,y-H+18,x,y-H-5+z,r-z,y-H+18,r-z,y)
    }
    for(let dx of [-1,1]){
      post(x+dx*(w*.5-5)-5,y-H+16,10,H-16)
      for(let j=0;j<3;j++){
        let a0=y-H+21+j*7
        L(x+dx*(w*.5-13),a0-7,x,a0+9,j===1?t:b)
      }
      R(x+dx*15,y-H+31,2,H-34,b)
    }
    R(x-1,y-H+8,3,H-9,k);gem(x,y-H*.52,10,cold)
    span(l-3,y-3,w+6,s,t)
  }
  p.layer('scenery')
  switch(id){
   case 0: // 封印矿门内口
    truss(0,42,320,55,9);shrine(90,87,108,81,true)
    for(let x of [32,143,255,267])chain(x,-5,52)
    P(n,222,0,320,0,320,97,279,97,253,68,245,25)
    post(260,7,24,88);lamp(274,48,true);wheel(205,84,23)
    break
   case 1: // 矿车编组大厅
    for(let j=0;j<4;j++){let x=j*94-18;post(x,-3,16,98);lamp(x+7,30)}
    truss(0,9,320,14,8)
    for(let j=0;j<2;j++){
      let y=54+j*31
      for(let x of (j?[22,59,98,250,288]:[84,123,192,231,270]))cart(x,y,j===0)
      truss(0,y,320,y,8)
    }
    chain(136,0,31);lamp(136,32)
    break
   case 2: // 巨型矿井绞盘台
    truss(0,68,320,43,9,rear,far)
    for(let x of [25,143,227,250])chain(x,-5,99,3)
    for(let j=0;j<4;j++){R(65+j*10,0,4,66,n);R(66+j*10,0,1,70,b)}
    for(let x of [37,114])post(x,22,16,71)
    wheel(86,43,40,true);wheel(137,70,20)
    for(let y of [62,68,74,80])span(216,y,46,d,b)
    lamp(237,84,true);break
   case 3: // 悬吊传输廊桥
    for(let j=0;j<3;j++){
      let y=37+j*19,x=70+j*68
      chain(x,0,y,1);chain(x+27,0,y,1)
      R(x,y-16,27,16,n);R(x+2,y-15,23,11,b)
      L(x,y,x+26,y-16,t);L(x,y-15,x+26,y,t);span(x-2,y,32,s,m)
    }
    truss(-10,34,330,99,11)
    truss(-10,68,330,27,7,d,b)
    for(let x of [27,283]){chain(x,-5,97,3);lamp(x,55)}
    break
   case 4: // 原矿分拣站
    for(let x of [30,84,236]){
      P(k,x,0,x+50,0,x+35,42,x+20,42);P(s,x+6,0,x+45,0,x+34,39,x+21,39)
      span(x+13,22,30,b,t);R(x+20,38,16,8,n)
    }
    for(let j=0;j<3;j++){
      let y=71-j*6,x=[25,81,236][j]
      for(let z=0;z<10;z++){let e=[t,q,steel][j];rock(x+rnd(0,37),y-rnd(6,17),rnd(6,13),12,[b,a,m][j],e)}
      truss(x-4,y,x+51,y,8)
    }
    for(let x of [148,187,299])wheel(x,65,18)
    break
   case 5: // 西侧盘岩铁梯，环绕西侧岩柱下沉
    truss(105,49,318,31,7,rear,far)
    falls(231,16,11,88,true);pool(82,true)
    for(let x of [219,264,288])rock(x,53,27,53,rear,smoke)
    stairs(26,7,6,2,20);stairs(25,55,6,2,20)
    for(let x of [62,93,103,72])rock(x,-64,rnd(38,61),175,n,d)
    for(let x of [52,84,110]){R(x,0,3,84,s);R(x+1,0,1,46,m)}
    for(let y of [21,65]){span(48,y,69,d,m);gem(87,y,5,true)}
    for(let j=0;j<2;j++){
      let y=j*48+14
      stairs(145,y,-6,2,20);span(14,y+39,18,b,t);span(135,y-2,21,b,t)
      lamp(143,y-8);lamp(23,y+32)
    }
    for(let x of [191,206,293])chain(x,-8,x===206?54:89,x===206?1:2)
    lamp(206,56,true)
    stairs(274,81,-4,-2,12)
    for(let x of [223,268,285]){chain(x,0,8,1);lamp(x,9,true)}
    break
   case 6: // 纵井传输钢桁桥
    for(let x of [33,66,89,221,240,283]){R(x,0,7,97,rear);R(x+5,0,1,99,far)}
    truss(0,73,320,45,7,rear,far)
    truss(-18,23,338,71,19)
    for(let x of [18,119,215,293]){post(x,-6,9,104);lamp(x+4,23+x*.15,true)}
    chain(78,-6,47);wheel(78,48,11,true);break
   case 7: // 蒸汽锅炉枢纽
    for(let x of [35,105,189,271])pipe(x,0,94,13)
    for(let x of [63,226,266]){
      let y=x===63?14:30
      E(x,y+16,24,16,n);E(x,y+14,21,13,s);R(x-24,y+15,48,65,n);R(x-21,y+15,42,65,s)
      for(let dx of [-18,-13,10,14])R(x+dx,y+12,3,58,dx<0?m:d)
      for(let j of [y+16,y+45,84])span(x-26,j,52,b,t)
      C(x,y+31,11,k);C(x,y+31,8,steel);L(x,y+31,x+5,y+26,u);C(x,y+31,2,d)
    }
    for(let x of [119,132,202,288])pipe(x,0,94,8)
    for(let j=0;j<12;j++)E(126+j*3,43-j*4,rnd(6,12),rnd(3,7),j<5?'#88aca4':far)
    break
   case 8: // 蒸汽巨轮动力坊
    truss(0,48,320,56,16);for(let x of [38,134,213,290])post(x,0,15,95)
    wheel(92,36,56,true,.22);wheel(39,75,19);wheel(226,35,33,false,.35)
    wheel(266,72,26,true);wheel(299,42,21);break
   case 9: // 气动压锤车间
    for(let x of [10,36,193,228,273])pipe(x,-3,89,11)
    furnace(240,88,84,60)
    post(33,-6,18,101);post(136,-6,13,100)
    span(22,4,136,s,m)
    for(let x of [72,99]){pipe(x,-9,34,13);R(x-3,27,19,7,k);R(x-1,27,15,2,t)}
    P(k,52,29,131,29,131,45,116,55,68,55,52,45)
    P(s,55,31,127,31,127,43,114,51,69,51,55,43)
    for(let j=0;j<5;j++)P(b,58+j*13,32,65+j*13,32,71+j*13,43,64+j*13,43)
    span(54,43,76,d,m);R(67,52,51,3,b);R(69,54,47,1,o)
    anvil(91,85,66);R(67,59,50,5,u);R(69,59,46,3,g);R(72,59,39,1,h)
    for(let x of [79,86,93,100]){R(x,65,4,2,b);R(x,67,2,2,u)}
    for(let x of [40,140]){R(x,6,2,77,b);R(x+2,44,1,31,o)}
    R(44,84,99,6,n);R(46,84,95,1,b)
    for(let j=0;j<24;j++){let z=rnd(0,1)?1:-1,x=92+z*rnd(17,49),y=rnd(42,63);L(x,y,x+z*rnd(1,6),y-2,[h,g,o][j%3])}
    for(let x of [18,285]){chain(x,0,55,3);lamp(x,55)}
    break
   case 10: // 巨械装配台，吊装中的两条未完工机械臂
    truss(0,12,320,12,8)
    for(let x of [85,228]){
      for(let dx of [-10,10])chain(x+dx,0,32)
      R(x-18,32,36,38,k);R(x-14,32,28,34,d);span(x-23,31,46,s,m)
      for(let j=-1;j<3;j++){let u0=x+j*9-5;R(u0,61,8,19,n);R(u0+1,63,5,13,m);R(u0,69,8,3,d)}
      span(x-22,55,44,b,t);gem(x,42,8,true)
    }
    wheel(18,47,25);wheel(295,74,31);break
   case 11: // 悬空铁水天车栈
    pool(75)
    truss(0,7,320,7,12)
    for(let x of [32,89,212,271])chain(x,14,44)
    for(let x of [60,242]){
      P(k,x-35,35,x+34,35,x+23,62,x-12,67)
      P(s,x-29,38,x+30,38,x+21,59,x-11,64)
      E(x,36,34,7,b);E(x,37,30,5,g);E(x-2,36,24,3,h)
      C(x,51,7,k);C(x,51,4,t)
      falls(x+27,37,7,81);sparks(x+26,81,10)
    }
    truss(0,80,320,71,8);break
   case 12: // 东壁重载矿轨斜道
    for(let x of [26,95,246,298])post(x,20,12,75)
    truss(-12,91,325,24,14);truss(-10,48,320,78,7,rear,far)
    for(let x of [31,66,102,187,222,257])cart(x,88-x*.198,x>120)
    for(let x of [34,196,272]){chain(x,0,22);lamp(x,25)}
    break
   case 13: // 兵刃精锻坊
    furnace(69,86,89,78);anvil(124,85,50)
    span(184,29,139,s,m);span(184,67,139,d,b)
    for(let x=199;x<302;x+=17){
      let y=rnd(8,16)
      R(x-1,y,3,20,n);R(x-3,y,7,4,b);R(x-7,y+14,15,3,t)
      P(n,x-5,y+17,x+5,y+17,x+5,58,x,70,x-5,58)
      P(steel,x-3,y+17,x,y+17,x,65,x-3,58)
      P(m,x,y+17,x+3,y+17,x+3,58,x,65)
    }
    chain(39,0,38);lamp(39,40);sparks(72,73,32);break
   case 14: // 巨型淬火水闸池
    pool(61,true);truss(0,23,320,23,8)
    for(let x of [41,85,220,264]){
      post(x-12,8,11,62);span(x-6,28,42,s,m)
      falls(x,34,24,68,true);E(x+11,69,21,3,q)
    }
    wheel(109,32,16,true);wheel(253,25,23,true);truss(0,87,320,87,8);break
   case 15: // 西翼黑曜石铁关
   case 17: { // 东翼黑曜石铁关
    let west=id===15,x=west?86:230
    for(let j=0;j<30;j++)rock(rnd(0,319),rnd(17,70),rnd(11,36),88,d,m)
    truss(0,68,320,68,11);shrine(x,91,110,85,!west)
    for(let u0 of [x-53,x+53]){chain(u0,0,42);lamp(u0,42,!west)}
    let z=320-x
    for(let dx of [-24,24]){post(z+dx-5,0,11,82);gem(z+dx,34,7,!west)}
    if(west){wheel(z,59,27,true);stairs(315,17,-5,3,15)}
    else {falls(z-10,0,21,88,true);truss(0,45,140,35,11)}
    break
   }
   case 16: // 熔岩飞瀑钢拱桥
    pool(72)
    for(let x of [18,68,93,221,247,286]){
      let y=x===68||x===247?0:rnd(10,34)
      falls(x,y,x===68?22:rnd(7,17),76)
      if(y)span(x-8,y-3,34,d,b)
      sparks(x,73,16,14)
    }
    for(let x=0;x<320;x+=15){
      let y=28+Math.pow((x-155)/18,2)
      if(y<90)R(x,y,3,92-y,n)
    }
    for(let j=0;j<309;j++){
      let y=28+Math.pow((j-155)/18,2)
      R(j,y,1,9,n);R(j,y,1,1,t);R(j,y+2,1,3,s);R(j,y+7,1,1,b)
      if(j%15===0)R(j,y+2,3,1,m)
    }
    truss(-2,68,322,68,11);span(0,65,320,s,b)
    for(let x of [29,119,197,284]){post(x-6,51,12,45);lamp(x,49)}
    break
   case 18: // 攻城巨炮铸造坪
    for(let x of [42,68,91,124])pipe(x,0,89,9)
    furnace(66,91,74,48)
    chain(189,-4,54,3);chain(269,-3,27,3)
    P(k,112,68,258,6,272,34,142,86)
    P(s,120,69,259,10,268,32,144,80)
    P(m,121,68,260,11,261,15,129,72)
    for(let z of [0,1,3,5,6]){let x=126+z*21,y=66-z*9
      P(b,x,y,x+7,y-3,x+18,y+22,x+10,y+25)
      L(x,y,x+10,y+25,t)}
    E(265,21,9,17,n);E(265,20,7,15,m);E(267,19,6,12,k)
    wheel(133,72,23,true);wheel(204,71,17,true);span(97,85,149,s,t)
    break
   case 19: // 铸魔重炉堡垒
    pool(75)
    for(let x of [34,66,94,204,242,279]){pipe(x,0,48,12);falls(x,41,9,77)}
    for(let [x,w,H] of [[33,46,46],[188,39,65],[240,78,81],[282,54,58],[92,92,74]]){
      furnace(x,86,w,H);gem(x,86-H*.77,6)
      for(let dx of [-1,1])P(k,x+dx*w*.33,89-H,x+dx*w*.46,72-H,x+dx*w*.44,107-H)
    }
    truss(0,72,320,72,10);sparks(126,49,30);sparks(237,45,40)
    break
   case 20: // 西侧黑曜石长堤
    pool(62)
    for(let j=0;j<19;j++){let x=rnd(0,320),y=rnd(30,65);rock(x,y,rnd(11,25),66-y,d,m)}
    for(let z=0;z<3;z++){let x=41+37*z;falls(x,42+z*6,9,70)}
    P(n,91,99,255,45,310,45,260,100)
    P(s,92,99,256,45,304,46,213,99)
    for(let j=0;j<8;j++){
      let x=255-j*19,y=46+j*6
      L(x,y,x+49+j*10,y,m)
      R(x,y-7-j,3+j,9+j,k);R(x,y-7-j,3+j,1,t)
    }
    for(let x of [14,50,268,307])rock(x,rnd(48,73),31,53,k,d)
    break
   case 21: // 秘纹充能车间
    for(let x of [38,90,221,273]){
      post(x-12,0,25,98)
      for(let y of [14,67,74])span(x-18,y,37,b,t)
      E(x,44,15,22,n);E(x,44,12,18,a);E(x,44,10,16,s)
      gem(x,44,12,true);sparks(x,52,13,7,true)
    }
    for(let y of [34,48])for(let x=90;x<219;x+=8){let dy=rnd(-5,4);L(x,y,x+5,y+dy,a);L(x+5,y+dy,x+8,y,q)}
    break
   case 22: // 炽核守卫铁庭
    for(let x of [22,69,118,190,237,284]){
      post(x-14,0,28,94)
      P(k,x-13,8,x+13,8,x+13,57,x,69,x-13,57)
      P(u,x-11,10,x+11,10,x+11,55,x,65,x-11,55)
      L(x-9,12,x-9,54,t);L(x+9,12,x+9,54,t)
      gem(x,38,7);span(x-16,7,33,b,t)
    }
    for(let x of [43,264]){furnace(x,90,48,38);sparks(x,52,21)}
    break
   case 23: // 熔海齿轮断桥
    pool(55);falls(182,13,6,55);falls(44,0,13,55)
    for(let x of [54,90,205,272])rock(x,rnd(38,58),25,24,rear,d)
    wheel(76,52,44,true,.32);wheel(23,10,30);wheel(277,51,39,false,.31)
    truss(0,46,103,66,13,n,s);truss(320,43,215,44,15,n,s)
    for(let j=0;j<4;j++)L(102,65+j,123,81+j,j?d:t)
    for(let x of [31,209,225,288])chain(x,-10,x===209?31:51,2)
    wheel(211,78,20,true);sparks(137,83,43);sparks(193,81,26)
    for(let x of [17,117,178,281]){let y=rnd(54,76);P(n,x,y,x+3,y,x+11,93,x-4,93);L(x,y,x+3,y,t)}
    break
   case 24: { // 深渊炽核古祭坛
    pool(79)
    for(let x of [18,49,187,215,279,297])falls(x,0,rnd(5,12),84)
    for(let x of [34,157,225,275])rock(x,47,39,52,rear,smoke)
    let X=104,Y=37
    for(let dx of [-1,1])for(let j=0;j<3;j++){
      let l=X+dx*(40+j*11),r=X+dx*(50+j*11)
      P(k,l,64,l,30+j*5,r,8+j*4,r,79)
      L(l,35+j*5,r,8+j*4,t)
    }
    C(X,Y,36,u);C(X,Y,33,o);C(X,Y,31,n)
    for(let j=0;j<12;j++){
      let f=j*Math.PI/6
      let polar=(r,ang)=>[X+r*Math.cos(ang),Y+r*Math.sin(ang)]
      P(b,...polar(30,f-.2),...polar(36,f-.15),...polar(36,f+.15),...polar(30,f+.2))
      L(...polar(31,f-.13),...polar(31,f+.13),t)
      L(...polar(24,f),...polar(27,f),g)
    }
    C(X,Y,21,u);C(X,Y,18,o);C(X,Y,15,g)
    P(h,89,35,102,24,113,26,117,42,104,51)
    P('#fff6cf',96,32,106,25,113,32,105,44,98,43)
    for(let dx of [-1,1])for(let j=0;j<4;j++){
      let l=X+dx*(37+j*3),r=l+dx*8
      L(l,46+j*6,r,24+j*3,b);L(l+dx,46+j*6,r+dx,24+j*3,s)
    }
    for(let r=0;r<4;r++){
      let x=208+r*18
      L(257,70,x,41+r*3,b);L(257,70,x-4,58,m)
    }
    for(let j=0;j<4;j++)span(61-j*9,68+j*5,87+j*18,j%2?d:s,t)
    for(let x of [29,183,240,279]){
      post(x-7,40,15,54);gem(x,43,6)
      P(o,x-7,34,x-9,16,x-2,25,x+4,7,x+8,29,x+6,34)
      P(g,x-4,34,x,21,x+5,33);R(x-1,29,3,6,h)
    }
    sparks(115,67,57,53);sparks(253,65,48,37)
    break
   }
   case 25: // 秘锻玄金密库
    for(let x of [4,55,186,237,288]){
      post(x,-7,13,100)
      for(let y of [20,40,60]){
        span(x+9,y,47,b,t)
        for(let z=0;z<6;z++){let h0=rnd(2,5);for(let r=0;r<h0;r++){
          let l=x+14+z*6
          R(l,y-r*3-3,5,3,b);R(l+1,y-r*3-3,4,1,rnd(0,1)?g:t)
        }}
      }
    }
    C(101,44,45,k);C(101,44,41,b);C(101,44,39,s);C(101,44,34,d)
    wheel(101,44,37,true,.39);gem(101,44,11,true)
    for(let x of [202,236,282]){
      let y=rnd(71,83)
      R(x-22,y-15,44,18,k);R(x-19,y-12,38,13,b);span(x-22,y-10,44,s,t)
      for(let z=0;z<36;z++){
       let dx=rnd(-17,17),dy=y-12-rnd(0,13-Math.floor(Math.abs(dx)*.5))
       R(x+dx,dy,4,2,[t,g,h][rnd(0,2)])
      }
      gem(x,y-5,3,true)
    }
    break
  }
  // Different sill shapes distinguish the open shafts from masonry chambers.
  const shaft=[2,3,5,6,11,12,16,20,23].includes(id)
  const vault=[0,10,15,17,19,21,22,24,25].includes(id)
  for(let dir of [-1,1]){
    let x=dir===1?0:319
    if(vault){
      post(dir>0?-7:306,-5,21,100,n,s)
      for(let j=0;j<3;j++)span(dir>0?-2:304,6+j*6,18,d,b)
      P(k,x,0,x+dir*(26+id%16),0,x+dir*9,39,x,39)
      L(x+dir*(26+id%16),0,x+dir*10,38,b)
      gem(x+dir*7,61,5,id===21||id===17)
    }else if(shaft && id!==5 && id!==20){
      chain(x+dir*6,-7,92,4,k,s)
      P(n,x,0,x+dir*40,0,x+dir*4,13)
      if(id===16||id===23)wheel(x,89,29)
    }else{
      let w=rnd(16,45)
      P(k,x,0,x+dir*w,0,x+dir*17,13,x+dir*9,28,x+dir*12,55,x+dir*19,91,x,100)
      P(d,x+dir*(w-7),0,x+dir*(w-3),0,x+dir*12,18,x+dir*9,40,x+dir*5,25)
      for(let y of [42,58,71])rock(x+dir*5,y,18,28,n,d)
    }
  }
  p.layer('ground')
  const r0=[0,5,14,15,17,20,21,22,24,25].includes(id)
  const rim=hot?b:id===14||id===5||id===21?a:m
  R(0,91,320,89,n)
  R(0,91,320,1,rim)
  let lines=[92,96,102,110,121,136,155,181]
  const lights=[[92],[75,256],[76],[116],[98,233],[22,139,235],[81,221],[55,222],[102,221],
     [88,240],[94,230],[55,249],[57,253],[56,119],[48,114,212,270],[87,237],[65,111,256],[92,221],
     [59,270],[62,205,251],[57,93],[63,235],[59,264],[96,153,209],[102,237],[73,204,279]][id]
  const lightColor=[0,4,5,10,14,17,21].includes(id)?a:hot?o:t
  for(let j=0;j<lines.length-1;j++){
    let y=lines[j],v=lines[j+1],step=r0?27:shaft?32:44
    for(let z=-7;z<=7;z++){
      let pos=(z,yy)=>160+(z+(r0?(j%2)*.5:0))*step*(yy-37)/67
      let l=pos(z,y),r=pos(z+1,y),L0=pos(z,v),R0=pos(z+1,v)
      // Two slab tones and discrete pools of reflected light, never a blur.
      let c=mix(s,d,rnd(1,2)*.31)
      c=mix(c,k,Math.min(6,Math.round(j*.52+Math.abs(l+r-320)/140))/8)
      let dx=Math.min(...lights.map(x=>Math.abs((l+r)/2-x)))
      c=mix(c,lightColor,Math.round(Math.max(0,1-dx/37)*Math.max(0,2-.3*j))*.11)
      P(c,l+1,y,r-1,y,R0-1,v-2,L0+1,v-2)
      L(l+1,y,r-1,y,mix(c,rim,j<4?.43:.28))
      L(l+1,y,L0+1,v-2,mix(c,m,.2))
      if(!r0){
        R(l+3,y+2,2,1,mix(c,m,.38));R(r-4,y+2,1,1,mix(c,m,.49))
      }else if(j>2&&rnd(0,1)){
        L(l+3,y+1,l+9,y+3,d);L(l+9,y+3,l+7,y+5,n)
      }
    }
  }
  for(let x of lights)for(let j=0;j<20;j++){
    let y=92+rnd(0,38),f=Math.floor((y-92)/6)
    R(x+rnd(-14,11),y,rnd(2,12),1,mix(s,lightColor,Math.max(.04,.56-f*.09)))
  }
  if(!r0){
    for(let y of [94,120,140]){
      R(0,y,320,3,n);R(0,y,320,1,mix(rim,d,.51))
      for(let x=3;x<320;x+=15)R(x,y+2,3,1,s)
    }
  }
  if(shaft||id===1||id===9||id===19){
    let y=shaft?120:132
    for(let x of [7,67,197,257]){
      P(k,x,y,x+50,y,x+52,y+8,x-4,y+8)
      L(x-3,y+8,x+52,y+8,s);L(x,y,x+48,y,rim)
      for(let j=0;j<13;j++){
        let l=x+j*4
        L(l,y+1,l-3,y+7,s);L(l+1,y+1,l-2,y+7,d)
        if(j%5===0)R(l+1,y+3,1,2,rim)
      }
    }
  }
  for(let dir of [-1,1]){
    let x=dir===1?0:319
    for(let z=0;z<2;z++){
      let offset=[11,0,-19,-39,20][id%5]
      let l=x+dir*(80+offset+12*z),r=x+dir*(1+offset+12*z)
      P(k,l,92,l+dir*4,92,r+dir*9,165,r,165)
      L(l+dir,92,r+dir,165,mix(rim,d,.48))
      if(z===1)L(l+dir*3,92,r+dir*4,165,s)
    }
    for(let v=0;v<8;v++){
      let y=106+v*6
      rock(x+dir*rnd(0,6+v*4),y,rnd(8,20),rnd(11,23),k,v<4?d:n)
    }
    P(k,x,135,x+dir*59,170,x+dir*93,179,x,179)
    if(id%4===1||id===23)wheel(x+dir*6,166,27,false,.32)
    if(vault||id===16){
      P(d,x,110,x+dir*12,120,x+dir*41,179,x,179)
      L(x+dir*12,120,x+dir*41,179,rim)
      for(let j=0;j<5;j++)R(x+dir*(12+j*5),123+j*11,2,2,b)
    }
  }
  if(id===24||id===21||id===22||id===25){
    for(let j=0;j<4;j++)E(160,128,63-4*j,12-j*2,[b,n,rim,d][j])
    for(let x of [119,131,189,201])R(x,127,4,2,b)
    P(rim,132,128,160,123,188,128,160,133);P(d,141,128,160,125,179,128,160,131)
    if(id===24||id===25){
      E(160,128,12,3,b);E(160,128,9,2,id===24?o:a)
      for(let j=0;j<18;j++){let ang=j*Math.PI/9;R(159+57*Math.cos(ang),128+9*Math.sin(ang),3,1,t)}
    }
  }
  for(let j=0;j<25;j++){
    let x=rnd(5,313);if((x>120&&x<189)||x<21||x>292){
      let y=rnd(90,141)
      R(x,y,rnd(1,4),1,mix(hot?o:t,d,.48))
    }
  }
}
