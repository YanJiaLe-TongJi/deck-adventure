// Snow pass cast. Rebuild the five originals with node art/battle2d/snow-enemies.cjs (pngjs).
// Each pose is rasterized on the final pixel grid, with a fixed root at (96,160).
// Piskel v2 strips can be imported directly, one project per action.
// Pass --check to compare a fresh rasterization against the checked-in artwork.
'use strict'
const {PNG}=require('pngjs'),fs=require('fs'),path=require('path'),assert=require('assert')
const root=path.resolve(__dirname,'../..')
const asset=path.join(root,'assets/battle2d'),edit=path.join(__dirname,'editor/motion'),proof=path.join(root,'out/snow-art')
// --warden checks the other four rigs without rewriting any of their assets.
const onlyBoss=process.argv.includes('--warden'),check=process.argv.includes('--check')
if(!check)for(const dir of [proof,edit,path.join(asset,'actors'),path.join(asset,'motion')]) fs.mkdirSync(dir,{recursive:true})
const PI=Math.PI,D=PI/180,R=Math.round,M=Math.max
const palette=s=>s.split(' ').map(h=>parseInt(h,16))
const K=0x101020
const f=palette('1a1932 28254b 363560 40507c 557596 799bb3 a0c5cf c6e2df e1f1ec fffbf0') // fur and feathers
const i=palette('1b1c47 22376a 1c548c 187ba9 299fc0 40c6dd 7de4ea b5faf8 eafff6 ffffff') // glacial ice
const g=palette('281626 502436 753c36 9a5438 c78448 e9a652 fac673 ffe398 fff4cb fffff1') // bronze
const m=palette('151226 2c2238 38304b 504765 716581 86859b a79fad c7cad4 e2eef3 fffaf2') // steel
const r=palette('2d1228 4a1833 771735 9c1e35 c53437 e65343 f87556 ffa657 ffd38a ffffd8') // cloth, embers
const scene={row:0,t:0}, S=192
let surface,outline
const plus=([x,y],u,v)=>[x+u,y+v]
const blend=([x,y],[u,v],t)=>[x+(u-x)*t,y+(v-y)*t]
const extend=([x,y],a,rad)=>[x+rad*Math.cos(D*a),y+rad*Math.sin(D*a)]
const angle=(a,b)=>Math.atan2(b[1]-a[1],b[0]-a[0])/D
const length=(a,b)=>Math.hypot(a[1]-b[1],a[0]-b[0])
const at=(...aa)=>aa[scene.t]
const tri=(idle,attack,hurt)=>[idle,attack,hurt][scene.row][scene.t]
const world=(x,y)=>[R(x),R(y)]
let trans=world
function local(origin,turn,fn,scale=1,yscale=scale){
  const [x,y]=origin,cs=Math.cos(turn*D),sn=Math.sin(turn*D),back=trans
  trans=(a,b)=>back(x+scale*a*cs-yscale*b*sn,y+scale*a*sn+yscale*b*cs)
  fn()
  trans=back
}
function stamp(c,x,y,radius=0){
  for(let j=-radius;j<=radius;j++)for(let h=-radius;h<=radius;h++){
    if(h*h+j*j>radius*radius+.5*radius)continue
    const X=x+h,Y=y+j
    if(X<1||Y<1||X>S-2||Y>S-2){outline++;continue}
    surface[Y*S+X]=c
  }
}
function dot(c,x,y,radius=0){stamp(c,...trans(x,y),radius)}
function ray(c,[x,y],[u,v],radius=0){
  const n=Math.max(Math.abs(v-y),Math.abs(u-x),1)
  for(let j=0;j<=n;j++)stamp(c,R(x+(u-x)*j/n),R(y+(v-y)*j/n),radius)
}
function pathPts(data){
  const pts=[]
  for(let j=0;j<data.length;j+=2)pts.push(trans(data[j],data[j+1]))
  return pts
}
function line(c,...data){const a=pathPts(data);for(let j=1;j<a.length;j++)ray(c,a[j-1],a[j])}
function border(c,w,...data){const a=pathPts(data);for(let j=1;j<a.length;j++)ray(c,a[j-1],a[j],w)}
function poly(c,...data){
  const a=pathPts(data),ys=a.map(v=>v[1])
  for(let y=Math.min(...ys);y<=Math.max(...ys);y++){
    const hits=[]
    for(let q=0,k=a.length-1;q<a.length;k=q++){
      const [x1,y1]=a[q],[x2,y2]=a[k]
      if((y1>y)!==(y2>y))hits.push(x1+(x2-x1)*(y-y1)/(y2-y1))
    }
    hits.sort((x,y)=>x-y)
    for(let j=0;j<hits.length;j+=2)for(let x=R(hits[j]);x<=R(hits[j+1]);x++)stamp(c,x,y)
  }
  for(let j=0;j<a.length;j++)ray(c,a[j],a[(j+1)%a.length])
}
function circle(c,x,y,rx,ry=rx){
  const p=[]
  const n=Math.max(12,R(M(rx,ry)*3))
  for(let k=0;k<n;k++)p.push(x+rx*Math.cos(2*PI*k/n),y+ry*Math.sin(2*PI*k/n))
  poly(c,...p)
}
// A tapered segment and a four-plane shard. The bent edge catches the light.
function beam(c,a,b,w,h=w){
  const n=angle(a,b)
  poly(c,...extend(a,n-90,w),...extend(b,n-90,h),...extend(b,n+90,h),...extend(a,n+90,w))
}
function shard(a,b,w,col=i,shade=0){
  const y=n=>col[Math.min(9,M(0,n+shade))]
  local(a,angle(a,b)+90,()=>{
    const h=length(a,b)
    poly(K,-w-1,-.25*h,1-w,2,.5*w,2,w+1,-.37*h,.2*w,-.76*h,0,-h)
    poly(y(3),-w,-.23*h,1-w,0,.45*w,1,w,-.37*h,0,-h+2)
    poly(y(5),-w,-.24*h,-1,-.52*h,0,-h+2)
    poly(y(6),-1,-.52*h,0,-h+1,w,-.38*h)
    poly(y(2),-1,-.52*h,w,-.38*h,.45*w,1)
    line(y(8),1-w,-.25*h,0,-h+2,0,-.53*h,.65*w,-.41*h)
    line(y(5),0,-.48*h,.4*w,-.14*h)
    if(w>=5){line(y(4),-w+1,-.26*h,-2,-.17*h,0,-.33*h);dot(y(9),-2,-.58*h)}
  })
}
function star(x,y,h,c=i){
  line(c[5],x,y-h,x,y+h);line(c[6],x-h*.63,y,x+h*.63,y)
  poly(c[8],x-2,y,x,y-h*.65,x+2,y,x,y+h*.6);dot(c[9],x,y)
}
function crescent(x,y,a,b,radius,c=i){
  const pt=(n,d)=>extend([x,y],a+n*(b-a),radius+d)
  for(let n=0;n<28;n++){
    const v=n/28,w=(n+1)/28,th=Math.sin(PI*v)*3
    beam(c[4],pt(v,0),pt(w,0),th,th)
    line(c[8],...pt(v,th*.6),...pt(w,th*.6))
    if(n>9&&n<24)line(c[6],...pt(v,-5),...pt(w,-5))
  }
}
function ripple(a,b,w,h,mat,light=0){
  // A pointed tuft or feather with a central ridge.
  const dir=angle(a,b),ln=length(a,b),k=n=>mat[M(0,Math.min(9,n+light))]
  local(a,dir,()=>{
    poly(k(1),-1,-w*.62,ln*.36,-w,ln*.78,h-w*.45,ln,h,ln*.6,h*.65+w*.53,ln*.37,w,0,w*.56)
    poly(k(4),0,-w*.58,ln*.35,1-w,ln*.7,h-w*.5,ln-1,h,ln*.45,h*.4,ln*.3,w*.45,0,w*.35)
    poly(k(6),0,1-w*.8,ln*.34,1-w,ln*.68,h-w*.47,ln-2,h,ln*.32,h*.45-w*.3)
    line(k(7),ln*.38,1-w,ln*.7,h-w*.5)
    if(w>=4)line(k(3),ln*.21,-1,ln*.43,h*.32,ln*.6,h*.5-1)
  })
}
function stud(x,y,size=2,col=g){
  dot(K,x,y,size);dot(col[3],x,y,size-1);line(col[6],x-size+1,y,x,y-size+1,x+size-1,y);dot(col[8],x-1,y-1)
}
function glare(x,y,c=i){
  dot(c[3],x,y,2);dot(c[6],x,y,1);dot(c[9],x-1,y)
  line(c[8],x-4,y,x-2,y);dot(c[7],x+3,y)
}
function burst(x,y){
  if(scene.row!==2||scene.t>2)return
  const n=scene.t
  for(let j=0;j<7;j++){
    const a=28+52*j,rad=(j%2?12:20)+n*5
    beam(j%2?i[5]:g[6],extend([x,y],a,n*5+3),extend([x,y],a,rad),1,0)
    dot(g[8],...extend([x,y],a,rad+3))
  }
  if(n<2)star(x,y,9,g)
}
// Curled paw with a stepped row of visible claws.
function paw(x,y,k,far=false){
  local([x,y],0,()=>{
    poly(K,-8,0,-8,-3,-6,-6,-2,-8,0,-11,5,-9,6,-3,4,0)
    poly(f[far?2:4],-7,-2,-5,-6,0,-8,1,-11,4,-9,5,-3,3,-2)
    for(let j=0;j<3;j++){
      const u=-6+j*4
      poly(f[far?3:5],u-1,-2,u-1,-4,u+1,-6,u+2,-3)
      line(f[far?4:7],u-1,-3,u,-5,u+1,-5)
      line(K,u-2,-1,u,-4)
      line(m[far?5:8],u-1,-1,u,-3)
    }
    line(f[far?3:7],-3,-7,0,-8,1,-10)
  },k)
}

