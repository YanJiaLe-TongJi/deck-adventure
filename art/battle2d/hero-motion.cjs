// River Town swordsman. Only the old gloves, sleeves and trouser folds
// come from the 94 x 106 reference. The front-facing shapes are authored
// in swordsman.cjs and swordsman-face.cjs and share the body anchors.
const {PNG} = require('pngjs')
const fs = require('fs')
const path = require('path')
const root = path.resolve(__dirname,'../..')
const src = PNG.sync.read(fs.readFileSync(path.join(root,'scene/chapter1/Assets/battle_traveler.png')))
const file = path.join(root,'out/lan/pixelqa/motion/traveler.png')
const n = 192, sheet = new PNG({width:n*8,height:n*3})
const planes = new PNG({width:n*8,height:n*6})
const D = Math.PI/180, sin = Math.sin, cos = Math.cos, round = Math.round
const sw=src.width,sh=src.height
if(sw!==94||sh!==106) throw Error('Wrong traveller atlas')

const read = (x,y)=>src.data.readUInt32BE(4*(x+y*sw))
function material(x,y) {
  if(x>=65&&y<58) {
    if(x>=68&&x<=75&&y>=44&&y<=50)return 'glove'
    if(x<=67&&y>=44&&y<=50)return 'sleeve'
    return
  }
  if(y<29 || (x<33&&y<37) || (x<=20&&y<=40) || (x<=10&&y<=51) || y>=96) return
  if(y>=81)return x<40?'shinL':'shinR'
  if(y>=66 && x>=47 && y>=round(69-Math.max(0,x-50)*.36))return 'kneeR'
  if(y>=72 && x<39&&y>=70+Math.abs(x-30)*.42)return 'kneeL'
  if(y>=57&&y<=63&&x<=23)return 'fist'
  if(y>=45&&y<=56&&x<=31-Math.min(4,Math.max(0,y-47)))return 'elbowL'
  if(x<=32 && y>=35&&y<=46)return 'armL'
  if(y>=43&&x>=53 && y<=53 && x+y>=100)return 'sleeve'
  if(y>=29 && x>=46 && (x+y>=81||x>=50)&&y<=45)return 'armR'
  return
}
const masks = Object.create(null)
for(let y=0;y<sh;y++)for(let x=0;x<sw;x++){
  if(!(read(x,y)&255))continue
  const key=material(x,y)
  if(!key)continue
  const s=masks[key] ||= {l:x,t:y,r:x,b:y,map:new Uint8Array(sw*sh)}
  s.l=Math.min(s.l,x);s.t=Math.min(s.t,y);s.r=Math.max(s.r,x);s.b=Math.max(s.b,y)
  s.map[x+y*sw]=1
}

