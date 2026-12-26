// Original campaign sprites, isolated onto articulated layers. Each motion track
// has eight keyed poses: breathe, strike, stagger. All coordinates below are
// local to the original sprite. No resampling across the atlas frame borders.
'use strict'
const {PNG} = require('pngjs')
const fs = require('fs'), path = require('path')
const root = path.resolve(__dirname, '../..')
const output = path.join(root, 'out/lan/pixelqa/motion')
const ink=0x26151b, black=0x180f13, tan=0x946040, leather=0x562f26, amber=0xf7ac46, gold=0xffed98
const olive=0x52602b, lime=0xb2c765, green=0x849343, wine=0x641220
const D = Math.PI / 180, W=192
const plus=(v,x=0,y=0)=>[v[0]+x,v[1]+y]
const point=(v,a,r)=>plus(v,r*Math.cos(D*a),r*Math.sin(D*a))
const between=(a,b,t)=>[a[0]+t*(b[0]-a[0]),a[1]+t*(b[1]-a[1])]
const rad=(v,a)=>[v[0]*Math.cos(a)-v[1]*Math.sin(a),v[0]*Math.sin(a)+v[1]*Math.cos(a)]
function inside(x,y,v){
  let hit=false
  for(let j=0,k=v.length-2;j<v.length;k=j,j+=2){
    const x1=v[j],y1=v[j+1],x2=v[k],y2=v[k+1]
    if((y1>y)!=(y2>y)&&x<(x2-x1)*(y-y1)/(y2-y1)+x1)hit=!hit
  }
  return hit
}
// Masks use the outer pixel edges. First matching part owns each original pixel.
const masks={
  RAIDER:{
    head:[0,0,84,0,84,19,62,19,56,23,49,30,44,30,39,31,35,34,29,33,25,23,0,20],
    weapon:[0,21,24,31,26,42,26,49,30,54,30,58,18,58,0,47],
    arm:[22,32,37,33,40,39,36,43,34,50,30,52,24,51,21,46],
    shield:[58,38,62,35,67,33,74,34,84,36,84,67,64,65,58,60,55,54,54,46],
    left:[0,45,31,46,39,48,40,57,34,67,34,80,0,80],
    right:[53,56,70,59,84,65,84,81,50,81,53,67],
    tail:[43,59,55,52,52,66,46,76,39,75,38,65],
    scarf:[53,25,69,19,83,18,84,35,70,33,62,32,56,34],
  },
  THROWER:{
    bottle:[43,-1,60,-1,54,8,51,10,51,14,48,16,43,15],
    arm:[38,-1,61,-1,57,17,49,30,40,32,43,22],
    basket:[50,21,68,18,79,39,65,56,48,55,45,52,44,38,46,31],
    head:[8,13,41,11,46,27,39,29,35,37,34,46,30,44,26,42,17,41],
    claw:[10,39,31,39,30,48,23,55,10,55],
    left:[0,44,27,49,35,50,35,60,28,70,31,81,0,81],
    right:[44,54,52,55,65,70,65,81,45,81,43,68,40,60],
    tail:[36,50,43,53,38,70,31,63],
  },
  HORN:{
    banner:[53,44,59,12,70,11,90,12,90,49,75,49,62,42],
    pole:[46,63,56,3,66,2,55,51,51,72,48,65],
    horn:[0,28,28,37,30,55,25,56,20,57,0,52],
    arm:[17,50,27,55,30,59,37,60,40,64,35,67,27,67,18,60],
    head:[30,31,50,35,51,52,45,52,37,55,30,56],
    left:[0,66,34,68,36,76,31,86,31,93,0,93],
    right:[44,72,52,73,61,91,61,93,47,93,45,84,43,80],
    tail:[35,71,45,70,46,83,38,89,34,81],
  },
  SPIDER:{
    abdomen:[48,30,55,16,67,11,79,13,92,22,92,38,86,45,76,47,68,53,58,54,52,48,50,39],
    head:[8,42,17,38,21,36,32,41,41,46,42,52,36,58,24,56,14,55,10,51],
    neck:[21,37,31,30,45,26,52,26,55,44,46,49,31,54],
  }
}
function separate(type,src){
  const parts={}
  for(let key of [...Object.keys(masks[type]),'body'])parts[key]=new Set()
  for(let j=0;j<src.width*src.height;j++){
    if(!src.data[j*4+3])continue
    let u=j%src.width,v=Math.floor(j/src.width)
    let key=Object.keys(masks[type]).find(k=>inside(u+.5,v+.5,masks[type][k]))||'body'
    if(type==='HORN'&&key==='body'){
      if(v>77)key=u<35?'left':u>44?'right':'tail'
      if(u<27)key='arm'
    }
    if(type==='RAIDER'&&key==='body'&&u>68)key='scarf'
    parts[key].add(j)
  }
  return parts
}
function frame(type,src,parts,atlas,row,f){
  let ox=96-src.width/2,oy=160-src.height,clipped=0
  const idle=row===0,act=row===1,hurt=row===2
  const at=(...v)=>v[f],breath=idle?at(0,-1,-2,-3,-2,-1,0,1):0
  const recoil=hurt?at(5,12,10,7,3,-1,-1,0):0
  const bob=hurt?at(-1,-4,-3,-1,2,4,2,0):0
  const tilt=hurt?at(7,21,18,10,3,-5,-3,0):0
  const tw=idle?at(0,-1,-2,-1,0,1,2,1):0
  function put(x,y,c){
    x=Math.round(x)+ox;y=Math.round(y)+oy
    if(x<0||y<0||x>=W||y>=W){clipped++;return}
    let offset=((row*W+y)*atlas.width+f*W+x)*4
    atlas.data.writeUInt32BE(c*256+255,offset)
  }
  function line(v,w,c,t=0){
    const n=Math.max(1,Math.ceil(Math.hypot(w[0]-v[0],w[1]-v[1])))
    for(let j=0;j<=n;j++){const [x,y]=between(v,w,j/n);if(t)dot([x,y],t,c);else put(x,y,c)}
  }
  function dot(v,r,c){
    for(let y=-r;y<=r;y++)for(let x=-r;x<=r;x++)if(x*x+y*y<=r*r+r*.25)put(v[0]+x,v[1]+y,c)
  }
  function poly(c,...vs){
    let u=vs.map(v=>v[0]),v=vs.map(v=>v[1]),list=vs.flat()
    for(let y=Math.floor(Math.min(...v));y<=Math.max(...v);y++)
      for(let x=Math.floor(Math.min(...u));x<=Math.max(...u);x++)if(inside(x,y,list))put(x,y,c)
    for(let j=0;j<vs.length;j++)line(vs[j],vs[(j+1)%vs.length],c)
  }
  function stroke(a,b,r,s,c){
    let u=Math.atan2(b[1]-a[1],b[0]-a[0])/D
    poly(c,point(a,u-90,r),point(b,u-90,s),point(b,u+90,s),point(a,u+90,r))
  }
  // Rotation is local to each hinge. Use inverse nearest sampling so small
  // pieces never disintegrate into speckles when turned by 45 degrees.
  function pose(key,pivot,end,angle=0,warp=null){
    const matrix=(x,y)=>{
      const [u,v]=rad([x-pivot[0],y-pivot[1]],angle*D)
      return plus(end,u,v)
    }
    const corners=[[0,0],[src.width,0],[src.width,src.height],[0,src.height]].map(v=>matrix(...v))
    const xs=corners.map(v=>v[0]),ys=corners.map(v=>v[1]),pad=warp?16:1
    const sin=Math.sin(angle*D),cos=Math.cos(angle*D)
    const x0=Math.floor(Math.min(...xs))-pad,x1=Math.ceil(Math.max(...xs))+pad
    const y0=Math.floor(Math.min(...ys))-pad,y1=Math.ceil(Math.max(...ys))+pad
    for(let y=y0;y<y1;y++)for(let x=x0;x<x1;x++){
      let u=(x-end[0])*cos+(y-end[1])*sin+pivot[0]
      let v=(y-end[1])*cos-(x-end[0])*sin+pivot[1]
      if(warp)[u,v]=warp(u,v)
      u=Math.round(u);v=Math.round(v)
      if(u<0||v<0||u>=src.width||v>=src.height)continue
      let j=u+v*src.width
      if(parts[key].has(j))put(x,y,src.data.readUInt32BE(j*4)>>>8)
    }
    return matrix
  }
  function joint(v,r=4){
    dot(v,r,ink);dot(plus(v,-1,-1),r-1,leather)
    line(plus(v,-2,-2),plus(v,1,-2),tan)
  }
  function arm(A,B,C,skin=false){
    line(A,B,black,5);line(B,C,black,4)
    line(A,B,skin?olive:leather,4);line(B,C,skin?olive:leather,3)
    line(plus(A,-1,-1),plus(B,-1,-1),skin?green:tan,2)
    line(plus(B,-1,-1),plus(C,-1,-1),skin?green:tan,1)
    line(plus(B,-2,-2),plus(between(B,C,.55),-2,-2),skin?lime:0xbe8961)
    joint(B,4)
    for(let j=0;j<2;j++){
      let v=between(B,C,.5+j*.21),angle=Math.atan2(B[1]-C[1],B[0]-C[0])/D
      line(point(v,angle-90,3),point(v,angle+90,3),j?black:leather,1)
      line(point(v,angle-90,1),point(v,angle+90,3),j?tan:0xab6c45)
    }
  }
  function legs(dx,dy,top,foot,knees,spread=0){
    for(let j of [0,1]){
      let sign=j?1:-1,knee=knees[j],toe=spread*sign
      // Flex at the knee, keep the toe grounded. The knee follows less of
      // the hip than the thigh, with a separate lateral bend under load.
      const K=foot-13
      const bend=dx*.45+sign*dy*.65
      let hip=[knee-sign*6+dx,top+dy],joint=[knee+bend,K+dy*.4]
      line(hip,joint,ink,5);line(hip,joint,leather,3)
      pose(j?'right':'left',[0,0],[0,0],0,(x,y)=>{
        let r=Math.max(0,Math.min(1,(y-top)/(K-top)))
        let z=Math.max(0,Math.min(1,(y-K)/(foot-K)))
        return [x-(dx*(1-r)+bend*r)*(1-z)-toe*z,y-dy*(1-.6*r)*(1-z)]
      })
    }
  }
  function twinkle(v,size,c){
    line(plus(v,0,-size),plus(v,0,size),c);line(plus(v,-size+1,0),plus(v,size-1,0),c)
    dot(v,1,0xfffcd1)
  }
  function arc(v,r,a,b,width,c){
    let prev=point(v,a,r)
    for(let j=1;j<=70;j++){
      let angle=a+(b-a)*j/70,z=Math.sin(Math.PI*j/70)*width
      let next=point(v,angle,r)
      line(prev,next,c,Math.floor(z))
      prev=next
    }
  }
  function hitFlare(v){
    if(!hurt||f>3)return
    for(let j=0;j<7;j++){
      let angle=136+17*j,r=f*8+7+j%2*3
      line(point(v,angle,r),point(v,angle,r+[4,11,6,2][f]),j%2?amber:gold,f===1&&j%2?1:0)
    }
    if(f===1)twinkle(v,5,0xffdf90)
  }

  if(type==='RAIDER'){
    const dx=act?at(3,8,0,-13,-14,-9,-3,0):recoil*.36
    const dy=act?at(1,4,-2,3,5,4,2,0):bob*.5+breath*.45
    const turn=act?at(6,14,-4,-17,-13,-8,-3,0):tilt+tw*.6
    const center=[46+dx,53+dy],local=(x,y)=>plus(center,...rad([x-46,y-53],turn*D))
    legs(dx,dy,53,80,[29,62],act?at(0,1,5,9,9,5,2,0):0)
    const wrist=act?[[20,41],[26,32],[4,28],[-6,44],[3,54],[12,55],[19,51],[22,48]][f]:
      [22+recoil*.85-tw,48+breath*1.4+recoil*.4]
    const elbow=act?[[31,46],[35,42],[23,39],[11,43],[15,50],[24,51],[29,50],[31,48]][f]:
      [31+recoil*.74,48+breath+recoil*.26]
    let Wangle=act?at(17,32,26,-41,-73,-39,-10,0):tw*2.5-tilt*1.7
    arm(local(36,37),elbow,wrist)
    let sh=plus(local(66,47),act?at(-3,-6,1,6,2,-3,-3,0):tw,act?at(-4,-8,-6,-3,1,2,1,0):breath*.55)
    let backElbow=plus(between(local(51,40),sh,.42),0,4)
    arm(local(50,38),backElbow,sh)
    joint(plus(local(36,36),0,1),6)
    line(local(31,36),local(38,34),tan)
    line(local(32,37),local(36,36),0xd79f70)
    pose('scarf',[55,30],local(55,30),turn+(act?at(-5,12,-16,-23,4,12,7,0):tw*2))
    line(local(43,56),local(46,34),leather,7)
    line(local(43,56),local(55,56),wine,4)
    line(local(52,43),local(45,27),wine,6)
    pose('tail',[46,56],local(46,56),turn+(act?at(4,14,21,42,31,7,-7,0):tw*2-tilt))
    pose('body',[46,53],center,turn)
    pose('head',[42,30],plus(local(42,30),0,breath*.6+bob*.5),turn+(act?at(-5,-10,-4,9,5,2,0,0):tw+tilt*.3))

    pose('shield',[66,47],sh,turn*.3+(act?at(2,14,13,-16,-23,-7,2,0):tw*2))
    if(act&&f>=2&&f<=4){
      let a0=[0,0,227,181,142][f],b0=[0,0,281,273,203][f]
      arc(wrist,36,a0,b0,3,0xb0542a);arc(wrist,37,a0,b0-6,2,0xffb34e)
      arc(wrist,38,a0+1,b0-12,1,0xfff2c4)
      if(f===3){arc(wrist,41,185,240,1,0xffeb9e);twinkle(plus(wrist,-35,-7),5,gold)}
    }
    dot(wrist,4,olive)
    pose('weapon',[22,48],wrist,Wangle)
    hitFlare(local(30,25))
  }
  if(type==='HORN'){
    const dx=act?at(0,5,2,-5,-6,-4,-2,0):recoil*.35
    const dy=act?at(1,4,2,-2,-2,0,1,0):bob*.55+breath*.35
    const angle=act?at(5,9,2,-8,-8,-4,0,0):tilt*.78+tw*.5
    const center=[40+dx,70+dy],local=(x,y)=>plus(center,...rad([x-40,y-70],angle*D))
    let mouth=plus(local(30,53),0,breath*.6+(act?at(0,2,-1,-4,-3,-2,0,0):0))
    legs(dx,dy,72,92,[26,52],act?at(0,0,2,3,3,1,0,0):0)
    let pole=local(50,65)
    let incline=act?at(5,7,0,-8,-13,-9,-4,0):-tw*.9+tilt*.42
    let mount=plus(pole,...rad([9,-46],incline*D))
    let billow=act?at(-1,-2,3,7,9,6,3,0):tw+recoil*.36
    pose('banner',[59,19],mount,incline*.6,(x,y)=>{
      let t=Math.max(0,(x-56)/33)
      return [x-Math.round(t*billow*.35),y+Math.round(t*(billow+Math.sin(6*t-(idle||f!==7?f:0)*.785)*2.2))]
    })
    line(plus(pole,...rad([10,-57],incline*D)),pole,leather,2)
    pose('pole',[50,65],pole,incline)
    pose('tail',[40,73],local(40,73),-tw*3+billow*2)
    line(local(40,62),local(40,49),wine,6)
    pose('body',[40,70],center,angle)
    pose('head',[30,53],mouth,angle+tilt*.32+(act?at(-3,-10,2,10,10,7,2,0):tw))
    let raise=act?at(-10,-20,9,26,24,18,7,0):tw*1.6-tilt*1.6
    let hand=plus(mouth,...rad([-9,2],raise*D)),elbow=plus(mouth,...rad([0,10],raise*D))
    arm(local(40,61),elbow,hand)
    joint(local(40,61),5)
    pose('arm',[21,55],hand,raise*.5)
    let brass=pose('horn',[30,53],mouth,raise)
    if(act&&f>1&&f<7){
      let o=brass(5,41)
      for(let j=0;j<2;j++){
        let r=(f-2)*8+7-9*j
        if(r<3)continue
        let center=204+raise
        arc(o,r,center-39,center+33,2,j?0xeb863e:0xffce60)
        arc(o,r-1,center-36,center+29,1,0xfff6c4)
        if(f===3||f===4)twinkle(point(o,center-26,r+3),3,gold)
      }
      for(let j=-1;j<2;j++)line(point(o,196+raise+j*20,7),point(o,196+raise+j*20,11+f),amber)
    }
    hitFlare(local(30,48))
  }

  if(type==='THROWER'){
    let dx=act?at(4,7,1,-10,-9,-6,-3,0):recoil*.35
    let dy=act?at(1,3,-2,2,4,3,1,0):breath*.45+bob*.6
    let angle=act?at(6,15,-5,-19,-21,-11,-4,0):tilt+tw*.5
    let center=[39+dx,51+dy],local=(x,y)=>plus(center,...rad([x-39,y-51],angle*D))
    legs(dx,dy,54,80,[25,51],act?at(0,1,4,7,6,4,1,0):0)
    let basket=plus(local(48,40),tw,breath*.6)
    line(local(40,36),basket,leather,8)
    pose('basket',[48,40],basket,angle*.6-(act?at(0,7,5,9,3,-3,-3,0):tw*2))
    pose('tail',[38,53],local(38,53),-angle*1.25+tw*3)
    let elbow=act?[[55,23],[68,30],[37,14],[14,26],[15,37],[40,40],[46,29],[48,24]][f]:
      [48+recoil+tw,24+breath]
    let grip=act?[[63,10],[79,19],[23,6],[-3,22],[0,38],[52,34],[57,21],[53,12]][f]:
      [53+recoil*1.45+tw,12+breath*1.6+tilt*.43]
    let shoulder=local(41,32)
    arm(shoulder,elbow,grip,true)
    line(local(36,32),local(37,47),leather,7)
    pose('body',[39,51],center,angle)
    let paw=act?[[19,48],[17,42],[11,47],[16,55],[21,57],[14,52],[15,47],[19,47]][f]:
      [19+recoil*.75+tw,47+breath+tilt*.28]
    line(local(30,38),paw,ink,3);line(local(30,38),paw,green,2)
    pose('claw',[19,47],paw,tw*3+(act?at(1,25,1,-31,-36,-15,4,0):-tilt))
    pose('head',[34,34],plus(local(34,34),0,breath*.7+bob*.7),angle+(act?at(0,-4,-3,7,11,6,0,0):tilt*.4+tw))
    // The open hand must remain visible as the vial leaves it. The fingers
    // open on release, curl into the basket and grasp a fresh bottle.
    let open=act&&f>=3&&f<6
    if(open){
      for(let j=-1;j<=1;j++){
        let end=plus(grip,-5+Math.abs(j),j*4)
        line(grip,end,ink,1);line(grip,end,lime)
      }
    }
    dot(grip,4,ink);dot(grip,3,olive)
    if(!open||f===3){
      let bottle=f===3&&act?[-32,21]:plus(grip,-3,-3)
      let v=act?at(22,48,-48,-139,0,0,-8,0):tw*2+tilt
      if(act&&f===3){
        for(let j=0;j<3;j++){
          let c=plus(bottle,6+j*5,-j*2)
          line(c,plus(c,12+j*2,-6+j),[0xdfffa2,0x83da55,0x4a9737][j])
          dot(plus(bottle,12+j*9,3-j*5),1,0xc2f866)
        }
      }
      pose('bottle',[50,9],bottle,v)
      if(!open){
        for(let j=0;j<3;j++)line(plus(grip,0,j-2),plus(grip,2,j-3),j===1?olive:lime)
      }
      if(act&&f===3)twinkle(plus(bottle,-7,-3),4,0xecffb7)
    }else if(f===4||f===5){
      let origin=[-37,26]
      for(let j=0;j<10;j++){
        let angle=-102+j*20
        let v=point(origin,angle,5+(f-4)*11+j%4)
        line(v,point(v,angle,4+j%6),j%2?0xbaf26b:0x40af62,f===4?1:0)
        dot(plus(v,1,(f-4)*7),j%2+1,0x97d547)
      }
    }
    hitFlare(local(21,27))
  }
  if(type==='SPIDER'){
    const dx=act?at(5,11,-7,-28,-22,-9,-3,0):recoil
    const dy=act?at(3,7,-8,-9,-1,4,1,0):bob+breath
    const tiltBody=act?at(-5,-9,5,-13,-15,-5,4,0):tilt*.7+tw
    const face=[29+dx,46+dy],abd=[68+dx*.72,34+dy*.64+tw]
    const dark=0x260f20,plum=0x522345,violet=0x78366b,silk=0xaa568e,flash=0xde84c8
    function leg(which,anchor,knee,joint,foot,far){
      const sign=foot[0]>anchor[0]?1:-1
      const load=idle||f===7?Math.sin((idle?f:0)*.785+which*1.2)*1.7:0
      const launched=act?at(0,1,6,7,3,0,0,0):0
      const block=hurt?at(0,4,4,3,0,0,0,0):0
      let a=plus(anchor,dx*(which<4?.9:.75),dy*.8)
      let b=plus(knee,dx*.85-sign*load+sign*(launched+block),dy*1.15+load)
      let c=plus(joint,dx*.9+sign*(launched+block),dy*.8+load*.5)
      let d=plus(foot,act?dx*.86+sign*launched:recoil*.35,
            -launched*(sign===-1?1.9:.6)-block*(which%2))
      const P=far?0x3b1a32:plum,U=far?0x632751:violet,H=far?0x9a487d:silk
      for(let z=0;z<3;z++){
        let from=[a,b,c][z],to=[b,c,d][z]
        const r=[5,4,3][z],s=[4,3,0][z]
        stroke(from,to,r,s,black);stroke(from,to,r-1,Math.max(0,s-1),P)
        stroke(plus(from,-1,-1),plus(between(from,to,.7),-1,-1),r-2,1,U)
        line(plus(from,-1,-2),plus(between(from,to,.4),-1,-2),H)
      }
      dot(b,4,dark);dot(b,3,U);line(plus(b,-2,-2),plus(b,1,-3),H)
      dot(c,3,dark);dot(plus(c,0,-1),2,U);line(plus(c,-2,-2),plus(c,1,-3),H)
      if(!far){put(b[0]-1,b[1]-2,flash);put(c[0]-1,c[1]-2,flash)}
    }
    leg(0,[29,41],[24,24],[12,36],[3,53],true)
    leg(1,[36,38],[39,20],[32,43],[25,64],true)
    leg(2,[43,36],[51,20],[62,41],[67,66],true)
    // Repaint the belly under the old crossed legs before placing the new coxa.
    line(face,abd,dark,10);dot(abd,20,dark)
    pose('abdomen',[68,34],abd,tiltBody)
    stroke(plus(abd,-12,-2),plus(abd,10,12),6,4,0x36182f)
    line(plus(abd,-15,0),plus(abd,1,12),dark,5)
    let neck=between(face,abd,.33)
    dot(neck,12,dark)
    pose('neck',[40,39],neck,tiltBody*.5)
    pose('head',[29,46],face,tiltBody*.65)
    let jaw=plus(face,-17,4)
    dot(plus(jaw,4,0),7,dark)
    for(let j=0;j<2;j++){
      let v=plus(jaw,6*j,0),opening=act?at(0,2,5,2,-1,1,0,0):tw*.4
      let knuckle=plus(v,-4-opening,4),tip=plus(v,-6-opening*1.7,10-opening)
      stroke(v,knuckle,3,2,black);stroke(knuckle,tip,3,0,black)
      stroke(v,knuckle,2,1,0xae6e2f);stroke(knuckle,tip,2,0,0xeed050)
      line(plus(knuckle,-1,-1),plus(knuckle,-2,2),0xffef9a)
    }
    for(let j=0;j<4;j++){
      let x=face[0]-17+j*2,y=face[1]-(j%2)*3
      dot([x,y],j===2?2:1,amber);put(x,y-1,gold)
    }
    if(act&&f>1&&f<6){
      let v=plus(jaw,-5,5)
      for(let j=0;j<6;j++){
        let angle=156+9*j
        let start=point(v,angle,(f-2)*5+j%3)
        let end=point(start,angle,3+j%3)
        line(start,end,0x6fb02a,1);dot(end,1,0xc5f762)
      }
      if(f===3)twinkle(plus(v,-13,3),5,0xd5ff8c)
    }
    leg(4,[23,46],[13,32],[5,44],[1,66],false)
    leg(5,[32,45],[29,38],[22,54],[13,70],false)
    leg(6,[35,48],[43,36],[51,51],[46,71],false)
    leg(7,[52,46],[62,35],[72,47],[75,70],false)
    // The rearmost visible leg reaches back from the abdomen.
    leg(8,[72,49],[81,44],[88,54],[92,68],true)
    hitFlare(plus(face,-12,-5))
  }
  if(clipped)throw Error(type+' clipped '+clipped+' at '+row+'/'+f)
  // A diagonal cast through an isolated contour tip can leave a detached
  // one-pixel sliver. Trim those without erasing the intentional arc particles.
  {
    let stride=atlas.width,offset=row*W*stride+f*W
    let opaque=j=>atlas.data[j*4+3]!==0
    let visited=new Set()
    for(let y=1;y<W-1;y++)for(let x=1;x<W-1;x++){
      let index=offset+y*stride+x
      if(!opaque(index)||visited.has(index))continue
      let group=[index]
      visited.add(index)
      for(let k=0;k<group.length;k++){
        for(let dy=-1;dy<=1;dy++)for(let dx=-1;dx<=1;dx++){
          let j=group[k]+dy*stride+dx
          if(opaque(j)&&!visited.has(j)){visited.add(j);group.push(j)}
        }
      }
      if(group.length<=2)for(let j of group)atlas.data.writeUInt32BE(0,j*4)
    }
  }
}
fs.mkdirSync(output,{recursive:true})
for(let type of Object.keys(masks)){
  const name='VALLEY_'+type+'.png'
  let src=PNG.sync.read(fs.readFileSync(path.join(root,'assets/battle2d/actors',name)))
  let atlas=new PNG({width:W*8,height:W*3}),parts=separate(type,src)
  for(let row=0;row<3;row++)for(let f=0;f<8;f++)frame(type,src,parts,atlas,row,f)
  fs.writeFileSync(path.join(output,name),PNG.sync.write(atlas))
  console.log('24 frames',name)
}