function wolf(){
  const {row,t}=scene
  const dx=tri([0,-1,-1,0,1,2,1,0],[4,8,-2,-20,-22,-13,-4,0],[7,13,11,7,3,-2,-2,0])
  const dy=tri([0,-1,-2,-2,-1,0,1,1],[4,9,-4,-12,-7,5,3,0],[-2,-8,-5,-1,5,6,3,0])
  const tilt=tri([0,-2,-3,-2,0,2,3,2],[-4,-8,1,11,0,-6,-4,0],[8,21,17,8,-6,-9,-4,0])
  const leap=row===1?at(0,0,10,29,25,8,0,0):0
  const swing=tri([1,-3,-6,-8,-4,2,6,5],[4,-5,14,22,11,-14,-7,1],[-10,-24,-16,-3,5,12,6,1])
  const shoulder=[78+dx,115+dy],hip=[119+dx*.6,122+dy*.6]
  function leg(far,rear){
    const s=rear?plus(hip,far?-6:2,far?-4:0):plus(shoulder,far?-7:2,far?-4:0)
    const F=far?1:0
    const foot=[(rear?133-F*23:77-F*18)+(rear?.4:-1.25)*leap+(row===1?Math.min(dx,0)*.4:0),158-F*4-leap*(rear?.50:far?.75:1)]
    const knee=rear?plus(blend(s,foot,.35),-11+leap*.16,2):plus(blend(s,foot,.36),7,-1)
    const ankle=plus(blend(knee,foot,.58),rear?10+leap*.12:2,-1)
    const toe=plus(foot,1,-6)
    const k=far?1:3
    for (const [a,b,w,z] of [[s,knee,rear?11:7,5],[knee,ankle,5,3],[ankle,toe,3,3]]){
      beam(K,a,b,w+1,z+1);beam(f[k],a,b,w,z)
      beam(f[k+2],plus(a,-w*.45,-1),plus(b,-z*.5,-1),w*.36,z*.35)
    }
    circle(f[k],...knee,5);line(f[k+2],...plus(knee,-4,1),...plus(ankle,-2,-1))
    line(f[k+3],...plus(ankle,-3,0),...plus(toe,-2,-1))
    if(!far){ripple(plus(s,4,0),plus(knee,7,2),4,-3,f,-1);ripple(plus(s,0,2),plus(knee,1,4),5,0,f)}
    paw(...foot,far?.81:.9,far)
  }
  local(hip,swing,()=>{
    poly(K,-2,-9,12,-10,21,-13,30,-14,42,-9,53,-14,46,-5,54,-6,40,4,27,7,15,5,0,8)
    for(let j=0;j<4;j++)ripple([3,-4+j*3],[52-j*6,-15+j*6],8,6-j,f,1-j)
    ripple([15,-7],[38,-10],4,-1,f,2)
    line(f[8],6,-8,16,-10,20,-13,29,-13,38,-10)
  })
  leg(true,true);leg(true,false)
  const a=angle(shoulder,hip),w=length(shoulder,hip)
  local(shoulder,a,()=>{
    poly(f[1],-13,-7,-6,-18,12,-19,w-5,-13,w+6,-9,w+10,3,w+3,10,w-8,6,29,7,19,12,7,17,-10,11)
    poly(f[4],-7,-10,11,-17,w-5,-12,w+4,-8,w+6,0,w-6,-4,32,4,21,3,19,8,4,9)
    for(let j=0;j<4;j++)ripple([10+j*5,-12+j*.4],[27+j*5,2],4,-4,f,2-j)
    ripple([24,-14],[w+6,-5],4,-2,f,2)
    ripple([8,8],[27,8],3,1,f,1)
    for(let j=0;j<5;j++)shard([1+j*7,-12+j*.4],[15+j*7,-36+j*5],5-j*.6,i,-1)
  })
  leg(false,true);leg(false,false)
  local(shoulder,-tilt*.3,()=>{
    poly(f[2],-17,-25,-7,-33,2,-27,14,-16,17,-5,12,6,9,21,3,14,-3,22,-7,16,-16,22,-14,13,-24,12,-21,7,-27,-1,-19,-1)
    for (let j=0;j<5;j++)ripple([-12+j*3,-18+j*3],[-23+j*7,9+j*3],6,-3,f,j<2?2:0)
    for (let j=0;j<5;j++)ripple([-10,-27+j*5],[10+j*3,-15+j*7],6,-6,f,j<2?1:0)
    shard([-1,-18],[5,-42],5);shard([8,-10],[21,-30],4)
    line(f[8],-12,-20,-3,-14,-4,-18,5,-11)
    ripple([-6,-13],[2,10],7,-2,f,2)
  })
  const jaw=tri([1,1,0,0,1,1,2,2],[3,5,9,10,1,0,1,1],[5,9,7,3,0,0,1,1])
  local(plus(shoulder,-16+Math.min(dx*.15,1),-17-dy*.25),tilt,()=>{
    poly(K,-13,-8,-13,-25,-4,-15,3,-19,11,-25,9,-11,18,-3,10,-2,14,5,8,4,9,11,1,9,-7,14,-17,12,-24,8,-23,1,-16,-1)
    poly(f[3],-12,-9,-12,-21,-5,-12,6,-14,13,-5,8,-3,11,3,4,2,7,9,-6,6)
    local([-6,7],-jaw*3,()=>{
      poly(K,2,-4,-4,-2,-16,-1,-14,5,-4,6)
      poly(r[2],-2,-2,-14,0,-5,3)
      line(r[6],-12,2,-5,2)
      poly(f[6],-14,3,-2,4,0,2,-2,6,-10,6)
      poly(f[8],-13,3,-14,0,-11,3)
    })
    poly(f[6],-22,1,-17,0,-13,-9,-6,-12,-4,-16,9,-23,6,-9,14,-3,4,-6,10,1,1,0,6,5,-3,6,1,10,-10,8,-15,5,-22,6)
    poly(f[3],-5,-9,1,-16,7,-20,4,-11,-1,-8)
    line(f[8],-12,-9,-5,-12,0,-17,8,-22)
    poly(f[1],-18,1,-15,-6,-9,-5,-4,-8,-7,-1,-5,3,-10,2,-15,4)
    poly(f[8],-22,2,-16,-1,-13,1,-9,3,-4,4,0,7,-11,5,-15,6,-22,5)
    poly(K,-25,1,-20,1,-21,5,-24,4);line(f[4],-24,2,-22,2)
    poly(K,-20,6,-11,5,-7,7,-17,7)
    poly(f[9],-17,6,-14,6,-16,10);dot(f[8],-11,7)
    poly(f[8],-17,-2,-13,-10,-8,-10,-10,-8,-5,-8,-12,-5,-14,-6)
    line(f[2],-5,-8,1,-7,6,-10,10,-11)
    line(f[8],-4,-6,7,-3,0,-4,5,0,-3,-2)
    line(f[5],-3,2,3,2,11,6)
    line(K,-16,-3,-13,-2,-7,-5)
    if(!(row===2&&t<3)){line(g[5],-14,-2,-10,-3,-8,-4);line(g[7],-13,-1,-10,-2);dot(g[9],-12,-2)}
    line(f[3],-8,0,-4,-3)
  })
  if(row===1&&t>=2&&t<=4){crescent(52,104,125,205,41);star(16,110,7)}
  burst(66,115)
}