let frame
const rgb=c=>c*256+255
const ink=0x120d16, plum=0x27131b, bone=0xf2d4ad
function dot(x,y,c) {
  x=round(x)+49;y=round(y)+54
  if(x>=0&&y>=0&&x<n&&y<n)frame[x+y*n]=c
}
function line(a,b,c) {
  const dx=b[0]-a[0],dy=b[1]-a[1],len=Math.ceil(Math.max(Math.abs(dx),Math.abs(dy)))||1
  for(let j=0;j<=len;j++)dot(a[0]+dx*j/len,a[1]+dy*j/len,rgb(c))
}
function poly(c,...vertices) {
  const v=vertices.map(pair=>pair.map(round)),ys=v.map(q=>q[1])
  for(let y=Math.min(...ys);y<Math.max(...ys);y++){
    const cross=[]
    for(let i=0;i<v.length;i++){
      const [x1,y1]=v[i],[x2,y2]=v[(i+1)%v.length]
      if((y1<=y)!==(y2<=y))cross.push(x1+(x2-x1)*(y-y1)/(y2-y1))
    }
    cross.sort((a,b)=>a-b)
    for(let j=0;j<cross.length;j+=2)line([cross[j],y],[cross[j+1],y],c)
  }
  for(let i=0;i<v.length;i++)line(v[i],v[(i+1)%v.length],c)
}
function oval([x,y],w,h,c) {
  for(let j=-h;j<=h;j++){
    const dx=w*Math.sqrt(1-j*j/(h*h))
    line([x-dx,y+j],[x+dx,y+j],c)
  }
}
function pivot([u,v],[x,y],angle){
  const c=cos(angle*D),s=sin(angle*D)
  return (a,b)=>[x+(a-u)*c-(b-v)*s,y+(b-v)*c+(a-u)*s]
}
function cover(a,b,r1,r2,col,inner){
  const dx=b[0]-a[0],dy=b[1]-a[1],d=Math.hypot(dx,dy)||1
  const m=(u,w)=>[u[0]-dy/d*w,u[1]+dx/d*w]
  poly(col,m(a,-r1),m(a,r1),m(b,r2),m(b,-r2))
  if(inner)poly(inner,m(a,1-r1),m(a,r1-1),m(b,r2-1),m(b,1-r2))
}
// Rasterize each cut-out from its two joint positions. Sampling the source
// at integer grid centres preserves its indexed highlights and exact alpha.
function limb(key,from,to,a,b,width=1) {
  const part=masks[key]
  const dx=to[0]-from[0],dy=to[1]-from[1],l=Math.hypot(dx,dy)
  const ex=b[0]-a[0],ey=b[1]-a[1],h=Math.hypot(ex,ey)
  const c=dx/l,s=dy/l,co=ex/h,si=ey/h
  let right=-Infinity,bottom=-Infinity,left=Infinity,top=Infinity
  for(const x of [part.l-1,part.r+1])for(const y of [part.t-1,part.b+1]){
    const r=(x-from[0])*c+(y-from[1])*s,t=(y-from[1])*c-(x-from[0])*s
    const px=a[0]+r*ex/l-t*si*width,py=a[1]+r*ey/l+t*co*width
    right=Math.max(right,px);left=Math.min(left,px)
    bottom=Math.max(bottom,py);top=Math.min(top,py)
  }
  for(let y=Math.floor(top);y<=bottom;y++)for(let x=Math.floor(left);x<=right;x++){
    const u=((x-a[0])*co+(y-a[1])*si)*l/h,v=((y-a[1])*co-(x-a[0])*si)/width
    const sx=round(from[0]+u*c-v*s),sy=round(from[1]+u*s+v*c)
    if(sx>=0&&sy>=0&&sx<sw&&sy<sh&&part.map[sx+sw*sy])dot(x,y,read(sx,sy))
  }
}
function fixed(key,point,at,angle=0){
  limb(key,point,[point[0]+10,point[1]],at,[at[0]+10*cos(angle*D),at[1]+10*sin(angle*D)])
}
function foot(side,hip,knee,ankle) {
  const left=side==='L'
  const ps=left?[[33,66],[25,82],[18,96]]:[[51,66],[58,82],[58,96]]
  cover(hip,knee,7,6,ink,left?0x29191d:0x423033)
  cover(knee,ankle,5,4,ink,0x392024)
  oval(knee,6,5,ink)
  oval(ankle,4,4,0x341c20)
  limb('knee'+side,ps[0],ps[1],hip,knee)
  limb('shin'+side,ps[1],ps[2],knee,ankle)
  art.leg(left,knee,ankle)
}
function leftArm(shoulder,elbow,fist){
  cover(shoulder,elbow,5,5,ink,0x261b22)
  cover(elbow,fist,5,3,ink,0x3b2123)
  oval(fist,4,3,ink)
  limb('armL',[30,37],[24,48],shoulder,elbow)
  limb('elbowL',[24,48],[18,60],elbow,fist)
  fixed('fist',[18,60],fist)
  art.bracer(elbow,fist)
}
function swordArm(shoulder,elbow,palm){
  cover(shoulder,elbow,7,5,ink,0x35262c)
  cover(elbow,palm,5,4,ink,0x4e2a24)
  oval(elbow,5,5,ink);oval(elbow,4,4,0x3b272a)
  limb('armR',[53,34],[59,47],shoulder,elbow)
  limb('sleeve',[59,47],[72,47],elbow,palm)
  art.bracer(elbow,palm)
}
function cloak(anchor,[reach,rise,wave,tip]) {
  // Separate top fold, shadowed underside, torn tails and silk highlights.
  const at=(u,v)=>[anchor[0]-reach*u/39,anchor[1]+v+rise*(u/39)**2+wave*sin(u*.21)*(u/39)+tip*Math.max(0,(u-32)/7)]
  const paint=(col,...points)=>poly(col,...points.map(([u,v])=>at(u,v)))
  paint(0x1a0915,[-3,-3],[6,-4],[10,-2],[21,-10],[26,-10],[34,-6],[38,2],[34,-1],[28,-2],[22,1],[17,-1],[25,3],[32,3],[38,8],[39,14],[36,10],[33,10],[34,14],[30,20],[30,13],[27,9],[22,11],[15,6],[9,3],[6,6],[-1,4])
  paint(0x390f1e,[4,-3],[14,-3],[24,-9],[32,-6],[36,-1],[28,-3],[24,-2],[16,-1],[23,1],[27,5],[18,8],[11,3],[5,5])
  paint(0x581423,[1,0],[10,-1],[19,-7],[26,-9],[32,-6],[36,-1],[29,-5],[22,-4],[15,-1],[10,1])
  paint(0x791f2d,[9,-1],[19,-7],[24,-9],[32,-6],[35,-3],[30,-5],[22,-5],[14,-1])
  paint(0x9b2b36,[14,-4],[21,-8],[25,-9],[31,-6],[24,-7],[19,-6])
  paint(0x390c1b,[10,2],[18,2],[26,4],[32,5],[37,10],[32,9],[33,13],[31,17],[30,11],[25,8],[22,10],[15,7])
  paint(0x581321,[2,-2],[8,2],[15,2],[24,2],[30,3],[36,7],[38,11],[33,8],[29,8],[24,9],[19,7],[12,5],[8,3],[3,4])
  paint(0x832332,[10,4],[20,2],[31,4],[35,7],[30,6],[25,8],[20,7],[23,6],[15,4])
  paint(0x9c3038,[19,3],[26,2],[31,4],[25,4],[22,5])
  paint(0x6c1c2c,[33,7],[36,7],[38,12],[36,9],[33,9])
  paint(0x270d19,[-2,-2],[5,-1],[12,2],[17,0],[12,4],[5,5],[-1,4])
}
function sword(palm,angle,glint) {
  const at=pivot([0,0],palm,angle)
  const inked=(col,...points)=>poly(col,...points.map(q=>at(...q)))
  inked(ink,[-11,-2],[10,-2],[10,2],[-11,2])
  line(at(-9,0),at(8,0),0x845138)
  oval(at(-10,0),3,3,ink);oval(at(-10,0),2,2,0x7c4b39);dot(...at(-10,-1),rgb(0xe4b587))
  inked(ink,[6,-3],[30,-3],[37,-1],[38,0],[30,4],[6,4])
  inked(0x493539,[7,0],[35,0],[30,3],[7,3])
  inked(0x866354,[7,-2],[29,-2],[36,0],[7,1])
  inked(0xcc9e7b,[7,-2],[30,-2],[36,0],[7,0])
  line(at(8,-2),at(30,-2),glint?0xfff3ca:0xd4b290)
  line(at(14,0),at(35,0),glint?0xffe1ae:0xffdab5)
  line(at(10,2),at(27,2),0x714f43)
  line(at(16,-2),at(21,-2),bone)
  inked(ink,[4,-9],[8,-7],[8,7],[6,9],[4,7])
  inked(0x763924,[5,-8],[7,-7],[7,7],[5,8])
  line(at(7,-6),at(7,6),0xc78b5c)
  oval(at(6,0),2,2,0x996245);dot(...at(7,-1),rgb(0xf6ce8b))
  oval(palm,4,4,ink)
  fixed('glove',[72,47],palm,Math.min(48,Math.max(-42,(angle+55)*.56)))
  const k=pivot([0,0],palm,angle+52)
  for(let i=0;i<3;i++){
    line(k(i-2,-3),k(i-2,-1),i===0?0x643b2b:0x925537)
    dot(...k(i-2,-3),rgb(i===1?0xd4915e:0xb97550))
  }
}



