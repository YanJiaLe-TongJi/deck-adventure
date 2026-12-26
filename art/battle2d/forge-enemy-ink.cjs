// Integer pixel tools shared by the five foundry actors. No image inputs,
// interpolation or generated imagery. All silhouettes are keyed by body part.
'use strict'
const zlib=require('node:zlib'),fs=require('node:fs'),path=require('node:path')
const root=path.resolve(__dirname,'../..'), game=path.join(root,'assets/battle2d'),
      work=path.join(root,'out/forge-art'), source=path.join(__dirname,'editor/motion')
const W=192,F=8,DEG=Math.PI/180, dark=0x130e1c
const colors={
  shade: [0x0f101c,0x151727,0x23253c,0x34354c,0x565873,0x71708c,0x9394a6,0xd5c0b0,0xffedd4],
  iron:  [0x13111e,0x1c1827,0x2f2739,0x493c4b,0x685465,0x926f70,0xbd9081,0xe8b68d,0xffe5b0],
  brass: [0x230f1a,0x401925,0x69282a,0x9f4932,0xce6d37,0xea973e,0xffc65a,0xffdf90,0xfff4c4],
  gold:  [0x291425,0x4d2723,0x7d3b24,0xb15b2e,0xe3883c,0xffb451,0xffd075,0xffe5a0,0xffffdb],
  fire:  [0x450f27,0x7c1826,0xb32122,0xef3e18,0xff6619,0xff9721,0xffc742,0xffeb88,0xfffee0],
  ruby:  [0x1e0d20,0x351126,0x591328,0x8b1b29,0xb82c29,0xe9492b,0xfd7134,0xf89d55,0xffdaa0],
  teal:  [0x101222,0x162034,0x183345,0x275564,0x307e85,0x62aca9,0x9ad5be,0xe4f8d4,0xffffff],
  bone:  [0x230e1b,0x4a2025,0x743e33,0x996044,0xb87f56,0xd7a26a,0xf7c480,0xffe49f,0xffffd2]
}
let canvas,matrix,frameName
function reset(name) {
  canvas=new Int32Array(W*W);matrix=[1,0,0,1,0,0];frameName=name
}
function pt(x,y) {
  const [a,b,c,d,e,f]=matrix
  return [Math.round(a*x+c*y+e),Math.round(b*x+d*y+f)]
}
function at(x,y,deg,fn,sx=1,sy=sx) {
  const old=matrix,[a,b,c,d,e,f]=old,u=Math.cos(DEG*deg),v=Math.sin(DEG*deg)
  matrix=[(u*a+v*c)*sx,(u*b+v*d)*sx,(u*c-v*a)*sy,(u*d-v*b)*sy,x*a+y*c+e,x*b+y*d+f]
  fn()
  matrix=old
}
function write(x,y,c){
  if(!(c>0)&&c!==0||!Number.isInteger(x)||!Number.isInteger(y))throw Error(frameName+' invalid pixel '+x+','+y+' '+c)
  if(x<1||x>=W-1||y<1||y>=W-1)throw Error(frameName+' pixel out of canvas '+x+','+y)
  canvas[x+y*W]=c
}
function dot(c,x,y){write(...pt(x,y),c)}
function inkLine(c,x,y,tx,ty,r=0) {
  const dx=Math.abs(tx-x),dy=-Math.abs(ty-y),sx=x<tx?1:-1,sy=y<ty?1:-1
  let err=dx+dy
  for(;;){
    if(r)for(let j=-r;j<=r;j++)for(let i=-r;i<=r;i++){if(i*i+j*j<=r*(r+.5))write(x+i,y+j,c)}
    else write(x,y,c)
    if(x===tx&&y===ty)break
    const d=2*err
    if(d>=dy){err+=dy;x+=sx}
    if(d<=dx){err+=dx;y+=sy}
  }
}
function points(s) {
  const v=[]
  for(let i=0;i<s.length;i+=2)v.push(pt(s[i],s[i+1]))
  return v
}
function stroke(c,r,...s) {
  const v=points(s)
  for(let i=1;i<v.length;i++)inkLine(c,...v[i-1],...v[i],r)
}
function l(c,...s){stroke(c,0,...s)}
function p(c,...s) {
  const v=points(s),n=v.length
  let min=W,max=0
  for(const [x,y] of v){min=Math.min(min,y);max=Math.max(max,y)}
  for(let y=min;y<=max;y++){
    const ends=[]
    for(let i=0;i<n;i++){
      const [x0,y0]=v[i],[x1,y1]=v[(i+1)%n]
      if((y0>y)!=(y1>y))ends.push(Math.round(x0+(x1-x0)*(y-y0)/(y1-y0)))
    }
    ends.sort((a,b)=>a-b)
    for(let i=0;i<ends.length;i+=2)for(let x=ends[i];x<=ends[i+1];x++)write(x,y,c)
  }
  for(let i=0;i<n;i++)inkLine(c,...v[i],...v[(i+1)%n])
}
function e(c,x,y,rx,ry=rx) {
  const N=Math.max(8,Math.min(40,Math.ceil((rx+ry)*1.7/4)*4)),ps=[]
  for(let i=0;i<N;i++)ps.push(x+rx*Math.cos(i*2*Math.PI/N),y+ry*Math.sin(i*2*Math.PI/N))
  p(c,...ps)
}
function r(c,x,y,w,h){p(c,x,y,x+w-1,y,x+w-1,y+h-1,x,y+h-1)}
function rivet(x,y,pal=colors.brass) {
  e(dark,x,y,2,2); e(pal[4],x,y,1,1); l(pal[7],x-1,y,x,y-1);dot(pal[1],x+1,y)
}
function link(a,b,fn){
  const x=b[0]-a[0],y=b[1]-a[1],d=Math.hypot(x,y)
  at(a[0],a[1],Math.atan2(y,x)/DEG,()=>fn(d))
}
function along(x,y,theta,d){return [x+d*Math.cos(theta*DEG),y+d*Math.sin(theta*DEG)]}
function outline() {
  const b=canvas.slice()
  for(let j=1;j<W-1;j++)for(let i=1;i<W-1;i++){
    const k=i+j*W
    if(!b[k]&&(b[k-1]||b[k+1]||b[k-W]||b[k+W]))canvas[k]=dark
  }
}
function fire(x,y,w,h,t,deg=0) {
  const z=[-1,0,1,2,1,0,-1,-2][t&7],q=colors.fire
  at(x,y,deg,()=>{
    p(q[2],-7,-1,-10,-11,-6,-7,-7,-17,-3,-14,2*z,-24,3,-15,8,-20,6,-10,9,-13,8,-4,4,0,0,1)
    p(q[4],-6,-1,-8,-8,-4,-5,-5,-15,-2,-11,2*z,-20,2,-10,6,-16,5,-8,7,-10,6,-3,2,0)
    p(q[6],-4,-1,-5,-6,-3,-4,-2,-10,0,-8,z,-14,3,-4,5,-8,4,-2,1,0)
    p(q[8],-2,-1,-1,-6,0,-4,2,-8,2,-2,0,0)
  },w/18,h/24)
}
// Unfiltered lossless RGBA, sufficient for a small fixed palette and Piskel.
function uint(n){const b=Buffer.alloc(4);b.writeUInt32BE(n>>>0);return b}
function chunk(id,data){
  const block=Buffer.concat([Buffer.from(id),data])
  return Buffer.concat([uint(data.length),block,uint(zlib.crc32(block))])
}
function png(w,h,pixels) {
  const stride=1+4*w,b=Buffer.alloc(h*stride)
  for(let y=0;y<h;y++)for(let x=0;x<w;x++){
    const c=pixels[x+y*w]
    if(c)b.writeUInt32BE(((c<<8)|255)>>>0,1+y*stride+4*x)
  }
  const head=Buffer.concat([uint(w),uint(h),Buffer.from([8,6,0,0,0])])
  return Buffer.concat([Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',head),
    chunk('IDAT',zlib.deflateSync(b,{level:9})),chunk('IEND',Buffer.alloc(0))])
}
function blit(dst,stride,frame,xx,yy,zoom=1) {
  for(let y=0;y<W*zoom;y++)for(let x=0;x<W*zoom;x++){
    const v=frame[(y/zoom|0)*W+(x/zoom|0)]
    if(v)dst[(yy+y)*stride+xx+x]=v
  }
}
function bounds(frame) {
  let x0=W,x1=0,y0=W,y1=0
  for(let i=0;i<frame.length;i++)if(frame[i]){
    const x=i%W,y=i/W|0
    x0=Math.min(x,x0);x1=Math.max(x,x1);y0=Math.min(y,y0);y1=Math.max(y,y1)
  }
  return [x0,y0,x1,y1]
}
function preview(list,filename,indices,scale=1) {
  const w=indices.length*W*scale,h=list.length*W*scale,buf=new Int32Array(w*h)
  for(let j=0;j<h;j++){
    const y=(j/scale|0)%W
    const c=y>159?0x272338:y===159?0x725158:y>115?0x594255:y>66?0x423348:0x33293f
    buf.fill(c,w*j,w*j+w)
  }
  list.forEach((frames,i)=>indices.forEach((idx,j)=>blit(buf,w,frames[idx],j*W*scale,i*W*scale,scale)))
  fs.writeFileSync(path.join(work,filename+'.png'),png(w,h,buf))
}
function exportSet(actors,filter) {
  for(const d of [work,source,path.join(game,'actors'),path.join(game,'motion')])fs.mkdirSync(d,{recursive:true})
  const all=[]
  for(const [id,draw] of Object.entries(actors)){
    if(filter.length&&!filter.includes(id))continue
    const atlas=new Int32Array(W*W*8*3),frames=[],ext=[],names=['idle','attack','hurt']
    for(let k=0;k<24;k++){
      const a=k>>3,t=k&7
      reset(id+' '+names[a]+' #'+t)
      draw(a,t)
      frames.push(canvas)
      ext.push(bounds(canvas))
      blit(atlas,W*F,canvas,t*W,a*W)
    }
    all.push(frames)
    const [x0,y0,x1,y1]=ext[0],half=Math.max(96-x0,x1-95)
    const w=half*2,h=160-y0
    if(y1!==159)throw Error(id+' bad foot y='+y1)
    const portrait=new Int32Array(w*h)
    for(let y=0;y<h;y++)for(let x=0;x<w;x++)portrait[y*w+x]=frames[0][(y+y0)*W+x+96-half]
    fs.writeFileSync(path.join(game,'actors',id+'.png'),png(w,h,portrait))
    fs.writeFileSync(path.join(game,'motion',id+'.png'),png(W*F,W*3,atlas))
    const fingerprints=frames.map(a=>zlib.crc32(Buffer.from(a.buffer)))
    console.log(id,w+'x'+h,'poses:',new Set(fingerprints).size, 'bounds:',JSON.stringify(ext[0]))
    for(let a=0;a<3;a++){
      const act=names[a],strip=atlas.subarray(W*W*F*a,W*W*F*(a+1))
      const base64PNG='data:image/png;base64,'+png(W*F,W,strip).toString('base64')
      const layer={name:act,opacity:1,frameCount:8,chunks:[{layout:Array.from({length:8},(_,i)=>[i]),base64PNG}]}
      const piskel={name:id+' - '+act,description:'Deck Adventure',fps:[7,20,25][a],height:W,width:W,
        layers:[JSON.stringify(layer)],hiddenFrames:[]}
      fs.writeFileSync(path.join(source,id+'-'+act+'.piskel'),JSON.stringify({modelVersion:2,piskel}))
    }
    preview([frames],id,[0,11,17],2)
  }
  if(!filter.length)preview(all,'forge-lineup',[0,9,11,13,17])
}
module.exports={colors,dark,DEG,pt,at,dot,stroke,l,p,e,r,rivet,link,along,outline,fire,exportSet}