function owl(){
  const {row,t}=scene
  const flap=tri([-16,-28,-41,-26,-5,15,23,4],[-11,-42,-57,-24,23,43,25,-4],[-22,-58,-39,-14,10,22,6,-5])
  const x=94+tri([0,0,-1,-1,0,1,1,0],[4,8,2,-21,-19,-10,-3,0],[5,12,10,6,3,-2,-1,0])
  const y=110+tri([0,3,4,2,-3,-7,-6,-3],[0,-5,-20,-12,2,7,-1,-2],[-4,-6,-3,1,4,6,4,0])
  const roll=tri([0,1,3,1,-3,-4,-2,-1],[-4,5,8,-18,-23,-12,-5,0],[12,22,11,2,-6,-5,-2,0])
  const rake=row===1?at(0,2,14,39,36,17,4,0):0
  function wing(here,far){
    local(here,flap+(far?6:0),()=>{
      poly(f[1],-3,0,16,-18,25,-19,42,-16,50,-20,41,0,19,22,5,15)
      for(let j=8;j>=0;j--){
        const base=[M(0,27-j*3.4),-11+j*2.5]
        const tip=[66-j*2.8-j*j*.39,-32+j*8.5]
        local(base,angle(base,tip),()=>{
          const q=length(base,tip)
          poly(f[1],-5,-4,q*.45,-5,q-5,-2,q,1,q-7,4,2,6)
          poly(f[far?3:5],-3,-4,q*.3,-4,q-1,1,q-8,3,0,3)
          poly(f[far?5:7],q*.45,-3,q-1,1,q-7,3,q*.35,1)
          line(f[far?6:9],q*.55,-2,q-2,1)
          poly(i[far?1:2],q*.55,-2,q*.63,-2,q*.48,1,q*.59,3,q*.39,2,q*.41,-2)
          line(i[far?3:5],q*.31,-2,q*.26,0,q*.32,3)
        })
      }
      for(let j=6;j>=0;j--){
        ripple([21-j*3,-14+j*3],[47-j*4-j*j*.2,-17+j*6],5,3,f,far?-1:1)
        if(j%2===0)shard([22-j*2,-13+j*3],[49-j*4,-27+j*7],3.7,i,far?-2:0)
      }
      ripple([0,-3],[22,-21],6,1,f,far?-1:2)
      ripple([11,-9],[32,-23],5,.5,f,far?0:1)
      line(f[far?6:8],0,-6,14,-19,25,-20)
      for(let j=0;j<4;j++){
        const u=10+j*4,v=-5-j*2
        line(f[far?3:4],u,v,u+3,v-2,u+2,v+1)
      }
    },far?-.81:.96,far?.84:.91)
  }
  wing([x-10,y],true)
  local([x,y],roll,()=>{
    for(let j=0;j<5;j++)ripple([0,15],[37-j*8,25+j*4],6,-4,f,1-j%3)
    poly(f[1],-19,-10,6,-15,22,-6,25,19,13,34,-5,37,-17,28,-23,7)
    circle(f[4],-3,9,19,22)
    for(let j=0;j<3;j++)for(let k=0;k<4;k++){
      const u=-17+k*8+j*2,v=18-j*8
      ripple([u,v],[u+4,v+13-(k===3?4:0)],5,1,f,3-k)
      line(f[3],u-1,v+6,u+1,v+8,u+3,v+6)
    }
  })
  wing([x+11,y-4],false)
  for(let j=0;j<2;j++){
    const u=x-9+j*18-rake*(1-j*.32),v=y+33-j*2-rake*.2
    const base=[x-6+j*13,y+17]
    beam(K,base,[u,v],6,3);beam(g[5],base,[u,v],3,2)
    ripple(base,[u+(rake>10?5:0),v-2],6,0,f,1)
    local([u,v],-rake*.7,()=>{
      for(let k=0;k<3;k++){
        const q=k*4-6,h=k===1?1:0
        poly(K,q-2,h,q+1,h-3,4,-3,q+3,h+3,q+2,h+8,q-1,h+6)
        poly(g[4],q-1,h,q+2,h-3,2,-3,q+2,h+1,q,h+4)
        line(g[7],q-1,h,q+1,h-2,q+3,h-2)
        line(m[7],q,h+3,q,h+5,q+2,h+7)
      }
    })
  }
  // Horn tufts frame a binocular three-quarter face, turned towards the traveller.
  local([x-11,y-11],roll*.78,()=>{
    for(const s of [-1,1])local([0,0],0,()=>{
      poly(f[1],6,-9,11,-19,28,-29,27,-19,24,-10,15,0)
      ripple([8,-9],[27,-29],5,1,f,2)
      ripple([15,-5],[29,-21],4,1,f,0)
      shard([17,-10],[30,-28],3)
    },s,1)
    poly(f[2],-21,-11,-13,-20,1,-23,15,-19,24,-10,22,-1,28,4,22,4,24,9,17,9,18,14,4,19,-12,16,-17,11,-24,12,-21,5,-25,4,-21,0)
    poly(f[6],-20,-11,-11,-19,1,-21,13,-18,21,-10,21,4,23,7,16,6,17,11,6,17,-9,14,-18,6)
    for(let j=0;j<7;j++){
      const u=3*j-10,h=-16+Math.abs(j-3)*.8
      line(f[3],u-1,h,u,h+2,u+1,h)
    }
    for(const s of [-1,1])local([-4,0],0,()=>{
      circle(f[8],9,-1,11,12)
      poly(f[4],2,0,7,3,20,-5,18,4,20,7,14,6,7,9,4,7)
      circle(K,9,-1,8,8)
      circle(g[3],9,0,6,6)
      circle(g[6],9,0,5,5)
      circle(g[8],9,1,4,3)
      circle(K,8,-1,3,4)
      dot(f[9],7,-3,1)
      if((row===2&&t<3)||(row===0&&t===5)){
        poly(f[2],1,-4,13,-8,17,0,13,6,4,6)
        line(f[7],2,-1,7,1,13,-1)
      }
      poly(f[3],0,0,4,-10,18,-13,25,-17,17,-7,9,-5)
      poly(f[9],0,-2,3,-10,12,-11,24,-16,14,-9,7,-8)
      line(f[2],0,3,5,9,13,10,19,6)
      line(f[8],6,10,12,11,16,9)
    },s===1?1:-.78,1)
    poly(K,-11,4,-5,-1,1,4,-7,15,-8,9)
    poly(g[5],-10,4,-5,1,-1,4,-7,12,-7,7)
    poly(g[8],-10,4,-5,1,-4,3,-7,6)
    line(g[2],-3,4,-7,10)
    shard([-4,-9],[-2,-19],3,i)
  })
  if(rake>=30){for(let j=0;j<3;j++)crescent(54+j*6,112+j*4,125,192,42-j*2);star(20,118,7)}
  burst(74,106)
}

