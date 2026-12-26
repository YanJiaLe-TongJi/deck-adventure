// Quick contact sheet for the pixel artist. Shipped PNGs come from the editor.
const fs=require('fs'),path=require('path'),{PNG}=require('pngjs');
const [,,name,s='1',...items]=process.argv;
if(!['ice','river','forge'].includes(name))throw Error('river | ice | forge');
const fn=key=>Function(fs.readFileSync(path.join(__dirname,key+'.js'),'utf8')+'\nreturn '+key)();
const draw=fn(name),surface=fn('pixels'),scale=Number(s),all=items.length?items.map(Number):Array.from({length:name==='forge'?26:25},(_,i)=>i);
const cols=Math.min(scale>=3?1:scale===2?2:5,all.length),rows=Math.ceil(all.length/cols);
const img=new PNG({width:cols*320*scale,height:rows*180*scale});
const dest=path.resolve(__dirname,'../../out/lan/pixelqa',name);
fs.mkdirSync(dest,{recursive:true});
for(let j=0;j<all.length;j++){
  const id=all[j],p=surface(id);
  draw(p,id);
  const data=p.flat(),colors=p.palette.map(c=>c?parseInt(c.slice(1),16):0xff00ff);
  console.log(id,p.layers.length,'layers,',new Set(data).size,'colors,',data.filter(x=>!x).length,'missing');
  for(let i=0;i<data.length;i++){
    const x=(320*(j%cols)+i%320)*scale,y=(180*Math.floor(j/cols)+Math.floor(i/320))*scale;
    for(let a=0;a<scale;a++) for(let b=0;b<scale;b++)
      img.data.writeUInt32BE(colors[data[i]]*256+255,4*((y+b)*img.width+x+a));
  }
}
fs.writeFileSync(path.join(dest,'proof.png'),PNG.sync.write(img));
console.log(path.join(dest,'proof.png'));
