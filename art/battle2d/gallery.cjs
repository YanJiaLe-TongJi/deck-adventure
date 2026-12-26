// Portable, offline pose viewer. Uses the exact game atlases, no third party JS.
const fs=require('fs'),path=require('path')
const repo=path.resolve(__dirname,'../..')
const output=path.resolve(process.argv[2]||path.join(repo,'out/lan/pixelqa/viewer'))
fs.mkdirSync(output,{recursive:true})
const read=file=>fs.readFileSync(file,'utf8').replace(/^\uFEFF/,'')
const images=path.join(repo,'assets/battle2d')
const png=file=>fs.readFileSync(path.join(images,file+'.png'))
const data=file=>'data:image/png;base64,'+png(file).toString('base64')
const lineup=[
  ['traveler','旅行剑士','挥剑斩击'],
  ['VALLEY_RAIDER','烬鳞劫掠者','挥刃劈砍'],
  ['VALLEY_PATROL','掠夺巡逻兵','长戟横扫'],
  ['VALLEY_GUARD','持盾铁卫','盾牌冲撞'],
  ['VALLEY_SPIDER','腐沼毒蛛','蹬地扑咬'],
  ['VALLEY_THROWER','毒瓶投掷手','掷出毒瓶'],
  ['VALLEY_HORN','烬旗号角手','扬旗吹号'],
  ['VALLEY_BARLOK','灰烬督军·巴洛克','巨斧纵劈','巴洛克'],
  ['ICE_WOLF','霜脊雪狼','踏雪扑咬','雪狼'],
  ['ICE_OWL','冰翼枭','俯冲爪击','冰翼枭'],
  ['ICE_GOLEM','裂冰魔像','重拳砸地','魔像'],
  ['ICE_LANCER','雪岭枪卫','长枪突刺','枪卫'],
  ['ICE_WARDEN','霜牙门兽','破冰冲锋','门兽'],
  ['FORGE_IMP','炉渣小鬼','抛掷炉渣','小鬼'],
  ['FORGE_BEETLE','赤铜甲虫','撞击','甲虫'],
  ['FORGE_SMITH','熔铁锻工','重锤轰击','锻工'],
  ['FORGE_SENTINEL','熔炉重卫','重装突击','重卫'],
  ['FORGE_DRAGON','烬冠火龙','炽焰吐息','火龙']
]
const actors=lineup.map(([id,name,skill,short])=>{
  const shape=png('actors/'+id)
  const chapter=id==='traveler'?-1:id.startsWith('VALLEY_')?0:id.startsWith('ICE_')?1:2
  return {id,name,skill,short,chapter,w:shape.readUInt32BE(16),h:shape.readUInt32BE(20),src:data('motion/'+id)}
})
const bosses=[]
const chapters=['chapter1_town_v5','chapter2_canyon','chapter3_forge'].map((map,ch)=>{
  const doc=JSON.parse(read(path.join(repo,'assets/maps',map+'.json')))
  const actor=actors.findIndex(a=>a.id===doc.boss_visual && a.chapter===ch)
  const location=doc.nodes.findIndex(n=>n.kind==='BOSS')
  if(actor<1||location<0) throw Error('Unknown chapter boss in '+map)
  bosses.push({actor,location})
  return doc.nodes.map((node,i)=>({name:node.name,src:data((ch+1)+'/'+i)}))
})
const source=read(path.join(__dirname,'viewer.html'))
fs.writeFileSync(path.join(output,'战场与动作图鉴.html'),source.replace('/*@ART*/null',()=>JSON.stringify({actors,chapters,bosses})))
console.log(actors.length+' animated characters and '+chapters.flat().length+' locations in '+output)