// Faceted basalt and glacial stone, with ridges that follow the limb.
function slab(a,w,h,tilt,shade,col=i,cracked=false){
  const tint=n=>col[M(0,Math.min(9,shade+n))]
  local(a,tilt,()=>{
    poly(K,-w,-.52*h,-.49*w,-h,.47*w,-h,w,-.54*h,w*.84,h*.66,w*.27,h,-w*.69,h*.85,-w,.22*h)
    poly(tint(1),-w+2,-.52*h,-.47*w,2-h,.48*w,1-h,w-1,-.54*h,w*.78,h*.57,w*.26,h-1,-w*.64,h*.73,2-w,.2*h)
    poly(tint(3),1-w,-.52*h,-.49*w,2-h,.47*w,2-h,.39*w,h*.33,-w*.64,h*.76,2-w,.2*h)
    poly(tint(4),1-w,-.52*h,-.4*w,2-h,.4*w,2-h,.12*w,-h*.5,-w*.33,.2*h,-w*.63,.34*h)
    poly(tint(5),1-w,-.52*h,-.49*w,-h+1,.43*w,-h+1,w*.71,-.64*h,.12*w,-h*.54)
    poly(tint(2),.32*w,-.4*h,.29*w,.34*h,-.3*w,.63*h,-.5*w,.48*h,0,.16*h)
    line(tint(7),1-w,-h*.46,-.5*w,-h+1,.4*w,-h+1)
    line(tint(5),1-w,-h*.39,2-w,.18*h,-.6*w,.75*h)
    line(tint(4),w-1,-h*.5,.72*w,h*.14,.77*w,h*.56)
    line(tint(6),.1*w,-h*.5,.27*w,-h*.17,.27*w,h*.33)
    if(cracked){
      line(K,-w*.48,1-h,-w*.22,-h*.46,-w*.45,-h*.19,-w*.2,h*.13,-w*.34,h*.45)
      line(i[7],-w*.48+1,1-h,-w*.22+1,-h*.46,-w*.45+1,-h*.19,-w*.2+1,h*.13)
      line(i[6],-w*.45,-h*.19,-w*.84,-h*.27)
      line(i[5],w,-h*.29,w*.68,-h*.07,w*.47,-h*.24,w*.22,-h*.03)
    }
  })
}
function golem(){
  const {row,t}=scene
  const dx=tri([0,-1,-1,-1,0,1,1,1],[5,10,6,-11,-15,-9,-2,0],[6,13,10,5,2,-2,-2,0])
  const dy=tri([0,-1,-3,-4,-3,-1,0,1],[4,-3,-9,5,12,9,3,0],[-1,-4,-1,5,7,4,1,0])
  const x=96+dx,y=88+dy
  const punch=row===1?at(0,-8,-3,62,67,42,14,0):0
  const lift=row===1?at(5,44,60,18,0,-3,-1,0):0
  const hover=at(0,2,3,2,0,-2,-3,-2)
  // Grounded feet and a floating spine.
  for(let side of [-1,1]){
    let far=side<0
    const root=[96+side*22+(far?-5:4),far?147:151]
    slab(root,far?15:17,7,-2,far?-2:-1,f)
    slab(plus(root,4,-10),11,10,8*side,-1)
    for(let k=0;k<3;k++)slab(plus(root,-13+k*7,2),4.5,4+k%2,0,far?-1:0,f)
    const knee=blend([x+side*11,y+14],root,.54)
    slab(plus(knee,3,1),13,12,-side*17,-1,f)
    slab(plus(knee,-4,2),8,9,-side*17,far?-1:0,i,true)
    shard(plus(knee,8,2),plus(knee,15,-12),4)
  }
  function rockArm(far){
    const shoulder=[x+(far?-25:32),y-6+(far?3:hover)]
    const fist=far?[x-48+M(0,punch*.28),y+31-hover*.5]:[x+39-punch*1.35+hover*.7,y+36-lift]
    const elbow=plus(blend(shoulder,fist,.5),far?-7:14,far?-1:(lift>15?-12:2))
    beam(f[0],shoulder,elbow,11,7);beam(f[0],elbow,fist,8,12)
    slab(elbow,11,12,31,-1,f)
    const amt=far?-1:0
    for(let j=0;j<3;j++)shard(plus(shoulder,3+j*5,-6),plus(shoulder,9+j*7,-29+j*4),6-j*.5,i,amt)
    slab(shoulder,far?17:21,far?16:19,far?-19:17,amt,i,true)
    slab(plus(shoulder,-8,3),9,11,far?-14:20,-1,f)
    line(i[5],...plus(shoulder,-13,1),...plus(shoulder,-8,7),...plus(shoulder,-5,0))
    const a=angle(elbow,fist)-90
    local(fist,a,()=>{
      slab([1,-8],16,18,-5,amt-1,f)
      shard([9,-6],[20,-22],6,i,amt)
      slab([1,-11],15,8,3,amt,i,true)
      slab([0,2],17,13,0,amt-1,f)
      for(let k=-1;k<=1;k++){
        slab([k*10,6-k*k*2],6,10,-k*5,amt,i,k===0)
        line(i[5],k*10-3,10-k*k*2,k*10+2,9-k*k*2)
      }
      slab([-14,-2],6,8,-31,amt,f)
    },far?.82:1)
  }
  rockArm(true)
  for(let k=0;k<3;k++)slab([x-4+k,y+26-k*8],14+k*2,7,4-k*3,-1,f)
  for(let k=-2;k<=2;k++)shard([x+8+k*7,y-14],[x+15+k*14,y-56+Math.abs(k)*7+hover],6+Math.abs(k),i,-1)
  slab([x,y-2],29,25,-2,0,f,true)
  for(let side of [-1,1]){
    slab([x+side*16,y+2],10,18,side*25,0,i,true)
    line(f[7],x+side*19,y-10,x+side*18,y-5,x+side*13,y+5)
  }
  // Amber rune core suspended in the blue chest.
  local([x-7,y+5],7,()=>{
    poly(K,-14,-4,1,-14,13,-7,12,3,0,17,-14,1)
    poly(g[3],-12,-4,0,-12,11,-6,9,3,0,14,-11,0)
    poly(f[0],-9,-4,0,-10,9,-5,7,2,0,11,-9,0)
    line(g[7],-11,-4,0,-12,11,-6,7,2)
    const heat=lift>=15?r:g
    poly(heat[5],-7,-3,0,-8,6,-4,0,8)
    poly(heat[7],-6,-3,0,-8,1,-2,0,6)
    poly(heat[9],-4,-2,0,-6,2,-2,0,3)
    if(t===3||t===4)star(-1,-3,8,g)
  })
  local([x-10,y-21+hover*.4],dx*.6,()=>{
    slab([0,-1],15,17,-8,0,f,true)
    shard([7,-10],[18,-27],5)
    poly(K,-15,-7,-5,-3,7,-7,5,-1,-3,6,-9,3)
    poly(i[5],-13,-4,-6,-1,5,-5,-2,2,-7,3)
    line(i[8],-12,-4,-5,0,3,-4)
    poly(f[1],-13,1,-7,5,2,3,7,-1,3,12,-8,15,-13,11)
    poly(f[4],-13,2,-7,6,3,4,-5,11,-9,13,-12,9)
    line(i[6],-12,6,-9,9,-5,8,-1,6)
    glare(-6,0)
  })
  rockArm(false)
  if(row===1&&t>=3&&t<=5){
    const u=t===3?25:29
    for(let j=0;j<4;j++)shard([u+j*8,157],[u-13+j*7,139-j%2*13-(t===5?-9:0)],4)
    star(u+3,145,8)
  }
  burst(63,95)
}

