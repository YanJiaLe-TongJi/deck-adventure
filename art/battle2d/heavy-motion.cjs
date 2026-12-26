// Run from deck-adventure with node art/battle2d/heavy-motion.cjs.
// The authored coordinates below are pixels on the three original sprites.
// No interpolation of colours. Original pivots are (image width / 2, image height).
const { PNG } = require('pngjs');
const fs = require('fs');
const path = require('path');
const root = path.resolve(__dirname, '../..');
const out = path.join(root, 'out/lan/pixelqa/motion');
fs.mkdirSync(out, {recursive:true});
const S = 192, rnd = Math.round, rad = Math.PI / 180;
const black = 0x130e1aff;
const steel = [0x181221ff,0x302638ff,0x50475bff,0x928591ff,0xd2bbc1ff];
const leather = [0x160e10ff,0x321f1dff,0x583c32ff,0x826148ff,0xc6ac86ff];
const ember = [0x993126ff,0xe15021ff,0xff942dff,0xffde7eff,0xfffae0ff];
const frost = [0x515577ff,0x7b92baff,0x91cce9ff,0xcff8ffff,0xfffeecff];
const gold = [0x94602eff,0xb78a43ff,0xeeb457ff,0xffdf9cff,0xfffbdaff];
const src = name => PNG.sync.read(fs.readFileSync(path.join(root,'assets/battle2d/actors',name+'.png')));
function inside(x,y,a) {
  let hit=false;
  for (let i=0,j=a.length-2; i<a.length; j=i,i+=2) {
    if ((a[i+1]>y)!==(a[j+1]>y) && x<(a[j]-a[i])*(y-a[i+1])/(a[j+1]-a[i+1])+a[i]) hit=!hit;
  }
  return hit;
}
// The first mask at a pixel owns it: a moving grip cannot leave a copy on
// the chest. Plates below the removed pieces are painted separately.
function cut(original, masks) {
  const {width:w,height:h,data} = original, parts = {};
  for(const key of [...Object.keys(masks),'core']) parts[key]=new Uint32Array(w*h);
  for(let y=0;y<h;y++)for(let x=0;x<w;x++){
    const i=y*w+x, c=data.readUInt32BE(i*4);
    if(!(c&255)) continue;
    let key=Object.keys(masks).find(k=>inside(x+.5,y+.5,masks[k])) || 'core';
    // The diagonal outermost pixel of a blade or shaft belongs to its bone
    // even when it falls outside the centres of the polygon's scanline.
    if(masks.blade){
      if(key==='core' && y<36 && x<41)key='blade';
      if(key==='core' && y===36 && x<32)key='fist';
      if(key==='cape' && y<30)key='haft';
    }
    if(masks.shield && key==='core'){
      if(x>61 && y>=41 && !(x<=65&&y>=54))key='free';
      if(y>=81 && x<30)key='shield';
      if(y<19)key='head';
    }
    if(masks.shield && key==='bootL' && x<6 && y<89)key='shield';
    if(masks.pole && key==='core'){
      if(x<32 && y<41)key='pole';
      if(x>=65 && y<61)key='cape';
      if(y>62)key=x>=52?'bootR':'bootL';
    }
    if(masks.pole && key==='bootR' && x<57 && y>=65)key='pole';
    parts[key][i]=c;
  }
  return parts;
}
function canvas(original, atlas, row, index, masks) {
  const {width:w,height:h}=original, ox=96-w/2, oy=160-h;
  const buf=new Uint32Array(S*S);
  function dot(x,y,c) {
    x=rnd(x)+ox; y=rnd(y)+oy;
    if(x>=0&&x<S&&y>=0&&y<S)buf[y*S+x]=c;
  }
  function line(x,y,u,v,c,width=1) {
    const n=Math.max(1,Math.ceil(Math.max(Math.abs(u-x),Math.abs(v-y))));
    for(let i=0;i<=n;i++){
      const a=x+(u-x)*i/n,b=y+(v-y)*i/n;
      for(let k=-Math.floor(width/2);k<=Math.floor((width-1)/2);k++)
        for(let j=-Math.floor(width/2);j<=Math.floor((width-1)/2);j++)
          if(width<=3 || k*k+j*j<=width*width*.25)dot(a+k,b+j,c);
    }
  }
  // Rigid plates use one inverse nearest-pixel lookup per destination pixel.
  // T maps the original hinge position to a new hinge and rotates about it.
  function transform(ax,ay,x,y,angle=0) {
    const co=Math.cos(angle*rad),si=Math.sin(angle*rad);
    const T=(u,v)=>[x+(u-ax)*co-(v-ay)*si, y+(u-ax)*si+(v-ay)*co];
    T.read=(u,v)=>[ax+(u-x)*co+(v-y)*si, ay+(v-y)*co-(u-x)*si];
    return T;
  }
  function layer(name,T,warp) {
    const data=masks[name];
    for(let v=-oy;v<S-oy;v++)for(let u=-ox;u<S-ox;u++) {
      let [x,y]=T.read(u,v);
      if(warp) [x,y]=warp(x,y);
      x=rnd(x); y=rnd(y);
      if(x>=0&&x<w&&y>=0&&y<h){
        const c=data[y*w+x]; if(c)dot(u,v,c);
      }
    }
  }
  function band(a,b,r,col) {
    const [x,y]=a,[u,v]=b;
    line(x,y,u,v,col[0],r+2); line(x,y,u,v,col[1],r);
    line(x-1,y-1,u-1,v-1,col[2],Math.max(2,r-3));
    const angle=Math.atan2(v-y,u-x),dx=-Math.sin(angle),dy=Math.cos(angle);
    const count=Math.max(2,rnd(Math.hypot(u-x,v-y)/5));
    for(let i=0;i<count;i++){
      const j=(i+.15)/count,X=x*(1-j)+u*j,Y=y*(1-j)+v*j;
      const s=r*.45;
      line(X-dx*s,Y-dy*s,X+dx*s,Y+dy*s,col[0],2);
      line(X-dx*s,Y-dy*s-1,X+dx*s*.6,Y+dy*s*.6-1,col[3]);
      line(X-dx*s,Y-dy*s+1,X+dx*s*.45,Y+dy*s*.45+1,col[1]);
      dot(X-1,Y-1,col[4]);
      dot(X-2,Y+1,col[2]);
      dot(X,Y+2,col[0]);
    }
  }
  function shine(x,y,c,r=2){
    line(x-r,y,x+r,y,c[2]);line(x,y-r,x,y+r,c[3]);
    dot(x,y,c[4]);dot(x-1,y-1,c[3]);
  }
  // Unequal, tapering lines follow the cutting edge. The outward shards
  // are independent of the weapon, so they can break apart on recovery.
  function stroke(points,c,thick) {
    for(let j=1;j<points.length;j++)
      line(...points[j-1],...points[j],c,thick);
  }
  function sparks(x,y,k,palette,large=false){
    if(k<0||k>2)return;
    const rays=[[-5,-19],[8,-13],[-13,-9],[9,7],[-7,15],[19,2],[13,-4],[-8,3]];
    rays.forEach(([u,v],i)=>{
      const t=(large?1.24:.72)*(1+.32*k);
      const a=.04+k*.28,b=t+.10*k;
      if(x+u*b<=-ox+2||x+u*a<=-ox+2||y+v*b>186-oy)return;
      line(x+u*a,y+v*a,x+u*b,y+v*b,palette[k?2:3],i%3===1&&k===0?2:1);
      if(k<2 && x+u*b*1.21>-ox+1)dot(x+u*b*1.21,y+v*b*1.21,palette[4]);
    });
    if(!k)shine(x,y,palette,5);
  }
  function save(){
    // Discard only detached one-pixel edges exposed by rotating a jagged
    // cutout. The weapon glints and painted shards are kept, even at 1 px.
    const seen=new Uint8Array(S*S), effects=new Set([...gold,...ember,...frost]);
    for(let at=0;at<buf.length;at++){
      if(!buf[at]||seen[at])continue;
      const q=[at];seen[at]=1;
      for(let i=0;i<q.length;i++){
        for(const d of [-S-1,-S,-S+1,-1,1,S-1,S,S+1]){
          const j=q[i]+d;
          if(buf[j]&&!seen[j]){seen[j]=1;q.push(j);}
        }
      }
      if(q.length<9 && !q.some(k=>effects.has(buf[k]))) for(const k of q)buf[k]=0;
    }
    let clipped=0;
    for(let y=0;y<S;y++)for(let x=0;x<S;x++){
      const c=buf[y*S+x];
      if(!c)continue;
      if(!x||!y||x===191||y===191)clipped++;
      atlas.data.writeUInt32BE(c,4*((y+S*row)*atlas.width+x+S*index));
    }
    if(clipped) console.warn('boundary pixels',row,index,clipped);
  }
  return {dot,line,transform,layer,band,shine,stroke,sparks,save};
}