// Angles measured clockwise. Key each chain separately: core and head,
// blade, striking elbow and grip, off hand, both knees and feet, scarf, hair.
const idle = [
 [42,54, 0, 0,-54,[59,47],[71,47],[24,48],[18,60],[25,82],[58,82],[18,96],[58,96],[36, 0, 0,0],0],
 [42,53, 1,-1,-56,[59,46],[72,46],[24,47],[18,59],[25,81],[58,82],[18,96],[58,96],[37,-2, 1,0],1],
 [42,52, 1,-2,-58,[59,45],[72,44],[24,46],[18,58],[26,81],[57,81],[18,96],[58,96],[39,-4, 2,1],2],
 [42,52, 0,-2,-59,[58,45],[71,44],[24,46],[19,58],[26,81],[57,81],[18,96],[58,96],[40,-4, 1,2],3],
 [42,53,-1, 0,-57,[58,46],[71,45],[23,47],[18,59],[25,81],[57,82],[18,96],[58,96],[40,-3,-2,1],2],
 [42,54,-1, 1,-54,[58,47],[71,47],[23,48],[17,60],[25,82],[58,82],[18,96],[58,96],[39, 0,-2,0],0],
 [42,55, 0, 2,-51,[59,48],[72,48],[24,49],[17,61],[24,82],[59,83],[18,96],[58,96],[38, 2,-1,1],-1],
 [42,55, 1, 1,-52,[60,48],[73,48],[24,49],[18,61],[24,82],[59,83],[18,96],[58,96],[37, 2, 0,0],-1]
]
const strike = [
 [39,57,-6, 0, -91,[58,42],[64,30],[22,49],[14,60],[22,83],[59,83],[18,96],[58,96],[35,  5, 2,2],-1],
 [36,58,-13,-7,-143,[48,26],[46,12],[21,49],[11,58],[18,84],[57,81],[18,96],[58,95],[33,  9, 1,3],0],
 [45,55, 9, 5, -91,[71,29],[74,14],[21,46],[ 9,52],[25,81],[68,79],[18,96],[67,91],[46,  1,-2,1],3],
 [53,59,26,15,   5,[86,51],[102,49],[33,46],[19,54],[31,85],[78,81],[17,96],[76,96],[63,-11,-1,1],5],
 [55,61,30,21,  54,[84,61],[96,68],[36,45],[22,52],[32,87],[80,82],[18,96],[76,96],[65,-16, 2,-2],6],
 [52,60,20,13,  72,[74,63],[84,67],[32,45],[18,48],[30,86],[76,83],[18,96],[75,96],[58,-13, 3,-3],5],
 [46,56,10, 5,  10,[67,53],[81,55],[28,47],[17,52],[26,82],[65,81],[18,96],[66,93],[48, -6,-2,-2],2],
 [43,54, 2, 0, -41,[61,47],[74,48],[24,48],[18,58],[25,82],[59,82],[18,96],[59,96],[40,  1,-2,1],0]
]
const recoil = [
 [39,55,-15,-17,-76,[55,47],[63,36],[19,47],[10,54],[21,83],[57,82],[18,96],[58,96],[36, 2,1, 0],1],
 [34,57,-29,-34,-104,[42,49],[53,37],[12,56],[ 4,63],[17,84],[53,82],[15,96],[58,96],[29,10,2, 3],-4],
 [33,59,-24,-26,-100,[42,50],[53,38],[10,56],[ 1,62],[15,85],[52,83],[13,96],[58,96],[30,14,0, 2],-3],
 [34,61,-12,-10,-93,[48,53],[58,41],[13,55],[ 4,63],[17,86],[55,85],[13,96],[56,96],[34,12,-1,2],-1],
 [36,61, -1,  8,-81,[52,55],[62,44],[17,56],[10,67],[19,86],[57,85],[13,96],[56,96],[39, 6,-1,1],2],
 [39,59,  5,  9,-69,[57,53],[67,47],[21,53],[15,65],[21,84],[59,84],[15,95],[57,96],[42, 1,1,-1],3],
 [41,56,  4,  6,-57,[59,50],[71,48],[23,50],[17,62],[24,83],[59,83],[17,96],[58,96],[41,-2,2,-2],2],
 [42,54,  1,  2,-53,[59,47],[72,47],[24,48],[18,60],[25,82],[58,82],[18,96],[58,96],[39,-1,1,-1],0]
]