function lancer(){
  const {row,t}=scene
  const thrust=row===1?at(-5,-10,3,33,29,15,5,0):0
  const x=94+tri([0,-1,-1,-1,0,1,1,0],[1,6,0,-14,-13,-8,-2,0],[4,11,10,6,4,-2,-2,0])
  const y=88+tri([0,-1,-2,-2,-1,0,1,1],[1,4,0,6,7,4,1,0],[-2,-5,-3,0,5,4,2,0])
  const tilt=tri([0,-1,-1,-2,0,1,1,0],[2,6,-3,-13,-11,-7,-3,0],[3,14,12,6,-3,-5,-3,0])
  const wave=at(1,0,-2,-5,-6,-3,1,2)
  const hand=[M(60,x-24-thrust*.3),y+13-thrust*.23],shoulder=[x-13,y-6]
  const pole=tri([63,62,61,61,62,64,64,63],[73,81,35,1,3,11,35,62],[69,85,86,81,72,62,60,63])
  // Split wool mantle with two wind-driven trailing points.
  local([x+10,y-9],wave+tilt*.5,()=>{
    poly(K,-12,4,6,-8,19,4,34,29,47,39,37,38,52,55,35,50,39,57,21,54,8,67,-22,57)
    poly(i[1],-11,5,6,-7,17,5,31,27,42,36,31,34,47,52,25,47,36,55,20,51,7,65,-18,56)
    poly(f[1],-8,12,8,7,19,26,29,39,14,31,22,48,6,62,-10,58)
    poly(i[3],6,-5,17,5,31,27,42,36,28,29,15,19,24,33,11,19)
    poly(i[2],11,24,27,35,43,50,23,43,27,49,15,39)
    line(g[4],2,60,11,55,15,49,26,51)
    line(g[6],16,47,29,52,23,44,39,49)
    line(i[4],19,18,30,28,35,30)
  })
  for(let side of [-1,1]){
    const far=side===-1
    const foot=[far?77-M(0,thrust*.48):117,far?156:158]
    const knee=[foot[0]+(far?-4:-9)+tilt*.13,132+tilt*.2]
    const hip=[95+side*8,y+22]
    beam(K,hip,knee,10,7);beam(f[2],hip,knee,8,6)
    beam(K,knee,plus(foot,0,-5),7,6);beam(m[3],knee,plus(foot,0,-5),6,4)
    slab(knee,9,8,side*-28,far?-2:0,m)
    line(g[5],...plus(knee,-8,1),...plus(knee,-3,4),...plus(knee,6,-2))
    for(let k=0;k<3;k++){
      const p=blend(knee,foot,.31+k*.17)
      local(p,far?-7:-24,()=>{
        poly(m[1],-7,-1,6,-2,6,3,-4,5,-7,3)
        line(m[far?4:6],-6,-1,-4,1,5,-2)
        line(m[7],-4,1,-4,3)
      })
    }
    local(foot,0,()=>{
      poly(K,-14,0,-14,-4,-8,-7,-5,-10,5,-10,8,-3,7,0)
      poly(m[3],-12,-2,-12,-4,-6,-6,-4,-9,4,-9,6,-3)
      line(m[7],-12,-4,-7,-5,-3,-8,3,-9)
      line(g[4],-12,-1,-3,-1,-1,-3,6,-2)
      line(f[1],-7,-5,-4,-3,-2,-2)
    })
  }
  const elbow=plus(blend(shoulder,hand,.5),7-M(thrust*.13,0),9-M(thrust*.18,0))
  beam(K,shoulder,elbow,9,7);beam(m[3],shoulder,elbow,7,6)
  beam(K,elbow,hand,7,5);beam(f[3],elbow,hand,6,4)
  slab(elbow,8,6,-31,-1,m)
  local(hand,pole,()=>{
    border(K,2,-36,0,46,0);border(g[2],1,-36,0,46,0)
    line(g[6],-36,1,46,1)
    for(let j=-11;j<30;j+=4)line(g[4],j,-1,j+2,1)
    poly(K,-54,0,-33,-7,-28,-2,-25,-3,-28,0,-25,4,-34,7)
    poly(i[5],-52,0,-33,-5,-30,0,-34,5)
    poly(i[8],-52,0,-33,0,-34,4)
    poly(i[2],-45,0,-33,-4,-35,-1)
    line(i[7],-45,-2,-33,-5)
    poly(g[4],-38,0,-32,-2,-25,0,-32,2)
    line(g[8],-38,0,-32,2,-26,0)
    for(let j=0;j<3;j++)line(g[5+j%2],-28+j*2,-2,-28+j*2,2)
    local([-26,2],-pole+12+wave,()=>{
      poly(r[1],0,0,8,1,14,7,19,7,9,10,3,6)
      poly(r[5],0,0,8,1,14,6,17,7,10,6,6,3)
      line(r[6],0,0,6,1,10,3)
    })
  })
  slab(hand,6,6,20,-1,m)
  for(let j=0;j<3;j++)line(m[6],hand[0]-5,hand[1]+j*2-3,hand[0]-1,hand[1]+j*2-1)
  local([x,y],tilt,()=>{
    poly(K,-14,-9,2,-17,17,-12,19,4,13,19,25,39,16,44,8,42,2,49,-7,41,-16,44,-24,39,-15,16,-21,0)
    poly(i[2],-14,9,13,10,22,37,11,41,7,37,2,46,-5,39,-16,41,-21,38)
    for(let j=0;j<4;j++)local([-12+j*7,19],18-j*13,()=>{
      for(let k=0;k<3;k++){
        const v=2+k*5
        poly(m[1],-5,v,4,v-2,5,v+6,0,v+9,-6,v+6)
        poly(m[4],-5,v,3,v-1,4,v+4,-1,v+6,-5,v+5)
        line(m[7],-5,v+4,0,v+6,3,v+4)
        dot(g[5],-3,v+2)
      }
    })
    poly(m[1],-17,-8,12,-12,17,5,7,20,-10,19,-15,8)
    for(let k=0;k<3;k++){
      const v=k*6
      poly(m[3],-16,v-8,11,v-11,9,v+2,-6,v+7,-15,v+3)
      poly(m[5],-15,v-6,-4,v,7,v-3,-6,v+5,-14,v+2)
      line(m[8],-14,v+1,-6,v+5,6,v+1)
      line(m[1],-13,v+4,-6,v+7,5,v+3)
    }
    border(g[1],2,-14,17,6,19);line(g[4],-14,16,6,18);stud(-7,18,3)
    for(let j=0;j<5;j++)ripple([3+j*3,-15],[11+j*4,-4],4,-1,f,j%3)
    // Copper crest, arctic fox fur hood, then a slit steel visor.
    local([-5,-17],-tilt*.4,()=>{
      poly(K,-16,-6,-11,-17,-2,-21,8,-20,16,-11,20,4,11,11,-14,6)
      poly(i[2],-16,-6,-11,-16,1,-20,11,-17,15,-8,19,3,10,9,-13,4)
      poly(i[4],-14,-8,-10,-16,-1,-19,11,-16,4,-14,10,-11,-1,-12)
      for(let j=-2;j<4;j++)ripple([5+j*2,-16+j*4],[15+j*2,-12+j*4],5,2,f,1-j%2)
      poly(m[1],-17,-6,-10,-13,3,-15,10,-9,6,9,-7,15,-15,6)
      poly(m[5],-16,-7,-8,-14,0,-13,8,-9,-11,-4)
      line(g[7],-17,-6,-10,-12,1,-14,7,-11)
      poly(K,-18,-5,-8,-5,6,-8,4,1,-14,3)
      line(i[5],-15,-3,-10,-1,-5,-3);dot(i[8],-11,-2,1)
      poly(m[5],-17,4,6,-2,4,8,-7,13,-13,9)
      poly(m[3],-9,3,6,-2,4,7,-8,12)
      line(g[6],-16,4,-11,4,5,-1)
      for(let j=0;j<3;j++)line(K,-8+j*3,5-j,-7+j*3,9-j)
      shard([-6,-10],[-11,-26],3,g)
      stud(6,-6,3)
    })
    poly(r[1],-20,-7,-6,-5,16,-12,14,-3,2,1,-12,2)
    poly(r[4],-20,-7,-9,-4,12,-9,-5,-2,-15,-2)
    line(r[6],-19,-7,-8,-4,2,-6)
    local([12,-10],wave,()=>{
      poly(r[2],-2,0,19,-6,37,0,49,-4,41,5,30,6,40,10,23,7,10,3,0,7)
      poly(r[5],0,0,19,-5,36,1,47,-3,35,4,19,0)
      line(r[7],2,0,19,-5,28,-2)
    })
    slab([14,-1],12,10,24,0,m)
  })
  const shield=[x+13-M(thrust*.3,0),y+17+wave*.45]
  local(shield,-11+tilt,()=>{
    for(const [q,k] of [[25,K],[23,g[3]],[22,g[6]],[20,m[0]],[19,i[1]],[17,f[3]],[16,i[1]]])circle(k,0,0,q*.77,q)
    for(let j=0;j<8;j++){
      const a=j*45*D,u=Math.cos(a),v=Math.sin(a)
      line(i[4],0,0,u*12,v*16);stud(u*15.5,v*21,1)
    }
    for(let j=0;j<4;j++)local([0,0],90*j,()=>{
      poly(g[3],0,-15,-4,-5,0,-7,4,-5)
      line(g[7],0,-14,-3,-6,0,-8)
    },1,j%2===1?.78:1)
    stud(0,0,8);stud(0,0,5,i);glare(-1,-1)
    line(g[8],-17,-6,-13,-15,-7,-20,0,-22)
  })
  if(row===1&&t===3){star(10,102,8);line(i[5],11,97,49,97);line(i[8],15,106,32,106)}
  burst(85,99)
}