const barlok = {
  blade: [0,0,54,0,54,10,35,10,32,18,40,20,34,27,27,30,25,34,13,36,0,37],
  fist: [3,47,14,42,18,36,22,34,31,39,28,46,18,51,2,56],
  head: [33,29,44,18,56,5,79,1,78,25,67,30,59,40,43,45,45,34,34,36],
  free: [59,44,69,36,76,34,83,36,88,45,91,52,87,69,85,86,79,91,70,90,69,83,74,72,68,63,65,54],
  cape: [79,30,107,25,136,29,136,117,81,119,76,104,79,91,71,78,63,62,75,46],
  haft: [21,40,104,15,110,24,27,46],
  rear: [9,47,23,46,32,43,38,47,35,66,25,71,14,69],
  tail: [40,69,53,68,57,85,62,114,56,125,44,122,39,99],
  bootL: [0,73,35,73,42,69,45,112,44,129,0,129],
  bootR: [50,69,76,68,83,102,92,128,61,128,58,108]
};
const guard = {
  shield:[0,35,11,32,21,32,34,35,36,38,30,44,34,45,39,45,35,76,30,81,24,84,0,88],
  head:[18,29,24,20,32,7,42,7,48,19,43,27,38,35,26,35],
  free:[51,23,67,24,74,33,72,42,79,49,84,53,91,44,102,50,102,65,93,70,75,69,66,56,57,50,51,42],
  bootR:[54,59,66,58,81,73,82,98,55,98,52,78],
  bootL:[0,79,28,79,27,98,0,98],
  tail:[31,65,45,61,57,63,54,95,27,96]
};
const patrol = {
  pole:[0,6,11,11,18,22,23,28,33,37,36,41,37,46,48,53,53,55,56,60,64,65,60,70,51,62,
        46,61,44,55,34,47,30,47,26,43,26,38,14,26,8,26,10,40,0,40],
  head:[30,15,48,11,58,18,65,24,59,31,50,37,38,40,31,34],
  free:[56,40,64,40,69,46,70,53,65,56,54,60,48,54,56,50],
  cape:[57,29,68,25,88,33,88,65,71,60,66,52,56,39],
  rear:[27,44,32,39,45,42,42,52,34,54],
  tail:[43,57,53,57,57,75,48,79,44,69],
  bootL:[12,83,27,62,37,56,46,56,43,71,40,86,15,86],
  bootR:[53,58,63,55,77,64,86,86,68,86,60,72]
};