// A narrow outer accent, broad warm half-tone and ivory cutting edge.
// Taper back towards the actual point of the raised sword.
function arc(o,palm,angle,k){
  const [tx,ty]=pivot([0,0],palm,angle)(37,0)
  const r=Math.hypot(tx-o[0],ty-o[1]),a=Math.atan2(ty-o[1],tx-o[0])
  const sweep=[0,0,1.12,1.98,1.34,.54][k],w=[0,0,5,14,10,3][k]
  const at=(t,d)=>[o[0]+(r-d)*cos(a-sweep*t),o[1]+(r-d)*sin(a-sweep*t)]
  function slash(c,lo,hi,b,h) {
    const V=[],U=[]
    for(let j=0;j<=26;j++){
      const u=j/26,t=lo+u*(hi-lo),offset=3*t+16*t*t+b
      V.push(at(t,offset))
      U.push(at(t,offset+h*w*Math.pow(1-u,.69)*(.52+.65*sin(u*Math.PI))))
    }
    poly(c,...V,...U.reverse())
  }
  slash(0xae4e26,.01,1,0,1)
  slash(0xee8a38,.01,.94,0,.82)
  slash(0xffc65a,0,.87,0,.56)
  slash(0xffefd0,0,.74,0,.32)
  if(k===3||k===4){
    slash(0xffc479,.23,.78,-4,.07)
    slash(0xffdb84,.53,.86,12,.08)
    slash(0xffecb4,.12,.39,w+1,.08)
  }
}