function chain(a,b,sag){
  const n=M(2,R(length(a,b)/6))
  let prev=a
  for(let j=1;j<=n;j++){
    const p=j/n,next=plus(blend(a,b,p),0,sag*4*p*(1-p))
    local(prev,angle(prev,next),()=>{
      const h=length(prev,next)
      border(K,2,0,0,h,0)
      if(j%2===0){
        border(K,1,-2,-1,1,-3,h,-2,h+1,1,h-1,3,0,2,-2,-1)
        line(g[3],-2,-1,1,-3,h,-2,h+1,1,h-1,3,0,2,-2,-1)
        line(g[6],-1,-1,1,-2,h,-2,h+1,0)
        dot(g[8],1,-2)
      }else{
        border(g[2],1,-1,0,h,0)
        line(g[5],-1,-1,h,-1)
        line(g[7],1,-1,h/2,-1)
      }
    })
    prev=next
  }
}
// ICE_WARDEN. Chest, skull, muzzle and chain have their own timing. The head
// drops before the first step and the padlock trails behind the shoulders.
// Columns: chest x/y, head x/y, pitch, jaw opening, lock x/y and swing.
const wardenKeys=[
  [ // idle
    [99, 90, 69, 69, -2, 2, 96, 118, 1],
    [98, 89, 68, 68, -1, 2, 94, 117, 0],
    [97, 88, 67, 66, 1, 3, 93, 115, -2],
    [97, 87, 67, 65, 2, 4, 92, 114, -4],
    [98, 88, 68, 66, 2, 5, 93, 115, -4],
    [100, 89, 69, 68, 0, 5, 95, 117, -2],
    [101, 91, 70, 70, -2, 4, 97, 118, 1],
    [100, 91, 70, 70, -3, 3, 97, 119, 2]
  ],
  [ // attack
    [103, 94, 74, 76, -8, 1, 96, 122, 6],
    [109, 100, 84, 94, -21, 0, 101, 125, 12],
    [104, 100, 78, 102, -29, 1, 107, 126, 15],
    [83, 94, 54, 97, -34, 4, 102, 112, 38],
    [81, 98, 52, 100, -25, 11, 94, 117, 30],
    [87, 102, 56, 95, -16, 13, 87, 127, 1],
    [95, 96, 64, 81, -5, 8, 86, 124, -13],
    [99, 90, 69, 69, -2, 2, 96, 118, 1]
  ],
  [ // hurt
    [104, 89, 78, 67, 5, 6, 96, 111, -12],
    [111, 87, 89, 65, 15, 11, 101, 109, -27],
    [110, 88, 88, 66, 13, 12, 107, 111, -21],
    [106, 94, 80, 77, 3, 8, 111, 120, -9],
    [101, 100, 70, 87, -9, 5, 107, 128, 12],
    [96, 98, 65, 84, -13, 2, 99, 126, 8],
    [97, 93, 66, 75, -6, 1, 94, 122, 2],
    [99, 90, 69, 69, -2, 2, 96, 118, 1]
  ]
]
const wardenAnchors=[]
// The inner edge is shaded between the growth rings. Interrupt the brass with
// old ivory and polished crescents on the outside of the turn.
function horn(far){
  const points=far?
    [[-18,-10,10],[-26,-14,9],[-30,-22,7],[-29,-29,6],[-23,-36,5],[-16,-40,4],[-7,-43,3],[2,-44,2],[10,-42,0]]:
    [[13,-12,13],[23,-16,13],[31,-22,11],[34,-30,10],[32,-37,9],[25,-44,8],[15,-49,7],[4,-52,5],[-8,-53,4],[-19,-51,3],[-29,-45,0]]
  const brass=palette('1d1226 361b31 613032 904237 b25938 d67b41 f0a857 ffd080 fff2ae fffbea')
  const tint=v=>brass[Math.max(0,v-(far?2:0))]
  const axis=points.map((p,j)=>angle(points[M(0,j-1)],points[Math.min(points.length-1,j+1)])+(far?-90:90))
  function side(j,dist){return extend(points[j],axis[j],points[j][2]*dist)}
  // One continuous outer contour, followed by the ridges across the horn.
  for(let j=1;j<points.length;j++){
    const a=points[j-1],b=points[j]
    beam(K,a,b,a[2]+1,b[2]+1)
    dot(K,a[0],a[1],a[2]+1)
  }
  for(let j=1;j<points.length;j++){
    const a=j-1
    for(const [outer,inner,grade] of [[1,-1,2],[1,-.56,3],[1,-.12,5],[.89,.24,6],[.69,.38,7]]){
      poly(tint(grade),...side(a,outer),...side(j,outer),...side(j,inner),...side(a,inner))
    }
    if(j===1)continue
    const q=side(a,-.82),b=side(a,.92)
    const ridge=blend(side(a,-.25),side(j,-.24),.32)
    const glint=blend(side(a,.6),side(j,.64),.1)
    line(tint(1),...q,...ridge,...side(a,.44),...b)
    line(tint(7),...blend(q,side(j,-.84),.21),...blend(ridge,side(j,-.1),.2),...glint)
    line(tint(8),...glint,...blend(side(a,.8),side(j,.82),.62))
    line(tint(3),...side(a,-.58),...blend(side(a,-.68),side(j,-.49),.45))
    if(!far && j<7)dot(tint(9),...blend(side(a,.52),side(j,.48),.56))
  }
  const last=points.length-1
  line(far?g[6]:g[9],...points[last].slice(0,2),...side(last-1,.55),...side(last-2,.5))
}
function wardenHead(pos,turn,open){
  local(pos,turn,()=>{
    const closing=scene.row===2&&scene.t<3
    const searing=scene.row===1&&scene.t<5
    const data=wardenAnchors[wardenAnchors.length-1]
    Object.assign(data,{eye:trans(-7,-5),nose:trans(-36,1),mouth:trans(-32,11+open*.45)})
    horn(true)
    poly(K,-29,-9,-23,-20,-10,-27,10,-27,24,-19,34,-3,26,0,30,12,19,9,13,17,7,29,-9,24,-22,16,-31,5)
    poly(f[3],-26,-10,-22,-19,-10,-25,12,-24,24,-13,27,-2,18,15,3,21,-19,17)
    // Temple and jaw frame. The white locks frame the dark mass of the nose.
    for(let j=0;j<5;j++){
      ripple([3+j*3,-16+j*4],[31+j%2*6,6+j*6],9,-7,f,1-j%2)
      line(f[7],10+j*2,-13+j*5,19+j*2,-8+j*5,26+j%2*3,-4+j*6)
    }
    for(let j=0;j<4;j++)ripple([j*7-15,7],[j*10-20,33+j%2*7],8,-2,f,-j%2)
    const jaw=11+open
    // Animate the whole bottom jaw under the upper fangs rather than scaling the muzzle.
    local([-9,9],-open*1.85,()=>{
      poly(K,-28,-2,-18,-5,-3,-6,10,-2,4,7,-6,15,-18,16,-28,11,-30,5)
      poly(f[3],-29,4,-14,4,7,-3,3,7,-4,14,-20,14,-28,10)
      poly(f[7],-28,4,-18,4,2,1,-3,9,-14,14,-24,12,-22,10,-27,10)
      poly(f[9],-28,6,-16,8,-10,6,-17,11,-23,8)
      poly(f[5],-16,10,-8,9,-5,6,-7,11,-13,15,-11,13,-20,14)
      poly(r[0],-27,-4,1,-9,4,-3,-8,6,-18,7,-24,6)
      poly(r[2],-24,3,-12,2,-6,-2,-10,5,-19,6)
      line(r[5],-22,4,-16,3,-13,4)
      poly(g[7],-25,6,-29,-1,-27,6)
      line(f[9],-28,0,-26,5)
      poly(f[9],-20,6,-21,3,-17,6)
      line(f[3],-25,12,-20,14,-16,13)
    })
    poly(r[0],-35,4,-15,5,-8,11,-17,jaw*.65+2,-29,jaw*.83+1,-36,jaw*.87)
    line(r[3],-34,jaw-1,-25,jaw,-19,jaw-3)
    line(r[6],-31,jaw-1,-27,jaw-1)
    // Fierce three-quarter gaze. Keep a dark socket around the visible iris
    // so that the illuminated eye remains legible at combat scale.
    poly(f[2],-25,-12,-11,-23,1,-16,16,-22,8,-11,14,-3,4,9,-11,13,-23,6)
    poly(f[6],-23,-15,-18,-19,-11,-21,-15,-13,-11,-17,-7,-19,-12,-11,-18,-7)
    poly(K,-28,-10,-19,-6,-18,1,-25,-2)
    line(r[5],-26,-7,-20,-4)
    line(g[7],-24,-6,-21,-5)
    poly(K,-15,-6,-9,-12,11,-17,8,-11,14,-12,4,-5,1,0,-10,4)
    poly(f[1],-14,-5,-6,0,3,-2,10,-7,4,1,-2,2,0,5,-9,3)
    if(!closing){
      poly(r[4],-14,-6,-8,-8,3,-11,-2,-4,-9,-2)
      poly(g[6],-13,-6,-4,-8,1,-10,-4,-5,-8,-4)
      line(g[8],-12,-6,-6,-7,-3,-8)
      dot(g[9],-7,-5,1)
      if(searing)line(g[8],-14,-6,-9,-5,-3,-6,6,-11)
    }else line(g[5],-12,-4,-7,-5,1,-9)
    line(f[4],-7,1,-3,0,0,-3,5,-5,7,-8)
    poly(f[7],-15,-7,-11,-14,-11,-11,-4,-16,6,-19,14,-20,5,-15,10,-14,-2,-10,-8,-9)
    line(f[9],-11,-10,0,-16,8,-18)
    line(f[5],-21,-9,-23,-14,-29,-18,-26,-12,-31,-15)
    line(f[9],-21,-9,-28,-14)
    // Ridged muzzle, flared nostril and smaller incisors.
    poly(f[5],-33,-1,-23,-6,-20,-9,-16,-6,-18,-4,-11,0,-15,0,-4,4,-7,9,-15,10,-24,8,-32,10)
    poly(f[7],-35,0,-25,-3,-20,-7,-21,-3,-16,-2,-20,-1,-13,2,-22,3,-24,6,-33,5)
    poly(f[8],-34,1,-27,-1,-23,0,-18,4,-12,2,-13,5,-8,6,-19,6,-24,9,-32,9,-37,6)
    line(f[9],-35,5,-32,7,-25,7,-22,6)
    poly(K,-39,-1,-34,-3,-27,-2,-25,0,-30,5,-36,6,-40,3)
    poly(f[3],-38,-1,-34,-2,-28,-1,-30,1,-35,0)
    line(f[6],-37,-1,-32,-2,-30,-1)
    line(f[2],-28,0,-31,1,-32,3)
    for(const [u,v] of [[-23,4],[-26,5],[-22,6],[-18,4]])dot(f[3],u,v)
    line(K,-36,9,-26,10,-21,8,-12,8,-4,5)
    for(let k=0;k<3;k++)poly(g[8],-31+4*k,10,-29+4*k,10,-30+4*k,13-k%2)
    poly(K,-17,8,-8,7,-13,18,-24,27,-21,20)
    poly(g[6],-17,8,-10,8,-14,18,-22,25,-19,17)
    poly(f[9],-17,8,-13,8,-16,16,-22,25)
    poly(m[7],-37,9,-34,9,-35,17)
    line(f[9],-37,9,-35,17)
    ripple([3,3],[19,17],6,-3,f,1)
    ripple([6,-2],[29,3],6,-3,f,2)
    ripple([2,7],[12,28],7,-3,f,2)
    line(f[8],0,4,5,5,9,11,16,14)
    line(f[6],-3,12,1,19,8,22,6,23,13,31)
    // Thin broken edges keep the outer locks distinct against the dark chest.
    line(f[7],-4,10,-2,15,5,18,8,22,14,24)
    line(f[6],-12,22,-12,28,-15,31)
    line(f[5],-3,20,-4,26,1,31,-2,30,-1,36)
    // Horn socket and central faceted gem.
    horn(false)
    stud(16,-13,11,g)
    stud(16,-13,8,m)
    poly(g[5],16,-21,23,-13,16,-5,9,-13)
    poly(i[3],16,-19,21,-13,16,-7,11,-13)
    poly(i[6],16,-19,16,-12,12,-13)
    poly(i[8],16,-19,19,-14,16,-12)
    line(g[8],10,-13,16,-20,19,-17)
    dot(i[9],15,-15)
    // Short crown of ice protects the brow between both horns.
    shard([-15,-18],[-24,-32],4,i,-1)
    shard([-9,-19],[-3,-41],6)
    shard([-5,-20],[7,-33],4)
    poly(g[3],-25,-21,-14,-17,-5,-20,-12,-12)
    line(g[7],-24,-21,-14,-17,-7,-20)
    line(g[6],-16,-16,-12,-13,-8,-17)
    dot(i[8],-13,-16)
  })
}

