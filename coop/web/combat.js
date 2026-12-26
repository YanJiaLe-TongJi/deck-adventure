'use strict';
function beast(e) {
 if (/SPIDER/.test(e.key))return '<svg class="monster" viewBox="0 0 96 80" shape-rendering="crispEdges">'+
 '<g fill="none" stroke-linejoin="bevel"><path stroke="#231528" stroke-width="8" d="M48 49L24 17 3 64M49 46L14 34 8 72M37 49L26 69 18 77M49 45L79 18 94 58M52 47L80 44 88 70M54 50L65 71 76 76"/>'+
 '<path stroke="#ae5f44" stroke-width="3" d="M48 46L24 15 3 61M49 43L14 31 8 69M37 46L26 66 18 74M49 42L79 15 94 55M52 44L80 41 88 67M54 47L65 68 76 73"/></g>'+
 '<path fill="#231528" d="M23 35l16-3 4-11 22-8 18 11v19L63 59H49L32 66 18 51Z"/><path fill="#6e3a4e" d="M39 34l8-11 17-6 15 9v14L64 52 54 51zm-17 1h18l11 11-6 10-20 4-4-7Z"/><path fill="#de855c" d="m43 30 8-7 14-4 10 9-12-1-7 10-3-9ZM24 37h15l-8 7-7-2Z"/><path fill="#ffe773" d="M23 45h6v6h-6zm12 2h7v6h-7z"/><path fill="#e0c4aa" d="m21 54 6 5-4 10zm17 5 6-3-10 14Z"/></svg>';
 if (/BARLOK|BOSS|LORD/.test(e.key))return '<svg class="monster" viewBox="0 0 100 104" shape-rendering="crispEdges">'+
 '<path fill="#1c1722" d="m37 25-9-7V2l15 12 13-5 12 5L81 4l-3 18-9 6 21 7-4 13-3 11 13 41-36-4-37 4 2-32-9-8 5-21Z"/>'+
 '<path fill="#943e36" d="m39 34 38-2 7 6-8 19 15 36-27-10 7-18-9-14-21 33-17 10 9-41Z"/>'+
 '<path fill="#62404b" d="M35 15l16 7 15-5 6 8-8 14-22-2Zm-5 17 16 6-3 12-23 9-2-10Zm15 10 17-2-5 11 9 14-13 9-7-20zm23-8 16 5-10 16-13-9ZM31 58l13-6 3 14-10 9-14-4Zm4 19 11-4 4 21-22 1Zm22 0 11-6 15 25-26-2Z"/>'+
 '<path fill="#b16a4c" d="M31 7l16 12-8 7-6-9zm26 14 20-12-3 10-7 5ZM21 48l9-12 10 3-8 6zm51-13 11 6-4 6-4-6-11 5zM32 61l11-4-12 12Zm9 17 3 9-12 2Zm16 1 12-3 6 13Z"/>'+
 '<path fill="#ffbf55" d="m33 13 6 4v3zm29 8 12-10-1 6zM39 27l10 2-6 4zm15 2 11-3-8 7zM51 49l6 6-6 8-4-8Z"/>'+
 '<path fill="#2b1922" d="M4 96l9-28 33-35 7 7-32 45Z"/><path fill="#8e473b" d="M6 92l10-25 29-31 3 4-30 39Z"/><path fill="#ff983f" d="M6 92l10-24 5-2 16-20-12 20-6 3-5 13Z"/></svg>';
 return '<img class="monster" src="art/goblin.png" alt="">';
}
function enemies(g) {
 const live=g.enemies.filter(e=>e.hp>0);
 return live.map(e=>{
  const damage=Number(e.attack)||0,shield=String(e.intent||'').match(/盾(\d+)/);
  const what=damage>0?(damage<=6?'dagger':damage<12?'sword':'axe'):shield?'shield':'star';
  const hue=/THROWER|SPIDER/.test(e.key)?-93:/GUARD/.test(e.key)?167:/PATROL/.test(e.key)?22:0;
  const target=damage>0&&e.target>=0?tag(e.target):'';
  return '<button class="foe '+(e.selectable===false?'invalid':'')+'" style="--hue:'+hue+'deg" data-op="enemy" data-i="'+e.id+'" aria-label="'+esc(e.name)+'，'+e.hp+' 生命，'+esc(e.intent)+'">'+
   '<span class="intent" title="'+esc(e.intent)+'">'+ico(what)+(damage||shield?.[1]||esc(e.intent))+target+'</span>'+
   '<strong>'+esc(e.name)+'</strong>'+bar(e)+'<small>'+esc(String(e.status||'').replace(/盾\d+\s*/,''))+'</small>'+
   beast(e)+'</button>'
 }).join('');
}
function playerFigures(g) {
 const me=myPlayer(g);
 const order=g.players.filter(p=>p.id!==me.id).concat(me);
 return order.map((p,i)=>'<div data-player="'+p.id+'" class="hero '+(p.down?'down ':'')+(p.id===me.id?'local':'')+'" style="--i:'+i+';--hue:'+[0,175,310,239][p.id]+'deg">'+
 '<img src="art/player.png" alt="">'+tag(p.id,p.id===me.id?'我':'')+
 (p.id===me.id?bar(p)+'<small>'+esc(p.status)+'</small>':'')+'</div>').join('');
}
function renderCards(g) {
 const count=g.hand.length,me=myPlayer(g);
 return g.hand.map((c,i)=>{
 const d=i-(count-1)/2;
 return '<button class="card '+(!c.legal?'unaffordable ':'')+'" title="'+esc(c.name+' · '+cost(c.cost)+' 费 · '+c.text)+'" data-op="card" data-i="'+i+'" style="--d:'+d+';--arc:'+d*d+';--z:'+i+'"'+(me.ended||me.down?' disabled':'')+'>'+cardFace(c)+'</button>'
 }).join('');
}
function flightTrail(from,to,delay){
 const x=from.left+from.width/2,y=from.top+from.height/2;
 const x2=to.left+to.width/2,y2=to.top+to.height/2;
 const line=document.createElementNS('http://www.w3.org/2000/svg','svg');
 line.setAttribute('class','flight-line');
 line.innerHTML='<path d="M'+x+' '+y+' Q'+(x+x2)*.5+' '+(Math.min(y,y2)-120)+' '+x2+' '+y2+'" pathLength="100"/>';
 $('effects').prepend(line);
 line.firstChild.animate([{strokeDashoffset:25,opacity:0},{strokeDashoffset:-26,opacity:.83,offset:.48},{strokeDashoffset:-105,opacity:0}],{duration:470,delay,fill:'both'});
 setTimeout(()=>line.remove(),500+delay);
}
function combatScene(g,prev) {
 const p=myPlayer(g);
 update('round','第 '+g.turn+' 回合');
 update('heroes',playerFigures(g));
 update('foes',enemies(g));
 const cards=$('hand');
 if(prev?.phase==='battle'&&prev.turn!==g.turn){
  [...cards.children].forEach((el,i)=>outgoing(el,el.getBoundingClientRect(),i*30));
  lastHandCount=0;cards._last=null;
 }
 cards.style.setProperty('--spread',Math.min(1,5.2/Math.max(1,g.hand.length-1)));
 // Keep pointer capture during a teammate’s move by leaving the hand DOM intact.
 if(update('hand',renderCards(g))){
   if(selected)cards.children[selected.idx]?.classList.add('picked');
   const count=lastHandCount, additions=count===null?g.hand.length:Math.max(0,g.hand.length-count);
   lastHandCount=g.hand.length;
   if(additions&&!reducedMotion){
    const draw=$('drawPile').getBoundingClientRect();
    [...cards.children].slice(-additions).forEach((el,i)=>{
      const r=el.getBoundingClientRect(),dx=draw.x-r.x;
      flightTrail(draw,r,i*55);
      el.animate([{transform:'translate('+dx+'px, 60px) rotate(-52deg) scale(.24)',opacity:.1},
        {transform:'translate('+dx*.48+'px, -42px) rotate(-10deg) scale(.57)',opacity:.9,offset:.55},
        {transform:getComputedStyle(el).transform,opacity:1}],{duration:420,delay:55*i,easing:'ease-out',fill:'backwards'});
    })
   }
 }
 update('potions',g.potions.map((x,i)=>'<button class="vial" data-op="potion" data-i="'+i+'" title="'+esc(x.text)+'" '+(p.ended||p.down?'disabled':'')+'>'+ico('potion')+esc(x.name)+'</button>').join(''));
 update('energy','<b>'+p.energy+'</b><small>能量</small>');
 update('drawPile',ico('deck')+'<span>抽牌 '+g.drawCount+'</span>');
 update('discardPile',ico('deck')+'<span>弃牌 '+g.discardCount+'</span>');
 const ended=g.players.filter(x=>x.ended||x.down).length;
 update('end',p.down?'已倒地':p.ended?'等待队友 '+ended+'/'+g.players.length:'结束回合');
 $('end').disabled=p.ended||p.down;
 hint();
}
function hint() {
 const g=room?.game;
 if(g?.phase!=='battle'||!$('battleHint'))return;
 const card=g.hand[selected?.idx],me=myPlayer(g);
 const txt=me.down?'已倒地，等待队友结算':me.ended?'队友仍可出牌，全部结束后敌方行动':card?
  esc(card.name)+'　'+(card.aim==='enemy'?'选择一名敌人':card.aim==='all'?'在战场松手，对全体生效':'在战场松手，对自己生效')+
  (card.legal?'':card.cost>me.energy&&card.cost<99?' · 能量不足':' · 暂不可用'):
  '选牌后点目标，或将卡牌拖到战场';
 update('battleHint',txt);
}
function battle() {
 return '<section class="battle"><div id="round"></div><div id="ground"><div id="heroes"></div><div id="foes"></div></div>'+
 '<div id="potions"></div><div id="battleHint" role="status"></div><div id="energy"></div>'+
 '<button id="drawPile" data-op="draw"></button><button id="discardPile" data-op="discard"></button>'+
 '<div id="hand"></div><button id="end" data-op="end" class="primary"></button></section>';
}