// Reject isolated stair steps left by a rotated hair tip. Deliberate blade
// streaks each occupy a continuous path of thirty or more pixels.
function tidy(){
  const mark=new Uint8Array(n*n)
  for(let i=0;i<n*n;i++){
    if(mark[i]||!frame[i])continue
    const q=[i]
    mark[i]=1
    for(let j=0;j<q.length;j++){
      for(const d of [-1,-n,1,n,-n+1,-n-1,n-1,n+1]){
        const z=q[j]+d
        if(frame[z]&&!mark[z]){q.push(z);mark[z]=1}
      }
    }
    if(q.length<=4)for(const z of q)frame[z]=0
  }
}

// Catch the flash on the sword arm, brow, and right-facing edges of the
// cuirass. Keep the outside ink line intact against a light battlefield.
function rim(phase,impact){
  const edge=impact?[0x8c3031,0xbd5943,0xffb973]:[0x8a4629,0xda823e,0xffdc93]
  const d=impact||phase===4?1:phase===2?-n:1-n
  for(let y=38;y<121;y++)for(let x=55;x<140;x++){
    const i=x+y*n,c=frame[i]
    if(!c||!(frame[i+d])||frame[i+2*d]||!frame[i-d])continue
    const r=c>>>24
    if(r<37||r>=205)continue
    if(phase!==3&&!impact&&r<68)continue
    frame[i]=rgb(edge[r<82?0:r<146?1:2])
  }
}