function glacierShoulder(base,turn,far){
  local(base,turn,()=>{
    for(let j=0;j<4;j++)shard([-15+j*9,-11],[-7+j*13,-38+j*6],6,i,far?-2:-1)
    for(let j=0;j<5;j++)ripple([-18+8*j,-9],[-17+10*j,17+j%2*5],8,-4,f,1-j%2)
    // Three overlapping, riveted plates, with a copper binding.
    for(let n=2;n>=0;n--)local([n*2,n*6],n*4,()=>{
      poly(K,-27,3,-23,-15,-12,-24,6,-25,20,-16,28,-1,30,9,13,3,1,6,-8,1)
      poly(m[2],-25,2,-22,-14,-11,-22,6,-23,18,-15,26,-2,28,7,13,1,2,4,-8,-1)
      poly(m[4],-24,-3,-20,-14,-11,-21,7,-21,17,-14,24,-2,12,-9,16,-3,3,-8,-8,-5)
      poly(m[6],-22,-6,-18,-15,-11,-21,0,-21,-10,-15,-5,-16,-11,-10)
      poly(f[1],-8,-3,-2,-11,2,-18,9,-10,20,-4,14,1,7,-2,1,3)
      line(m[8],-23,-12,-11,-22,5,-23,16,-17)
      line(g[3],-25,-1,-9,-4,1,1,12,-1,26,4)
      line(g[6],-25,1,-9,-2,1,3,12,1,27,6)
      line(g[8],-24,1,-17,0,-13,-1)
      if(!n){
        for(let j of [-1,1])stud(j*15,-7+2*j,3,g)
        poly(K,-8,-6,-6,-17,0,-22,8,-15,10,-6,1,2)
        poly(g[5],-7,-6,-5,-16,0,-21,7,-15,9,-6,1,1)
        poly(g[2],-5,-6,-4,-15,0,-19,6,-14,7,-6,1,-1)
        poly(i[1],-3,-7,1,-16,5,-7,1,-3)
        line(i[7],-3,-8,1,-14,4,-8,1,-5,-1,-7)
        line(g[8],-7,-8,-5,-16,0,-20)
      }
    })
  },far?.84:1)
}
function glacierFist(hand,turn,far,splay){
  local(hand,turn,()=>{
    // Broad metal wrist cuff with an inset keeper. Rim light marks knuckles.
    poly(K,-20,-8,-17,-24,-12,-27,11,-26,20,-19,19,-5,12,0,-14,-2)
    poly(g[3],-18,-8,-15,-24,-11,-25,10,-24,18,-18,17,-6,12,-2,-14,-4)
    poly(m[2],-17,-10,-12,-21,5,-21,16,-16,15,-8,11,-5,-12,-7)
    poly(m[4],-16,-9,-12,-19,1,-21,-5,-15,-7,-8)
    line(g[7],-17,-18,-12,-24,7,-23,15,-19)
    line(g[5],-17,-14,-11,-21,7,-20,17,-15)
    line(g[7],-17,-7,-11,-5,10,-4,17,-7)
    line(g[2],-16,-4,-8,-2,9,-1)
    for(let j of [-1,1])stud(11*j-1,-13,3)
    poly(K,-7,-9,-5,-23,5,-22,7,-9,0,-3)
    poly(g[4],-6,-9,-4,-22,4,-21,6,-9,0,-5)
    line(g[7],-5,-9,-4,-21,3,-20)
    stud(0,-13,4,m)
    line(i[6],-2,-13,0,-15,2,-13,0,-11,-2,-13)
    poly(K,-19,-6,14,-4,18,5,13,14,-10,14,-20,7)
    poly(f[3],-17,-5,10,-3,17,4,13,11,-11,13,-19,5)
    for(let j=-1;j<=1;j++){
      const u=j*11,h=-Math.abs(j)*2
      local([u,h],-j*splay,()=>{
        ripple([2,-2],[-3,12],7,1,f,1-j%2)
        poly(f[1],-6,3,-2,1,4,4,3,8,-5,11,-8,9)
        line(f[6],-7,3,-3,2,3,4)
        poly(K,-8,8,-5,4,0,4,5,8,3,16,-4,22,-13,24,-8,16)
        poly(m[4],-7,8,-4,5,-1,5,4,8,2,15,-4,21,-12,23,-7,16)
        poly(f[7],-6,8,-4,6,-1,6,0,13,-5,19,-11,23,-6,15)
        poly(f[9],-6,8,-3,6,-3,12,-6,17,-5,12)
        line(i[7],-11,23,-4,19,1,15)
        line(f[1],-4,20,0,14,1,9)
      })
    }
    line(f[7],-12,-1,-2,0,7,-1)
  },far?.85:1)
}
function padlock(lock,tilt){
  local(lock,tilt,()=>{
    border(K,4,-8,-6,-7,-16,0,-19,7,-16,8,-5)
    border(g[3],2,-8,-6,-7,-16,0,-19,7,-16,8,-5)
    line(g[8],-9,-8,-8,-17,1,-20,6,-17)
    line(g[6],-6,-11,-5,-15,0,-17)
    poly(K,-15,-11,14,-11,15,6,9,13,0,17,-14,8)
    poly(g[2],-14,-10,13,-10,14,5,8,12,0,15,-13,7)
    poly(g[5],-13,-9,12,-9,12,5,0,13,-12,6)
    poly(g[6],-13,-9,12,-9,6,-7,-9,-5,-10,5,-12,6)
    poly(g[4],-9,-5,10,-7,9,4,0,11,-8,5)
    line(g[8],-13,4,-13,-9,9,-9)
    line(g[2],-9,-6,0,-7,9,-6,9,3,0,11,-9,5,-9,-6)
    line(g[7],-10,4,0,12,9,6)
    circle(K,0,0,4);poly(K,-1,0,1,0,3,7,-3,7)
    line(g[7],4,-3,5,0,3,3,4,7,-3,8)
    dot(r[5],-1,-1)
    for(let j of [-1,1])stud(10*j,-6,2)
  })
}
function warden(){
  const {row,t}=scene
  const [x,y,hx,hy,tilt,jaw,lx,ly,swing]=wardenKeys[row][t]
  const lock=[lx,ly]
  wardenAnchors.push({lock})
  const rush=row===1?at(0,0,3,22,24,19,8,0):0
  const tense=row===1?at(2,8,12,4,1,0,0,0):0
  const hurt=row===2?at(4,9,8,5,-1,-3,-2,0):0
  // The back feet stay planted through anticipation and kick off at frame 3.
  for(let side of [-1,1]){
    const far=side<0
    const knee=[x+side*21+(far?-3:8)+rush*.7,y+30-(far?2:0)]
    const ankle=[100+side*24+(far?-rush*.6:rush*.7),148-(far?5:0)-(rush>20&&!far&&t===3?7:0)]
    beam(f[0],[x+side*9,y+15],knee,16,14)
    circle(f[2],...knee,14,14)
    beam(f[2],knee,ankle,12,10)
    for(let j=-1;j<=1;j++)ripple(plus(knee,6*j,-8),plus(knee,8*j,12),6,-3,f,j===-1?0:-2)
    paw(...plus(ankle,0,10),1.6,far)
    local(ankle,5,()=>{
      border(m[0],4,-9,-6,8,-6)
      line(g[6],-10,-8,0,-6,8,-8);line(g[4],-9,-4,1,-2,8,-4)
      stud(0,-5,2)
    })
  }
  function arm(far){
    const base=[x+(far?-32:32),y-(far?8:13)-tense*.4]
    const hand=far?[39-rush*.28+tense*.8+hurt*.6,136-M(0,rush-17)*.6]:
      [142+tense*.75+hurt*.5-rush*.38,134-(rush>20?15:rush>10?4:0)-M(0,hurt)*1.5]
    const elbow=far?[40+tense*.7-rush*.5,108-M(0,hurt)]:
      [151+tense*.65+hurt*.5-rush*.18,105+tense*.5-M(0,hurt)-rush*.55]
    beam(f[0],base,elbow,22,17)
    beam(f[1],elbow,hand,17,16)
    circle(f[2],...elbow,17,17)
    for(let j=-1;j<=1;j++)ripple(plus(base,j*10,-7),plus(elbow,j*12,7),10,-5,f,far?-2:0)
    for(let j=-1;j<=1;j++)ripple(plus(elbow,j*8,-6),plus(hand,j*10,3),8,-5,f,far?-2:-1)
    glacierShoulder(base,(far?-20:6)+tilt*.42,far)
    const handAngle=far?8+tense*.6-rush*.3:10-rush*1.4+hurt*1.2
    glacierFist(hand,handAngle,far,3+tense*.4+rush*.52)
  }
  arm(true)
  // High asymmetric crown. The crystal cluster leans back as the head drops.
  const back=x+10
  const crest=[[-21,-5,8,-53,8],[-6,0,26,-60,9],[7,8,35,-48,9],
               [10,8,58,-40,8],[16,11,60,-22,6],[20,16,66,-11,5]]
  const top=y-20
  for(let j=0;j<crest.length;j++){
    const [u,v,p,q,w]=crest[j]
    const tip=[Math.min(179,back+p+tense*.7+rush*.9),M(6,top+q+tense+rush*.5)]
    shard([back+u,top+v],tip,w,i,j%2?-1:0)
    if(j<4)line(i[8],...plus(tip,-1,3),...plus(tip,-2,7))
  }
  local([x,y],tilt*.2,()=>{
    poly(f[0],-45,-9,-32,-29,-7,-38,22,-34,43,-14,32,17,13,39,-15,42,-32,20)
    poly(f[3],-36,-8,-24,-24,16,-28,34,-10,23,16,2,26,-21,21)
    for(let j=0;j<7;j++){
      const u=j*9-27
      ripple([u,-16],[u*1.14+3,24-Math.abs(j-3)*4+j%2*5],9,-5,f,1-j%3)
    }
    for(let j=0;j<5;j++)ripple([-11+j*6,5],[-16+j*9,41-Math.abs(j-2)*6+j%2*5],7,-2,f,-j%2)
    for(let j=0;j<4;j++)ripple([j*7-10,-27],[30+j*4,-21+j*8],8,-3,f,1-j%2)
  })
  arm(false)
  chain([x-31,y+2],lock,5);chain([x+33,y-3],lock,7)
  wardenHead([hx,hy],tilt,jaw)
  padlock(lock,swing)
}
const actors={ICE_WOLF:wolf,ICE_OWL:owl,ICE_GOLEM:golem,ICE_LANCER:lancer,ICE_WARDEN:warden}
const slots=['idle','attack','hurt']
const contact=new PNG({width:192*5,height:192*4})
function verify(image,encoded,name){
  const disk=PNG.sync.read(encoded)
  assert(disk.width===image.width && disk.height===image.height && disk.data.equals(image.data),name)
}
function deliver(file,image,compare=check){
  if(compare)verify(image,fs.readFileSync(file),file)
  else fs.writeFileSync(file,PNG.sync.write(image))
}
function preview(im,x,y,col,row){
  for(let v=0;v<S;v++)for(let u=0;u<S;u++){
    const c=im.data.readUInt32BE(4*((v+y)*im.width+u+x))
    const base=(col+row)%2===0?0x414664:0x30354f
    contact.data.writeUInt32BE(c||base*256+255,4*((row*S+v)*contact.width+col*S+u))
  }
}
for(const [index,[name,draw]] of Object.entries(actors).entries()){
  let bounds
  const boss=name==='ICE_WARDEN',compare=check||(onlyBoss&&!boss)
  const atlas=new PNG({width:S*8,height:S*3})
  for(let row=0;row<3;row++){
    scene.row=row
    const strip=new PNG({width:S*8,height:S})
    const unique=new Set()
    for(let t=0;t<8;t++){
      scene.t=t;surface=new Uint32Array(S*S);outline=0
      draw()
      const dx=[1,-1,-S,S]
      let left=S,top=S,right=0,bottom=0
      for(let n=0;n<S*S;n++){
        const x=n%S,y=Math.floor(n/S)
        const p=surface[n]||(dx.some(d=>surface[n+d])?K:0)
        if(!p)continue
        strip.data.writeUInt32BE(p*256+255,4*(y*strip.width+t*S+x))
        left=Math.min(left,x);top=Math.min(top,y);right=M(right,x);bottom=M(bottom,y)
      }
      assert(!outline && left>0 && right<S-1 && top>0 && bottom<S-1 && left<right,
        name+' '+slots[row]+' '+t+' is empty or clipped')
      if(!row&&!t)bounds=[left,top,right,bottom]
      if(!row&&!t)preview(strip,t*S,0,index,0)
      if(row===1&&(t===1||t===3))preview(strip,t*S,0,index,t===1?1:2)
      if(row===2&&t===1)preview(strip,t*S,0,index,3)
      unique.add(Buffer.from(surface.buffer).toString('base64'))
    }
    assert.strictEqual(unique.size,8,name+' '+slots[row]+' repeated pose')
    PNG.bitblt(strip,atlas,0,0,S*8,S,0,S*row)
    const layer={name:slots[row],opacity:1,frameCount:8,chunks:[{layout:Array.from({length:8},(_,k)=>[k]),base64PNG:'data:image/png;base64,'+PNG.sync.write(strip).toString('base64')}]}
    const project={modelVersion:2,piskel:{name:name+' - '+slots[row],description:'Deck Adventure',fps:[7,20,25][row],height:S,width:S,layers:[JSON.stringify(layer)],hiddenFrames:[]}}
    const file=path.join(edit,name+'-'+slots[row]+'.piskel')
    if(compare){
      const decoded=JSON.parse(fs.readFileSync(file,'utf8')).piskel
      assert(decoded.width===S && decoded.height===S && decoded.fps===project.piskel.fps,file)
      const source=JSON.parse(decoded.layers[0])
      assert(source.frameCount===8 && source.chunks.length===1,file)
      assert.deepStrictEqual(source.chunks[0].layout,layer.chunks[0].layout)
      verify(strip,Buffer.from(source.chunks[0].base64PNG.split(',')[1],'base64'),file)
    }else fs.writeFileSync(file,JSON.stringify(project))
  }
  const [left,top,right,bottom]=bounds
  const half=boss?88:M(96-left,right-95),w=half*2,h=boss?151:160-top
  assert(bottom<160,name+' below pivot')
  const portrait=new PNG({width:w,height:h})
  assert(left>=96-half && right<96+half && top>=160-h,name+' portrait clipped')
  PNG.bitblt(atlas,portrait,96-half,160-h,w,h,0,0)
  deliver(path.join(asset,'actors',name+'.png'),portrait,compare)
  deliver(path.join(asset,'motion',name+'.png'),atlas,compare)
  if(boss&&!check){
    const board=new PNG({width:4*S,height:6*S})
    for(let frame=0;frame<24;frame++){
      for(let v=0;v<S;v++)for(let u=0;u<S;u++){
        const x=frame%4*S+u,y=Math.floor(frame/4)*S+v
        const texel=atlas.data.readUInt32BE(4*((Math.floor(frame/8)*S+v)*atlas.width+frame%8*S+u))
        const base=(frame%4+Math.floor(frame/4))%2===0?0x323956:0x282d48
        board.data.writeUInt32BE(texel||base*256+255,4*(y*board.width+x))
      }
    }
    deliver(path.join(proof,'warden-24-3x.png'),enlarge(board,3))
    deliver(path.join(proof,'warden-24.png'),board)
    fs.writeFileSync(path.join(proof,'warden-anchors.json'),JSON.stringify(wardenAnchors,null,2))
  }
  console.log(compare?'Verified':'Saved',name,w,h,bounds)
}
function enlarge(im,scale){
  const output=new PNG({width:im.width*scale,height:im.height*scale})
  for(let y=0;y<output.height;y++)for(let x=0;x<output.width;x++)
    output.data.writeUInt32BE(im.data.readUInt32BE((Math.floor(y/scale)*im.width+Math.floor(x/scale))*4),(y*output.width+x)*4)
  return output
}
if(!check){
  deliver(path.join(proof,'contact.png'),contact)
  deliver(path.join(proof,'contact-2x.png'),enlarge(contact,2))
}