const actors=[
  // hip, neck, knees, front and rear shoulders, cloth root
  ['VALLEY_BARLOK',barlok,[47,71],[52,36],96,[71,43],[34,47],[75,42]],
  ['VALLEY_GUARD',guard,[42,61],[36,31],79,[56,32],[33,41],[45,63]],
  ['VALLEY_PATROL',patrol,[49,58],[48,36],71,[60,44],[41,43],[57,34]]
];
for(const [name,regions,hip,neck,knee,shoulder,back,fold] of actors){
  const B=name.endsWith('BARLOK'),G=name.endsWith('GUARD'),P=!B&&!G;
  const png=src(name), parts=cut(png,regions), atlas=new PNG({width:S*8,height:S*3});
  for(let row=0;row<3;row++)for(let i=0;i<8;i++){
    const {dot,line,transform:T,layer,band,shine,stroke,sparks,save}=canvas(png,atlas,row,i,parts);
    const idle=!row,attack=row===1,hit=row===2;
    const key=(breath,swing,recoil)=>(idle?breath:attack?swing:recoil)[i];
    // Pelvis counterbalances the shoulders. The front boot takes a short
    // advancing step, the rear heel stays grounded through the blow.
    const dx=key([0,0,0,0,0,0,0,0],[0,3,1,-6,-7,-4,-2,0],[3,7,6,4,2,1,0,0]);
    const dy=key([0,-1,-2,-1,0,1,1,0],[0,1,0,4,6,3,1,0],[0,2,4,3,2,1,0,0]);
    const bend=key([0,1,1,0,0,-1,-1,0],[0,9,2,-17,-18,-11,-4,0],[8,19,13,8,5,1,0,0]);
    const step=key([0,0,0,0,0,0,0,0],[0,1,-4,-10,-10,-7,-2,0],[0,1,3,2,1,0,0,0]);
    const nod=key([0,-1,-3,-2,0,1,2,1],[0,-5,-4,7,10,6,2,0],[8,16,9,-1,-4,-2,-1,0]);
    const wind=key([0,-2,-4,-3,0,3,4,3],[0,4,0,-9,-13,-8,-3,0],[-4,-10,-6,2,6,4,2,0]);
    const core=T(...hip,hip[0]+dx,hip[1]+dy,bend);
    const pivot=(a,r)=>T(...a,...core(...a),r);
    const head=pivot(neck,bend+nod);
    const rest=idle ? i===0 : i===7;
    const bodyPaint=P?leather:steel;
    const leg=(name,front)=>{
      const top=hip[1],bottom=png.height-1;
      const apex=front?step:0, lift=front&&attack?([0,-2,-4,0,0,0,-2,0][i]):0;
      const kneeX=front?dx+apex*.35-dy*.54:dx*.6+dy*.55;
      const kneeY=dy*.55+lift*.45;
      layer(name,T(0,0,0,0),(x,y)=>{
        const above=y<knee+kneeY;
        const t=Math.max(0,Math.min(1,above?(y-top-dy)/(knee+kneeY-top-dy):(y-knee-kneeY)/(bottom+lift-knee-kneeY)));
        return above?[x-dx*(1-t)-kneeX*t,y-dy*(1-t)-kneeY*t]
                    :[x-kneeX*(1-t)-apex*t,y-kneeY*(1-t)-lift*t];
      });
    };
    if(rest){
      const still=T(0,0,0,0);
      for(const key of Object.keys(parts))layer(key,still);
      save(); continue;
    }
    if(!G)layer('cape',pivot(fold,bend*.5),(x,y)=>{
      const trail=Math.max(0,(x-fold[0])/(png.width-fold[0]));
      return [x-trail*Math.abs(wind)*.32, y-trail*(wind+2*Math.sin(x/10+i*.72))];
    });
    if(!idle) {
      // Overlapping waist/back plates bridge the hidden hip joints.
      const [a,b]=core(...hip);
      line(a-9,b-3,a+9,b-3,bodyPaint[0],P?9:14);
      if(!G)line(a-8,b,a-12,b+5,bodyPaint[1],7);
    }
    if(B) {
      line(...core(60,54),...core(87,65),0x3f0b1bff,17);
      line(...core(74,48),...core(85,64),0x731420ff,9);
    }
    if(G){
      band(core(35,64),[16+step,81+dy*.3],13,steel);
      line(...core(38,53),...core(53,59),steel[1],16);
      band(core(35,61),core(50,62),8,steel);
      band(core(47,41),core(56,31),12,steel);
    }
    if(P) {
      line(...core(40,49),...core(55,60),leather[1],8);
      band(core(37,51),core(57,56),8,leather);
      line(...core(54,39),...core(64,47),0x451d1dff,8);
      band(core(51,56),[62+dx,62+dy],8,leather);
      line(...core(58,42),...core(64,50),0x30161bff,6);
    }
    leg('bootR',false);leg('bootL',true);
    layer('tail',pivot(hip,-bend*.41+wind*.26),(x,y)=>[x,y+Math.max(0,y-hip[1])*Math.max(0,dy-3)*.018]);
    const neckAt=core(...neck);
    line(...neckAt,...core(hip[0],hip[1]-3),bodyPaint[0],P?10:15);
    const root=core(...shoulder);
    if(B){
      // The transverse axe haft normally rests behind the horned helm.
      // The head is gripped close to its socket as the heavy blade drops.
      const arc=key([0,-2,-3,-1,0,2,3,1],[0,16,-25,-76,-108,-57,-15,0],[-8,16,14,8,4,-4,-2,0]);
      const hand=attack?[[22,43],[33,23],[24,27],[21,64],[26,77],[23,65],[21,50],[22,43]][i]
                       :core(22,43);
      const axe=T(22,43,...hand,arc);
      const a=core(...back),elbow=[hand[0]+6,hand[1]+14];
      band(a,elbow,10,steel);band(elbow,hand,9,steel);
      if(!attack||i===0||i===6)layer('rear',core);
      // Reconstruct the chest under the hilt before lifting it.
      line(...core(35,43),...core(71,30),0x391925ff,6);
      line(...core(40,43),...core(69,32),0x95232aff,2);
      if(!attack||i===0||i>=6)layer('haft',core);
      else {
        line(...core(58,36),...core(76,29),0x471525ff,6);
        line(...core(58,33),...core(76,27),0x97232dff,2);
      }
      layer('core',core);
      const free=pivot(shoulder,key([0,1,2,2,0,-1,-2,-1],[0,15,6,-22,-30,-17,-6,0],[8,27,17,8,2,-4,-1,0]));
      band(core(64,50),free(72,52),8,steel);
      layer('free',free);layer('head',head);
      const eye=head(47,26);
      if(attack&&i<6)shine(...eye,ember,1);
      if(attack&&i>=2&&i<=4){
        const sweep=[
          [[49,-10],[27,-9],[8,-4],[-4,4],[-11,14]],
          [[38,-15],[12,-8],[-6,5],[-18,21],[-23,39],[-21,61]],
          [[-13,18],[-23,46],[-19,73],[-9,91],[5,100],[26,105]]
        ][i-2];
        stroke(sweep,ember[0],4);
        stroke(sweep.slice(1),ember[2],2);
        stroke(sweep.slice(3),ember[3],1);
      }
      // Socket, grip and blade follow a single rigid axis. A separate short
      // butt and wrapped handle are exposed only once clear of the shoulder.
      if(attack&&i>=1&&i<=5){
        const A=axe(21,24),Z=axe(22,57);
        line(...A,...Z,black,6);line(...A,...Z,0x5d231fff,4);
        line(...axe(20,25),...axe(21,56),0xb7693cff);
        band(axe(22,53),axe(22,57),4,steel);
      } else {
        line(...axe(21,27),...hand,black,5);line(...axe(21,28),...hand,steel[2],3);
      }
      layer('blade',axe);
      layer('fist',axe);
      if(attack){
        if(i===1)shine(...axe(13,10),ember,3);
        sparks(-13,64,i-3,ember,true);
      }
    } else if(G) {
      // Iron guard commits the shield rim, drawing the hammer up behind him.
      const base=core(29,58),push=key([0,0,-1,-1,0,0,1,0],[0,8,-2,-28,-23,-12,-4,0],[-2,-5,-2,1,2,1,0,0]);
      const lift=key([0,0,1,0,0,1,0,0],[0,-3,-7,-8,-3,-1,-1,0],[-4,-10,-6,-3,0,1,1,0]);
      const turn=key([0,1,2,1,0,-1,-2,-1],[0,12,0,-7,-3,4,1,0],[2,13,8,3,-2,-1,0,0]);
      const shield=T(29,58,base[0]+push,base[1]+lift,turn);
      if(attack&&i>=2&&i<=4){
        for(let d=0;d<3;d++) {
          const y=38+d*14;
          line(...shield(29,y),...shield(46+3*d,y-3),frost[d]);
        }
      }
      band(core(38,43),shield(29,54),11,steel);
      band(shield(29,54),shield(37,53),10,steel);
      layer('core',core);
      const arm=pivot(shoulder,key([0,-1,-2,-1,0,1,2,1],[0,-42,-60,-37,-16,0,7,0],[6,21,17,10,2,-4,-2,0]));
      band(root,arm(63,35),11,steel); layer('free',arm);layer('head',head);
      layer('shield',shield);
      if(attack){
        if(i===1)shine(...arm(95,51),frost,3);
        if(i===3) {
          stroke([shield(5,39),shield(4,53),shield(2,75)],frost[3],1);
          shine(...shield(5,41),frost,3);
        }
        sparks(-31,56,i-3,frost,true);
      }
    } else {
      // Both green fists remain locked to one pole; each elbow follows a
      // different arc as the hook traces a horizontal cut.
      const center=core(39,50);
      const grip=attack?[[39,50],[53,45],[38,42],[16,50],[17,59],[24,58],[34,52],[39,50]][i]:center;
      const angle=key([0,-2,-3,-1,0,2,3,1],[0,19,4,-41,-61,-33,-12,0],[10,21,14,7,2,-2,-1,0]);
      const rod=T(39,50,...grip,angle);
      const a=rod(31,42),b=rod(50,57);
      if(attack) {
        const elbow=[a[0]+8,a[1]+8];
        band(core(...back),elbow,6,leather);band(elbow,a,5,leather);
      } else layer('rear',core);
      layer('core',core);
      if(!attack&&idle)layer('free',core);
      else {
        const elbow=[root[0]+(b[0]-root[0])*.34,root[1]+11];
        band(root,elbow,8,leather);band(elbow,b,6,leather);
      }
      layer('head',head);
      if(attack&&i>=2&&i<=4) {
        const slash=[
          [[9,1],[-3,6],[-10,14],[-14,25]],
          [[1,8],[-21,16],[-35,29],[-43,42],[-45,55],[-42,66]],
          [[-42,48],[-38,64],[-28,76],[-14,81],[8,82]]
        ][i-2];
        stroke(slash,gold[1],3);stroke(slash.slice(1),gold[3],1);
      }
      line(...rod(12,22),...rod(59,65),leather[0],3);
      line(...rod(12,22),...rod(59,65),leather[3]);
      layer('pole',rod);
      if(attack){
        if(i===1)shine(...rod(5,14),gold,3);
        sparks(-38,52,i-3,gold);
      }
    }
    if(hit) {
      const x=G?5:B?21:29,y=G?41:B?57:44;
      sparks(x,y,i,ember,B);
      if(i===1){
        stroke([[x-12,y+9],[x+1,y-2],[x+21,y-14]],ember[3],2);
        shine(x+2,y-1,ember,4);
      }
    }
    save();
  }
  fs.writeFileSync(path.join(out,name+'.png'),PNG.sync.write(atlas));
}
