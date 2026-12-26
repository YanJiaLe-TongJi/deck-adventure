'use strict';
const $ = id => document.getElementById(id);
const esc = value => String(value ?? '').replace(/[<>"'&]/g, x => ({'<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;','&':'&amp;'}[x]));
const chapters = ['', '河谷镇', '雪岭冰关', '矮人熔炉'];
const chapter = n => '第' + '一二三'[n-1] + '章 · ' + chapters[n];
const tint = i => ['#ffd17f','#88d5ff','#f3a4ac','#d4b3ff'][i] || '#f7d698';
const pc = (a,b) => Math.max(0, Math.min(100, a*100/(b||1)))+'%';
const names = '打击 防御 痛击 愤怒 剑柄打击 耸肩无视 双重打击 铁斩波 闪电霹雳 上勾拳 燃烧 血墙 放血 重锤 火焰屏障 突破 战斗专注 旋风斩 恶魔形态 受伤 贪婪 岿然不动 祭品 恶魔之焰 妙计 亮剑 战略大师 潦草急就 拼命逃脱 瓦解 究极打击 究极防御 杀灭 压扁 腐朽 凡庸 霉运 羽化 开悟 进阶之灾'.split(' ');
const paths = {
 mark:'M12 1l4 8-4 12-4-12Z M2 5l6 4-1 6-5-10 M22 5l-6 4 1 6 5-10 M5 18l7 5 7-5',
 sword:'M4 3l4 1 12 14-2 2L4 7Z M14 20l6-6 M4 21l16-17 1-1-1 5L6 21 M4 14l6 6',
 dagger:'M21 2l-2 7-10 9-4-4 9-10zM3 12l9 9M6 17l-4 4',
 axe:'M3 21L20 4M12 6L17 1C19 7 21 7 23 7l-5 5M11 6l7 7-2 5Q9 17 6 10Z',
 shield:'M4 5l8-3 8 3v6c0 5-3 8-8 11-5-3-8-6-8-11zM12 6v12',
 party:'M1 20q0-6 7-6t7 6M4 8a4 4 0 1 0 8 0 4 4 0 1 0-8 0M16 4a4 4 0 0 1 0 8M17 14q6 1 6 6',
 boss:'M4 11L2 4l6 4 4-6 4 6 6-4-2 8v5l-5 2v3H9v-3l-5-2zM8 13l2 1m4 0 2-1',
 elite:'M6 21v-4l-3-3V8l5-5h8l5 5v6l-3 3v4zM7 10l3 2-3 1zM17 10l-3 2 3 1zM10 21v-3m4 3v-3',
 event:'M7 7c0-6 11-6 11 0 0 4-6 4-6 8m0 4v2',
 start:'M12 2v3m0 0L3 20h18L12 5Zm0 7-4 8m4-8 4 8',
 flag:'M5 22V3m0 1c6-5 8 5 15 0v10c-7 5-9-5-15 0',
 plus:'M12 4v16M4 12h16', close:'M5 5l14 14M5 19L19 5', check:'M3 12l6 6L21 5',
 next:'M3 12h18m-7-7 7 7-7 7', exit:'M11 3H4v18h7m-1-9h12l-5-5m5 5-5 5',
 log:'M5 3h15v18H5Q2 19 5 17h15M4 4v14m4-10h8m-8 4h5',
 deck:'M8 7h12v15H8zM5 17V4h12M2 14V1h11M14 11l3 4-3 3-3-3Z',
 bag:'M7 3h10l-3 5q9 6 6 11c-2 3-14 3-16 0Q1 14 10 8ZM7 8h10M12 12v6m-3-3h6',
 lock:'M4 10h16v11H4zM7 10V7a5 5 0 0 1 10 0v3m-5 4v3',
 copy:'M4 17H2V3h14v2M7 8h14v13H7Z',
 bolt:'M13 1L4 14h7l-1 9 10-14h-7Z',
 potion:'M8 2h8m-6 0v6c-9 10-7 14 2 14s11-4 2-14V2M6 14h12',
 gold:'M12 2a10 10 0 1 0 0 20 10 10 0 0 0 0-20zm0 5 4 5-4 5-4-5z',
 star:'M12 1l3 8 8 3-8 3-3 8-3-8-8-3 8-3Z',
 camp:'M10 2c12 5 14 18 3 20-10 0-12-8-8-14q0 5 3 5 5-5 2-11zm1 19-1-4 4-5 1 6-2 3',
 sound:'M3 9h5l5-5v16l-5-5H3zM16 8q5 4 0 8M19 4q8 8 0 16',
 mute:'M3 9h5l5-5v16l-5-5H3zM17 10l5 5m-5 0 5-5',
 eye:'M1 12q11-17 22 0Q12 29 1 12zm8 0a3 3 0 1 0 6 0 3 3 0 1 0-6 0',
 target:'M12 4a8 8 0 1 0 0 16 8 8 0 1 0 0-16zM12 1v7m0 8v7M1 12h7m8 0h7',
 heart:'M12 21C-10 6 8 -2 12 7c4-9 22-1 0 14Z',
 combat:'M4 3l4 1 12 14-2 2L4 7Z M14 20l6-6 M4 21l16-17 1-1-1 5L6 21 M4 14l6 6',
};
const ico = key => '<svg class="icon '+key+'" viewBox="0 0 24 24" aria-hidden="true"><path d="'+(paths[key]||paths.star)+'"/></svg>';
const tool = (op,icon,title,txt='') => '<button type="button" class="tool" data-op="'+op+'" title="'+title+'" aria-label="'+title+'">'+ico(icon)+txt+'</button>';
const diamond = '<span class="gem"></span>';
const playerName = id => esc(room?.players?.find(p=>p.seat===id)?.name || 'P'+(id+1));
const myPlayer = g => g.players.find(p=>p.id===room.seat);
const node = (g,id) => g.nodes.find(n=>n.id===id);
const tag = (seat,txt='') => '<b class="tag" style="--tint:'+tint(seat)+'">'+(txt||'P'+(seat+1))+'</b>';
function header(g) {
 const title = g ? chapter(g.chapter) : '卡组构筑冒险';
 return '<div class="brand">'+ico('mark')+'<strong>'+title+'</strong></div>'+
 (room ? '<button class="code" data-op="copy" aria-label="复制房间码"><span>房间</span> '+esc(room.code)+' '+ico('copy')+'</button>':'')+
 '<div class="tools">'+(g?tool('bag','bag','牌组、遗物与药水','<span>'+ico('gold')+myPlayer(g).gold+'</span>')+tool('log','log','旅途记录'):'')+
 tool('sound',sound?'sound':'mute',sound?'关闭音效':'开启音效')+(room?tool('exit','exit','离开房间'):'')+'</div>';
}
function camp(join,nickname,code,resume) {
 return '<section class="welcome"><div class="horizon"><img class="wanderer" src="art/player.png" alt=""></div>'+
 '<div class="welcome-form"><div class="eyebrow">'+diamond+' 三章协作冒险 · 2 至 4 人 '+diamond+'</div><h1>并 肩 远 征</h1>'+
 '<p class="lead">共走一条路，各出一手牌。</p>'+
 '<form id="entry" autocomplete="off">'+
 '<div class="switch"><button type="button" data-op="createTab" class="'+(!join?'chosen':'')+'">创建房间</button><button type="button" data-op="joinTab" class="'+(join?'chosen':'')+'">加入房间</button></div>'+
 '<label>旅人名<input name="name" required maxlength="16" value="'+esc(nickname)+'" placeholder="输入你的名字" autocomplete="nickname"></label>'+
 '<label id="codefield" '+(join?'':'hidden')+'>房间码<input name="code" inputmode="text" autocapitalize="characters" value="'+esc(code)+'" maxlength="6" minlength="6" pattern="[A-Za-z0-9]{6}" placeholder="6 位房间码" '+(join?'required':'disabled')+'></label>'+
 '<label>房间口令<input name="password" type="password" autocomplete="off" maxlength="64" placeholder="'+(join?'没有口令可留空':'可选，留空则不设口令')+'"></label>'+
 '<button id="enter" class="primary wide">'+(join?'加入队伍':'召集队友')+ico('next')+'</button>'+
 (resume?'<button type="button" class="subtle" data-op="resume">重返房间 '+esc(resume.code)+' · '+esc(resume.name)+'</button>':'')+
 '</form></div></section>';
}
function lobby() {
 const host=room.host===room.seat;
 return '<section class="lobby"><div><div class="eyebrow">'+diamond+' 等待队友 · '+room.players.length+' / 4 '+diamond+'</div><h1>远征队集结</h1>'+
 '<div class="share"><button data-op="copy" title="复制房间码">'+esc(room.code)+ico('copy')+'</button><button data-op="invite">复制邀请链接</button></div></div>'+
 '<div class="slots">'+Array.from({length:4},(_,i)=>{
 const p=room.players.find(x=>x.seat===i);
 return '<div class="slot '+(p?'':'empty')+'" style="--tint:'+tint(i)+';--hue:'+[0,175,310,239][i]+'deg">'+
 (p?'<div class="halo"></div><img src="art/player.png" alt=""><strong>'+esc(p.name)+'</strong><span>'+(!p.online?'已断线':room.host===i?'房主':'队员')+(room.seat===i?' · 你':'')+'</span>':ico('plus')+'<span>空位</span>')+'</div>'
 }).join('')+'</div>'+
 '<div class="launch">'+(host?'<div class="begin"><label>起始章节<select id="chapter">'+[1,2,3].map(i=>'<option value="'+i+'" '+(whichChapter===i?'selected':'')+'>'+chapter(i)+'</option>').join('')+'</select></label>'+
 '<label>地图种子<input id="seed" type="text" inputmode="numeric" maxlength="18" value="'+esc(seedInput)+'" placeholder="随机"></label></div>'+
 '<button class="primary" data-op="start" '+(room.players.length<2||room.players.some(p=>!p.online)?'disabled':'')+'>'+ico('flag')+'开始远征</button>':'<p>等待房主发起远征</p>')+
 '<p class="tip">分享同一个服务器地址和房间码，至少两人在线即可出发。</p></div></section>';
}
function bar(p) {
 return '<div class="hp '+(p.block?'protected':'')+'"><i style="width:'+pc(p.hp,p.max_hp)+'"></i><b>'+p.hp+' / '+p.max_hp+'</b>'+
 (p.block?'<strong>'+ico('shield')+p.block+'</strong>':'')+'</div>';
}
function team(g) {
 return g.players.map(p=>{
 const profile=room.players.find(x=>x.seat===p.id);
 const flag=g.phase==='battle'?(p.ended?'已结束':ico('bolt')+p.energy+'　'+ico('deck')+p.handCount):
 g.phase==='map'?(g.votes?.[p.id]>=0?'已投票':'待投票'):g.phase==='choice'?(p.ready?'已完成':'选择中'):'';
 const off=!profile?.online, self=room.seat===p.id, auto=off&&!self&&room.host===room.seat&& !['won','lost'].includes(g.phase);
 return '<div class="mate '+(self?'self':'')+(p.down?' down':'')+'" style="--tint:'+tint(p.id)+'" title="'+esc(p.status)+'"><div class="mateName">'+tag(p.id)+'<b>'+playerName(p.id)+(self?' · 你':'')+'</b></div>'+
 '<span class="flag">'+(off?'已断线':p.down?'倒地':flag)+'</span>'+bar(p)+
 (auto?'<button class="replace" data-op="auto" data-i="'+p.id+'">代打一步</button>':'')+'</div>';
 }).join('');
}
// Relative positions share the map coordinate system. Spread extremely close points at small sizes.
function mapPoints(g) {
 const coords=g.nodes.map(n=>[+n.x,+n.y]);
 for(let k=0;k<2;k++){
  const vals=coords.map(p=>p[k]),low=Math.min(...vals), high=Math.max(...vals);
  for(const pair of coords)pair[k]=(k?9:7)+(pair[k]-low)/Math.max(1,high-low)*(k?82:86);
 }
 for(let step=0;step<36;step++)for(let a=0;a<coords.length;a++)for(let b=0;b<a;b++){
  const m=coords[a],n=coords[b],dx=(m[0]-n[0])*1.42,dy=m[1]-n[1],dist=Math.hypot(dx,dy)||.01;
  if(dist>=10.7)continue;
  const shove=(10.7-dist)*.43/dist;
  m[0]+=dx*shove/1.42;m[1]+=dy*shove;n[0]-=dx*shove/1.42;n[1]-=dy*shove;
 }
 return Object.fromEntries(g.nodes.map((n,i)=>[n.id,coords[i]]));
}
function routeLabels(g,id) {return (g.votes||[]).map((dest,p)=>dest===id?tag(p):'').join('')}
function atlas(g) {
 const points=mapPoints(g);
 const lines=g.edges.map(e=>{
  const [x,y]=points[e.from],[x2,y2]=points[e.to];
  const living=!e.blocked&&((e.from===g.current&&g.moves.includes(e.to))||(e.to===g.current&&g.moves.includes(e.from)));
  const cls=e.blocked?'shut':(living?'open':'')+(e.kind&&e.kind!=='road'?' special':'');
  return '<g class="'+cls+'"><path d="M'+x+' '+y+' L'+x2+' '+y2+'"/>'+(e.directed?'<path class="arrow" transform="translate('+(x+x2)/2+' '+(y+y2)/2+') rotate('+Math.atan2(y2-y,x2-x)*180/Math.PI+')" d="M-1 -1.2 1.2 0 -1 1.2Z"/>':'')+'</g>'
 }).join('');
 return '<div class="board"><div class="landscape"></div><svg class="roads" viewBox="0 0 100 100" preserveAspectRatio="none" aria-hidden="true">'+lines+'</svg>'+
 g.nodes.map(n=>{
  const here=g.current===n.id,open=g.moves.includes(n.id),votes=routeLabels(g,n.id);
  return '<button class="place '+(here?'here ':open?'available ':n.blocked?'blocked ':n.visited?'visited ':'')+(n.id===g.votes?.[room.seat]?'mine':'')+'" style="left:'+points[n.id][0]+'%;top:'+points[n.id][1]+'%" data-op="'+(open?'move':'info')+'" data-i="'+n.id+'" aria-label="'+(open?'投票前往':'查看')+esc(n.name)+'" title="'+esc(n.name)+'">'+ico(here?'flag':n.blocked?'close':n.kind)+'<span class="n-label">'+esc(n.name)+'</span>'+(votes?'<span class="votes">'+votes+'</span>':'')+'</button>'
 }).join('')+'</div>';
}
function travel(g) {
 const current=node(g,g.current),voted=g.votes.filter(x=>x>=0).length;
 return '<section class="travel">'+atlas(g)+'<aside class="routes"><div class="eyebrow">'+ico('flag')+'队伍位置</div><h2>'+esc(current.name)+'</h2>'+
 '<div class="ap">'+ico('bolt')+'共享行动力 <strong>'+g.ap+'</strong>'+(g.ap<=0?'<small>超时追击</small>':'')+'</div>'+
 (g.interactions.length?'<h3>此地可互动</h3>'+g.interactions.map(x=>'<button class="action" data-op="interact" data-i="'+x.id+'">'+ico(x.id<0?'sword':'event')+esc(x.name)+ico('next')+'</button>').join(''):'')+
 (g.moves.length?'<h3>投票选路 <span>'+voted+' / '+g.players.length+'</span></h3>'+g.moves.map(dest=>{
  const n=node(g,dest); const edge=g.edges.find(e=>(e.from===g.current&&e.to===dest)||(e.to===g.current&&e.from===dest));
  const label=({minecart:'矿车',teleport:'传送',zipline:'滑索'})[edge?.kind]||'';
  return '<button class="action '+(g.votes[room.seat]===dest?'chosen':'')+'" data-op="move" data-i="'+dest+'">'+ico(n.kind)+'<span>'+esc(n.name)+(label?' · '+label:'')+'</span><span class="trail">'+routeLabels(g,dest)+'</span></button>'
 }).join('')+'<p class="tip">全员投票后一起出发。票数相同时，按队伍席位顺序决定。</p>':
 '<p class="tip">先处理当前地点的守卫与事件，再继续前进。</p>')+
 (g.last?'<p class="last">'+esc(g.last)+'</p>':'')+'</aside></section>';
}
function cardImage(name) {
 const id=names.findIndex(s=>String(name).replace(/\+$/,'').trim()===s);
 return id<0?'<div class="drawing unknown">'+ico('star')+'</div>':'<div class="drawing" style="background-position:'+(id%8)*100/7+'% '+Math.floor(id/8)*25+'%"></div>';
}
const cost=c=>c===-1?'X':c===99?'—':esc(c);
function cardFace(c) {
 return '<b class="cost">'+cost(c.cost)+'</b><strong>'+esc(c.name)+'</strong>'+cardImage(c.name)+'<span class="description">'+esc(c.text)+'</span>'
}
function cardTitle(s){
 return names.find(x=>s===x||s.startsWith(x+'+')||s.startsWith(x+' '));
}
function choice(g) {
 const waiting=myPlayer(g).ready||!g.choices.length, many=g.choices.length>6;
 const loot=g.loot||{},gain=[loot.gold?'金币 +'+loot.gold:'',loot.healed?'回复 '+loot.healed+' 生命':'',loot.relic,loot.potion].filter(Boolean);
 const isCards=!waiting&&!many&&g.choices.filter(c=>cardTitle(c.name)).length>=Math.min(2,g.choices.length);
 const list=g.choices.map(c=>{
  const name=cardTitle(c.name);
  return '<button class="option '+(isCards&&name?'reward':'')+'" data-op="choice" data-i="'+c.id+'" '+(!c.enabled?'disabled':'')+'>'+
   (isCards&&name?cardImage(name):'')+'<strong>'+esc(c.name)+'</strong><small>'+esc(c.text)+'</small></button>';
 }).join('');
 return '<div class="choices"><section><div class="eyebrow">'+diamond+' 个人选择 · '+tag(room.seat)+' '+diamond+'</div>'+
 '<h1>'+(waiting?'等待队友':esc(g.screen||'选择奖励'))+'</h1>'+
 '<p class="story">'+esc(waiting?'你的选择已结算，全队完成后继续前进。':g.story||(gain.length?'选择一张牌加入你的牌组，也可以跳过。':g.last))+'</p>'+
 (gain.length?'<div class="loot">'+gain.map(x=>'<span>'+esc(x)+'</span>').join('')+'</div>':'')+
 (waiting?'<div class="waiting">'+g.players.map(p=>'<span>'+tag(p.id)+' '+playerName(p.id)+' '+(p.ready?ico('check'):'…')+'</span>').join('')+'</div>':
 '<div class="options '+(many?'many':isCards?'cards':'')+'">'+list+'</div>')+'</section></div>';
}
function result(g) {
 return '<section class="result"><div class="eyebrow">'+diamond+chapter(g.chapter)+diamond+'</div><h1>'+(g.phase==='won'?'远征胜利':'旅途终止')+'</h1>'+
 '<p>'+esc(g.last)+'</p><div class="waiting">'+g.players.map(p=>'<span>'+tag(p.id)+' '+playerName(p.id)+'　'+ico('gold')+p.gold+'　'+ico('deck')+p.deckCount+'</span>').join('')+'</div>'+
 '<button class="primary" data-op="finish">返回营地</button></section>';
}
