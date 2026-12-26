// Convert the authored actor poses to eight individually editable Piskel frames
// per action. The editor is taken offline before any local images are read.
'use strict';
const {chromium}=require('playwright'),{PNG}=require('pngjs'),fs=require('fs'),path=require('path');
const root=path.resolve(__dirname,'../..');
const out=path.join(root,'out/lan/pixelqa');
const actors=['traveler','VALLEY_RAIDER','VALLEY_PATROL','VALLEY_GUARD','VALLEY_HORN','VALLEY_SPIDER','VALLEY_THROWER','VALLEY_BARLOK'];
const store=path.join(root,'assets/battle2d/motion'),edit=path.join(__dirname,'editor/motion');
const slots=['idle','attack','hurt'];
const filter=process.argv.slice(2);
(async()=>{
  for(const d of [store,edit]) fs.mkdirSync(d,{recursive:true});
  const browser=await chromium.launch({executablePath:process.env.PISKEL_BROWSER||'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe'});
  try {
    const page=await browser.newPage({viewport:{width:1680,height:960}});
    page.on('dialog',d=>d.dismiss());
    await page.goto(process.env.PISKEL_EDITOR||'https://www.piskelapp.com/p/create/sprite',{waitUntil:'domcontentloaded',timeout:45000});
    await page.waitForFunction(()=>window.pskl?.app?.piskelController?.getPiskel?.(),undefined,{timeout:25000});
    await page.context().setOffline(true);
    await page.route('**/*',r=>r.abort());
    for (const name of actors){
      if(filter.length&&!filter.includes(name))continue;
      const input=fs.readFileSync(path.join(out,'motion',name+'.png'));
      const sheet=PNG.sync.read(input);
      if(sheet.width!==1536||sheet.height!==576)throw Error('Invalid size '+name);
      // Skip browser-side image decoding so the palette is passed unchanged.
      const stacked=name==='traveler'
        ? PNG.sync.read(fs.readFileSync(path.join(out,'motion/traveler-layers.png'))) : sheet;
      const data=await page.evaluate(({raw,name,slots})=>{
        const {app,model,utils}=pskl,pc=app.piskelController;
        const pixels=new Uint32Array(Uint8Array.from(atob(raw),s=>s.charCodeAt(0)).buffer);
        const final=document.createElement('canvas');
        final.width=1536;final.height=576;
        const surface=final.getContext('2d');
        surface.imageSmoothingEnabled=false;
        const projects=[];
        for(const [row,act] of slots.entries()){
          const file=new model.Piskel(192,192,1,new model.piskel.Descriptor(name+' - '+act,'Deck Adventure'));
          // Bottom layer first. The upper half of the runtime texture
          // contains the body, the lower half contains the flowing scarf.
          for(const plane of name==='traveler'?[1,0]:[0]){
            const layer=new model.Layer(plane?'scarf':act);
            for(let col=0;col<8;col++){
              const frame=new model.Frame(192,192);
              for(let y=0;y<192;y++){
                const addr=(576*plane+192*row+y)*1536+192*col;
                for(let x=0;x<192;x++){
                  const color=pixels[addr+x];
                  if(color>>>24)frame.setPixel(x,y,color);
                }
              }
              layer.addFrame(frame);
              surface.drawImage(utils.FrameUtils.toImage(frame),192*col,192*row);
            }
            file.addLayer(layer);
          }
          pc.setPiskel(file,{noSnapshot:true});
          const doc=JSON.parse(utils.serialization.Serializer.serialize(file));
          doc.piskel.fps=[7,20,25][row];
          projects.push(JSON.stringify(doc));
        }
        return {projects,image:final.toDataURL('image/png').split(',')[1]};
      },{raw:stacked.data.toString('base64'),name,slots});
      const png=Buffer.from(data.image,'base64'),im=PNG.sync.read(png);
      let opaque=0;
      for(let j=0;j<sheet.data.length;j+=4){
        const a=sheet.data[j+3];
        if(a===255)opaque++;
        if(a!==im.data[j+3]||a===255&&im.data.readUInt32BE(j)!==sheet.data.readUInt32BE(j))
          throw Error(name+' bad export at '+j/4%1536+','+Math.floor(j/6144));
      }
      const runtime=new PNG({width:stacked.width,height:stacked.height});
      for(const [row,act] of slots.entries()){
        const src=data.projects[row];
        const layers=JSON.parse(src).piskel.layers.map(s=>JSON.parse(s)).reverse();
        for(const [i,layer] of layers.entries()){
          if(layer.frameCount!==8)throw Error('Missing frames '+name);
          const strip=PNG.sync.read(Buffer.from(layer.chunks[0].base64PNG.split(',')[1],'base64'));
          PNG.bitblt(strip,runtime,0,0,1536,192,0,i*576+row*192);
        }
        fs.writeFileSync(path.join(edit,name+'-'+act+'.piskel'),src);
      }
      // Keep the launcher portrait and combat sprite on the same first pose.
      // This is the native 94x106 hit-box, centred at the common foot pivot.
      if(name==='traveler'){
        if(!runtime.data.equals(stacked.data))throw Error('Layer export differs');
        const planeDir=path.join(root,'assets/battle2d/layers');
        fs.mkdirSync(planeDir,{recursive:true});
        fs.writeFileSync(path.join(planeDir,'traveler.png'),PNG.sync.write(runtime));
        const still=new PNG({width:94,height:106});
        PNG.bitblt(im,still,49,54,94,106,0,0);
        for(let y=0;y<192;y++)for(let x=0;x<192;x++){
          if((x<49 || x>=143 || y<54 || y>=160) && im.data[(y*1536+x)*4+3])
            throw Error('Portrait cropped at '+x+','+y);
        }
        fs.writeFileSync(path.join(root,'assets/battle2d/actors/traveler.png'),PNG.sync.write(still));
      }
      fs.writeFileSync(path.join(store,name+'.png'),png);
      console.log(name,opaque,'solid pixels, 24 frames OK');
      if(name==='traveler'||name==='VALLEY_SPIDER'||name==='VALLEY_BARLOK'){
        await page.waitForTimeout(500);
        await page.screenshot({path:path.join(out,name+'-motion-piskel.png')});
      }
    }
  } finally {await browser.close()}
})().catch(err=>{console.error(err);process.exitCode=1});
