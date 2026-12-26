// Run the authored integer drawing scripts inside a fresh Piskel editor.
// No artwork is sent to the website. Disable networking before accessing
// local drawing scripts. Verify every exported RGBA pixel and layer count.
const {chromium}=require("playwright"),fs=require("fs"),path=require("path"),{PNG}=require("pngjs");
const root=path.resolve(__dirname,'../..');
const names=['river','ice','forge'];
const source=['chapter1_town_v5','chapter2_canyon','chapter3_forge'];
const out=path.join(root,'out/lan/pixelqa');
const load=f=>fs.readFileSync(f,'utf8').replace(/^\uFEFF/,'');
const editor=process.env.PISKEL_EDITOR || 'https://www.piskelapp.com/p/create/sprite';
const filter=process.argv.slice(2);
(async()=>{
fs.mkdirSync(out,{recursive:true});
const browser=await chromium.launch({executablePath:process.env.PISKEL_BROWSER||'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe'});
try{
const page=await browser.newPage({viewport:{width:1680,height:960}});
page.on('dialog',d=>d.dismiss());
await page.goto(editor,{waitUntil:'domcontentloaded',timeout:45000});
await page.waitForFunction(()=>window.pskl?.app?.piskelController?.getPiskel?.(),undefined,{timeout:25000});
await page.context().setOffline(true);
await page.route('**/*',r=>r.abort());
const parsed=await page.evaluate(()=>[pskl._releaseVersion,typeof pskl.utils.serialization.Serializer.serialize]);
console.log('Piskel offline',parsed);
for(const [ch,name] of names.entries()){
  if(filter.length&&!filter.includes(name)) continue;
  const doc=JSON.parse(load(path.resolve(root,'assets/maps/'+source[ch]+'.json')));
  const target=path.resolve(root,'assets/battle2d',String(1+ch)), layers=path.resolve(__dirname,'editor',String(1+ch));
  for(const s of [target,layers]) fs.mkdirSync(s,{recursive:true});
  const code=['pixels',name].map(s=>load(path.join(__dirname,s+'.js'))).join('\n');
  await page.evaluate(code+'\nwindow.sceneRecipe={pen:pixels,draw:'+name+'}');
  for(const [id,meta] of doc.nodes.entries()){
    const title=(ch+1)+'-'+String(id).padStart(2,'0')+' '+meta.name;
    const data=await page.evaluate(({id,title})=>{
      const {model,app,utils}=pskl;
      const pc=app.piskelController, file=new model.Piskel(320,180,1,new model.piskel.Descriptor(title,'Deck Adventure'));
      let current;
      const p=window.sceneRecipe.pen(id,{
        add(layerName){const l=new model.Layer(layerName);current=new model.Frame(320,180);l.addFrame(current);file.addLayer(l);},
        dot(x,y,color){current.setPixel(x,y,color||0)}
      });
      window.sceneRecipe.draw(p,id);
      pc.setPiskel(file,{noSnapshot:true});
      if(pc.setCurrentLayerIndex) pc.setCurrentLayerIndex(p.layers.length-1);
      const image=app.getFirstFrameAsPng();
      const src=utils.serialization.Serializer.serialize(file);
      return {src,image:image.split(',')[1],n:p.layers.length};
    },{id,title});
    const png=Buffer.from(data.image,'base64'),im=PNG.sync.read(png);
    const p=Function(code+'\nconst surface=pixels('+id+');'+name+'(surface,'+id+');return surface')();
    const expect=p.flat(),pal=p.palette.map(k=>k===null?0:parseInt(k.slice(1),16)*256+255);
    if(im.width!==320||im.height!==180||data.n<2||JSON.parse(data.src).piskel.layers.length!==data.n)throw Error(title);
    for(let j=0;j<expect.length;j++){
      if(!expect[j]||im.data.readUInt32BE(4*j)!==pal[expect[j]])throw Error(title+' pixel '+j%320+','+Math.floor(j/320));
    }
    fs.writeFileSync(path.join(target,id+'.png'),png);
    fs.writeFileSync(path.join(layers,id+'.piskel'),data.src);
    console.log(title,data.n,'layers',new Set(expect).size,'colors');
    if([5,11,24].includes(id)){
      await page.waitForTimeout(520);
      await page.screenshot({path:path.join(out,name+'-'+id+'-piskel.png')});
    }
  }
}
}finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