// Stamp armour pieces at their own anchors. The head has hand-drawn poses.
const art = require('./swordsman.cjs')({poly,line,dot,rgb,oval})
function layer(draw) {
  frame = new Uint32Array(n*n)
  draw()
  const pixels=frame
  const occupied=[]
  for(let i=0;i<pixels.length;i++)if(pixels[i])occupied.push(i)
  const x=occupied.map(i=>i%n-49),y=occupied.map(i=>Math.floor(i/n)-54)
  return {pixels,l:Math.min(...x)-1,r:Math.max(...x)+1,t:Math.min(...y)-1,b:Math.max(...y)+1}
}
const paintHead = require('./swordsman-face.cjs')
const chest=layer(art.plate),coat=layer(art.coat),pauldron=layer(art.shoulder),collar=layer(art.scarf)
function stamp(part,source,target,angle) {
  const forward=pivot(source,target,angle),inverse=pivot(target,source,-angle)
  const bounds=[forward(part.l,part.t),forward(part.l,part.b),forward(part.r,part.t),forward(part.r,part.b)]
  const minX=Math.floor(Math.min(...bounds.map(p=>p[0]))),maxX=Math.ceil(Math.max(...bounds.map(p=>p[0])))
  const minY=Math.floor(Math.min(...bounds.map(p=>p[1]))),maxY=Math.ceil(Math.max(...bounds.map(p=>p[1])))
  for(let y=minY;y<=maxY;y++)for(let x=minX;x<=maxX;x++){
    const [u,v]=inverse(x,y),c=part.pixels[round(u)+49+(round(v)+54)*n]
    if(c)dot(x,y,c)
  }
}
function render(row,k,pose){
  const [x,y,tilt,headAngle,angle,elbow,palm,farElbow,fist,kneeL,kneeR,ankleL,ankleR,wind,hair]=pose
  const waist=[x,y],hem=tilt*.27
  const P=pivot([42,54],waist,tilt),L=pivot([42,54],waist,hem)
  const neck=P(45,25),far=P(53,34),near=P(30,37)
  frame=new Uint32Array(n*n)
  // The loose ends of the scarf are on a separate depth plane. Actors
  // in the back row can strike without their faces disappearing in red.
  cloak(P(36,29),wind)
  tidy()
  const scarf=frame
  frame=new Uint32Array(n*n)
  const raised = row===1 && k===1
  if(row===1&&k>=2&&k<=5)arc(far,palm,angle,k)
  foot('L',L(33,66),kneeL,ankleL)
  foot('R',L(51,66),kneeR,ankleR)
  swordArm(far,elbow,palm)
  if(raised)sword(palm,angle,false)
  cover(P(42,37),waist,11,9,ink,0x30252a)
  cover(waist,L(42,64),10,12,ink,0x2d242b)
  cover(far,near,5,6,ink,0x2a1d24)
  stamp(chest,[42,54],waist,tilt)
  stamp(coat,[42,54],waist,hem)
  leftArm(near,farElbow,fist)
  stamp(pauldron,[42,54],waist,tilt)
  oval(neck,5,5,0x351321)
  stamp(collar,[42,54],waist,tilt)
  const expression=row===2&&k<=2?'hurt':row===1&&k>=2&&k<=4?'strike':'rest'
  // Translate the entire face once. Never round the eyes and jaw separately.
  const hx=round(neck[0]-45),hy=round(neck[1]-25)
  paintHead((tx,ty,color)=>dot(tx+hx,ty+hy,rgb(color)),expression,hair,headAngle)
  if(!raised)sword(palm,angle,row===1&&k>=2&&k<=4)
  tidy()
  if(row===1&&k>=2&&k<=4)rim(k,false)
  if(row===2&&k<=1)rim(k,true)
  for(let i=0;i<n*n;i++){
    const ix=(row*n+Math.floor(i/n))*sheet.width+k*n+i%n
    sheet.data.writeUInt32BE(frame[i]||scarf[i],4*ix)
    planes.data.writeUInt32BE(frame[i],4*ix)
    planes.data.writeUInt32BE(scarf[i],4*(ix+sheet.width*sheet.height))
  }
}
for(const [row,poses] of [idle,strike,recoil].entries()){
  poses.forEach((pose,k)=>render(row,k,pose))
}
fs.mkdirSync(path.dirname(file),{recursive:true})
fs.writeFileSync(file,PNG.sync.write(sheet))

fs.writeFileSync(path.join(path.dirname(file),'traveler-layers.png'),PNG.sync.write(planes))
