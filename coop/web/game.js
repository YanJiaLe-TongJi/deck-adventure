'use strict';
const reducedMotion=matchMedia('(prefers-reduced-motion: reduce)').matches;
const roomKey='co-op:seat',nicknameKey='co-op:name';
let roomCode=new URLSearchParams(location.search).get('room')?.toUpperCase().slice(0,6)||'';
const remember=(key,value)=>{try{if(value===null)sessionStorage.removeItem(key);else sessionStorage.setItem(key,JSON.stringify(value))}catch{}};
const read=key=>{try{return JSON.parse(sessionStorage.getItem(key))}catch{return null}};
let room=null, credentials=read(roomKey), join=!!roomCode, sound=read('sfx')!==false;
let selected=null, grab=null, actionPending=false, refreshTimer=0, reqId=0, failures=0;
let whichChapter=1,seedInput='',lastHandCount=null,toastTimer,activityTimer;
const chime=new Audio('art/chime.wav');
chime.volume=.15;
function clickSound(){if(sound){chime.currentTime=0;chime.play().catch(()=>{})}}
function update(id,markup){
 const el=$(id);
 if(el._last===markup)return false;
 el._last=markup;el.innerHTML=markup;return true;
}
function toast(text){
 const box=$('toast');clearTimeout(toastTimer);
 if($('sheet').open){
  const local=$('sheet').querySelector('.error');
  if(local){local.textContent=text;return}
 }
 box.textContent=text;box.hidden=false;toastTimer=setTimeout(()=>box.hidden=true,3000);
}
function notify(text){
 const el=$('activity');el.innerHTML=text;
 el.classList.add('visible');clearTimeout(activityTimer);
 activityTimer=setTimeout(()=>el.classList.remove('visible'),2650);
}
function modal(title,body,mode=''){
 const el=$('sheet');
 el.innerHTML='<div class="sheet-head"><h2 id="sheet-title">'+esc(title)+'</h2>'+tool('close','close','关闭')+'</div><div class="content">'+body+'<small class="error" role="alert"></small></div>';
 el.dataset.mode=mode;
 if(!el.open)el.showModal();
}
function clearModal(){if($('sheet').open)$('sheet').close()}
function showCollection(g,field) {
 const cards=g[field==='bag'?'deck':field]||[];
 const pile=field==='bag'?'牌组':field==='draw'?'抽牌堆':'弃牌堆';
 const items=[...g.relics,...g.potions];
 const detail=field==='bag'?'<p>遗物与药水</p>'+items.map(x=>'<p class="item"><strong>'+esc(x.name)+'</strong>'+esc(x.text)+'</p>').join('')+'<p>当前牌组</p>':
 '<p class="tip">'+(field==='draw'?'仅供查看，展示顺序已打乱。':'按进入弃牌堆的顺序排列。')+'</p>';
 modal(pile+' · '+cards.length+' 张',detail+'<div class="collection">'+(cards.map(c=>'<div class="sample">'+cardFace(c)+'</div>').join('')||'<p>暂无卡牌</p>')+'</div>',field);
}
function showPotion(g,i) {
 const pot=g.potions[i];if(!pot)return;
 const targets=pot.aim==='enemy'?g.enemies.filter(e=>e.selectable).map(e=>({id:e.id,label:e.name+' · '+e.hp+' 生命'})):
 [{id:-1,label:pot.aim==='all'?'全部敌人':'自己'},...(pot.allies||[]).map(id=>({id,label:'队友 P'+(id+1)+' · '+(room.players.find(p=>p.seat===id)?.name||'')}))];
 modal(pot.name,'<p>'+esc(pot.text)+'</p><label>使用对象<select id="recipient">'+targets.map(t=>'<option value="'+t.id+'">'+esc(t.label)+'</option>').join('')+'</select></label><button class="primary wide" data-op="drink" data-i="'+i+'" data-ticket="'+g.ticket+'" '+(targets.length?'':'disabled')+'>确认使用</button>','potion');
}
async function copy(text,title){
 try{await navigator.clipboard.writeText(text);toast('已复制'+title)}
 catch{
  modal(title,'<p>请复制下方内容发给队友。</p><input id="shared" aria-label="'+title+'" readonly value="'+esc(text)+'">');
  $('shared').select();
 }
}
async function post(path,data={}){
 const controller=new AbortController(),timeout=setTimeout(()=>controller.abort(),8000);
 try{
  const response=await fetch('/api/'+path,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(data),cache:'no-store',signal:controller.signal});
  const payload=await response.json();
  if(!payload.ok)throw Object.assign(new Error(payload.error||'请求失败'),payload);
  return payload;
 }finally{clearTimeout(timeout)}
}
function schedule(ms){
 clearTimeout(refreshTimer);
 if(credentials)refreshTimer=setTimeout(poll,ms??(document.hidden?2500:room?.game?.phase==='battle'?650:970));
}
function alive(){
 failures=0;$('warning').hidden=true;
}
function problem(e){
 if(e.reason==='invalid_token'||e.reason==='room_not_found'){
  returnToCamp(false);toast(e.message);return;
 }
 if(e.reason)toast(e.message);
 else if(credentials){
  failures++;
  const msg=$('warning');
  msg.hidden=false;msg.textContent='连接中断，正在重连…';
  if(!room&&!$('entry'))update('main','<div class="loading"><button class="primary" data-op="disconnect">返回营地</button></div>');
 }else toast('暂时联系不上房间服务器，请检查网络后重试。');
}
function refreshTime(){return failures?Math.min(7500,1200*failures):undefined}
async function poll() {
 if(actionPending||!credentials)return;
 const id=++reqId;
 try{
  const data=await post('state',{code:credentials.code,token:credentials.token,...(room?{since:room.revision}:{})});
  if(id===reqId){
   alive();
   if(data.unchanged)room.nextSeq=data.nextSeq;
   else accept(data);
  }
 }catch(e){if(id===reqId)problem(e)}
 finally{if(id===reqId)schedule(refreshTime())}
}
async function send(op,payload={}) {
 if(actionPending)return;
 actionPending=true;
 clearTimeout(refreshTimer);++reqId;
 document.body.setAttribute('aria-busy','true');
 try{
  const data=credentials?{code:credentials.code,token:credentials.token,...payload}:payload;
  let reply;
  try{reply=await post(op,data)}
  catch(e){
   // Retry only the exact same seat command with the original sequence number.
   if(e.reason||!['act','auto'].includes(op))throw e;
   reply=await post(op,data);
  }
  alive();clearModal();
  if(reply.left){returnToCamp(reply.started&&!['lost','won'].includes(room?.game?.phase));return true}
  accept(reply);return true;
 }catch(e){
  problem(e);
  if(e.nextSeq&&room)room.nextSeq=e.nextSeq;
  return false;
 }finally{
  actionPending=false;document.body.removeAttribute('aria-busy');
  schedule(failures?refreshTime():200);
 }
}
function act(kind,index=-1,target=-1,ally=-1,stamp=room.game.ticket){
 if(!room?.game||stamp!==room.game.ticket){toast('局面已变化，请重新选择。');return}
 if(actionPending)return;
 return send('act',{seq:room.nextSeq,action:{kind,index,target,ally,ticket:stamp}});
}
function returnToCamp(resume){
 ++reqId;clearTimeout(refreshTimer);alive();clearModal();clearSelection();
 if(!resume)remember(roomKey,null);
 room=null;credentials=null;lastHandCount=null;whichChapter=1;seedInput='';join=!!roomCode;
 renderCamp();
}
function renderCamp(){
 document.body.dataset.scene='camp';changeMap(1);
 update('top',header(null));update('party','');
 $('main').innerHTML=camp(join,read(nicknameKey)||'',roomCode,read(roomKey));
 $('main')._last=null;$('activity').classList.remove('visible');
}
function changeMap(ch){
 document.body.style.setProperty('--map','url("art/map'+ch+'.png")');
 document.body.dataset.chapter=ch;
}
function acceptanceLog(prev,g){
 if(!prev||g.revision===prev.revision)return;
 const recent=g.logs.slice(-Math.min(3,Math.max(1,g.revision-prev.revision)));
 if(g.phase==='battle'&&recent.length){
  notify(recent.map(x=>esc(x).replace(/\bP([1-4])\b/g,(_,n)=>tag(Number(n)-1))).join('<br>'));
 }else $('activity').classList.remove('visible');
 if(prev.phase!=='battle'||g.phase!=='battle'||reducedMotion)return;
 for(const [group,sel] of [['enemies','.foe[data-i="'],['players','.hero[data-player="']]){
  for(const ref of g[group]){
   const unit=document.querySelector(sel+ref.id+'"]'),before=prev[group].find(v=>v.id===ref.id);
   if(!unit||!before||before.hp===ref.hp)continue;
   const delta=ref.hp-before.hp;
   const r=unit.getBoundingClientRect();const bar=document.createElement('b');bar.className='damage'+(delta>0?' heal':'');
   bar.textContent=(delta>0?'+':'')+delta;bar.style.left=(r.left+r.width/2)+'px';bar.style.top=(r.top+r.height*.45)+'px';
   $('effects').append(bar);setTimeout(()=>bar.remove(),1100);
  }
 }
}
function accept(data){
 const prev=room?.game;
 if(room&&room.revision===data.revision&&room.host===data.host&&room.nextSeq===data.nextSeq)return;
 room=data;
 if(roomCode){
  roomCode='';
  history.replaceState(null,'',location.pathname);
 }
 credentials={code:data.code,token:data.token,name:room.players.find(p=>p.seat===room.seat).name};
 remember(roomKey,credentials);remember(nicknameKey,credentials.name);
 const g=room.game;
 if(prev?.phase!==g?.phase||prev?.ticket!==g?.ticket){
  clearSelection();
  if($('sheet').dataset.mode!=='exit')clearModal();
 }
 update('top',header(g));
 if(!g){
  document.body.dataset.scene='lobby';changeMap(whichChapter);
  update('party','');update('main',lobby());return;
 }
 changeMap(g.chapter);document.body.dataset.scene=g.phase;
 update('party',team(g));
 if(prev?.phase!==g.phase){
  lastHandCount=null;
  $('toast').hidden=true;
  $('effects').replaceChildren();
  $('main').scrollTop=0;
 }
 if(g.phase==='battle'){
  if(prev?.phase!=='battle')update('main',battle());
  combatScene(g,prev);
  if(selected&&!g.hand[selected.idx])clearSelection();
 }else if(g.phase==='map')update('main',travel(g));
 else if(g.phase==='choice')update('main',choice(g));
 else update('main',result(g));
 acceptanceLog(prev,g);
}
function clearSelection(){
 grab=null;selected=null;
 document.body.classList.remove('aiming','dragging');
 document.querySelectorAll('.picked,.aimed').forEach(e=>e.classList.remove('picked','aimed'));
 $('aim').replaceChildren();$('effects').querySelector('.ghost')?.remove();
 hint();
}
function selectCard(idx) {
 const g=room?.game;
 if(actionPending||g?.phase!=='battle'||!g.hand[idx]||myPlayer(g).ended||myPlayer(g).down)return false;
 if(!g.hand[idx].selectable){toast('这张牌当前无法打出。');return false}
 clearSelection();
 selected={idx,ticket:g.ticket};
 $('hand').children[idx].classList.add('picked');
 document.body.classList.toggle('aiming',g.hand[idx].aim==='enemy');hint();return true;
}
function outgoing(el,r,delay=0) {
 if(reducedMotion||!el)return;
 const dest=$('discardPile').getBoundingClientRect();
 const clone=document.createElement('div');clone.innerHTML=el.innerHTML;
 clone.className='sample exiting';clone.style.left=r.left+'px';clone.style.top=r.top+'px';clone.style.width=r.width+'px';clone.style.height=r.height+'px';
 $('effects').append(clone);
 const x=dest.left-r.left+(dest.width-r.width)/2,y=dest.top-r.top+(dest.height-r.height)/2;
 flightTrail(r,dest,delay);
 clone.animate([{transform:'rotate(0deg)',opacity:1},{transform:'translate('+x*.45+'px,-78px) rotate(18deg) scale(.6)',opacity:.95,offset:.56},{transform:'translate('+x+'px,'+y+'px) rotate(70deg) scale(.15)',opacity:0}],{duration:420,delay,easing:'ease-in',fill:'both'});
 setTimeout(()=>clone.remove(),450+delay);
}
async function play(target=-1){
 const g=room?.game,s=selected;
 if(!s||!g||g.phase!=='battle')return;
 const card=g.hand[s.idx];if(!card){clearSelection();return}
 if(card.aim==='enemy'&&(target<0||!g.enemies.find(e=>e.id===target)?.selectable)){clearSelection();toast('请选择存活的敌人。');return}
 if(!card.legal){
  clearSelection();toast(card.cost>myPlayer(g).energy?'能量不足，卡牌已退回。':'这张牌当前无法打出。');return;
 }
 const old=$('hand').children[s.idx];const r=old.getBoundingClientRect();
 clearSelection();
 const ok=await act('play',s.idx,card.aim==='enemy'?target:-1,-1,s.ticket);
 if(ok&&room?.game?.phase==='battle'){
  outgoing(old,r);
 }
}
function aimAt(x,y){
 const from=$('hand').children[selected.idx].getBoundingClientRect();
 const ax=from.left+from.width/2,ay=from.top+7;
 const dir=x>=ax?1:-1,kx=ax+(x-ax)*.23+dir*24,ky=Math.max(20,Math.min(ay,y)-86);
 const d='M'+ax+','+ay+' Q'+kx+','+ky+' '+x+','+y;
 const angle=Math.atan2(y-ky,x-kx)*180/Math.PI;
 $('aim').innerHTML='<path d="'+d+'" stroke="#581d1c" stroke-width="8"/><path d="'+d+'" stroke="#ff7862" stroke-width="4"/><path d="'+d+'" stroke="#ffe2ae" stroke-width="2.4" stroke-dasharray="3 14"/><path transform="translate('+x+' '+y+') rotate('+angle+')" fill="#ff8879" stroke="#6e2522" stroke-width="2" d="M1 0-24 12-17 0-24-12Z"/>';
}
let muteClick=0;
document.addEventListener('pointerdown',ev=>{
 const card=ev.target.closest('.card');
 if(!card||ev.button!==0||!ev.isPrimary||card.disabled)return;
 const idx=+card.dataset.i,again=selected?.idx===idx;
 if(!selectCard(idx))return;
 grab={x:ev.clientX,y:ev.clientY,id:ev.pointerId,again,drag:false};
 card.setPointerCapture(ev.pointerId)
});
document.addEventListener('pointermove',ev=>{
 if(!selected||!room?.game||room.game.phase!=='battle')return;
 const c=room.game.hand[selected.idx];if(!c)return;
 const x=ev.clientX,y=ev.clientY;
 if(grab&&grab.id===ev.pointerId&&Math.hypot(x-grab.x,y-grab.y)>8){
   grab.drag=true;document.body.classList.add('dragging')
 }
 if(c.aim==='enemy'){
  aimAt(x,y);
  const t=document.elementFromPoint(x,y)?.closest('.foe');
  document.querySelectorAll('.foe').forEach(el=>el.classList.toggle('aimed',t===el&&!el.classList.contains('invalid')));
 }else if(grab?.drag){
  let ghost=$('effects').querySelector('.ghost');
  if(!ghost){ghost=document.createElement('div');ghost.className='ghost sample';ghost.innerHTML=cardFace(c);$('effects').append(ghost)}
  ghost.style.left=x+'px';ghost.style.top=y+'px';
 }
});
document.addEventListener('pointerup',ev=>{
 if(!grab||ev.pointerId!==grab.id||!selected)return;
 const prev=grab;grab=null;muteClick=performance.now()+150;
 const c=room.game.hand[selected.idx];if(!c)return;
 if(prev.drag){
   const hit=document.elementFromPoint(ev.clientX,ev.clientY)?.closest('.foe');
   if(c.aim==='enemy'&&hit)play(+hit.dataset.i);
   else if(c.aim!=='enemy'&&ev.clientY<$('hand').getBoundingClientRect().top&&ev.clientY>$('main').getBoundingClientRect().top)play();
   else clearSelection();
 }else if(prev.again)clearSelection();
});
document.addEventListener('pointercancel',clearSelection);
document.addEventListener('contextmenu',ev=>{if(selected){ev.preventDefault();clearSelection()}});
document.addEventListener('keydown',e=>{
 if($('sheet').open||/INPUT|SELECT|TEXTAREA/.test(e.target.tagName))return;
 if(e.key==='Escape'){clearSelection();return}
 if(room?.game?.phase!=='battle'||e.repeat||e.altKey||e.ctrlKey||e.metaKey)return;
 if(/^[1-9]$/.test(e.key))selectCard(Number(e.key)-1);
 if(e.key==='Enter'&&selected&&room.game.hand[selected.idx]?.aim!=='enemy'){e.preventDefault();play()}
 if(e.key===' '&&!selected&&!$('end').disabled){e.preventDefault();act('end')}
});
document.addEventListener('submit',e=>{
 if(e.target.id!=='entry')return;
 e.preventDefault();
 const data=Object.fromEntries(new FormData(e.target));
 if(!join)delete data.code;else data.code=data.code.toUpperCase();
 send(join?'join':'create',data);
});
document.addEventListener('input',e=>{
 if(e.target.id==='seed')seedInput=e.target.value;
 if(e.target.id==='chapter'){whichChapter=+e.target.value;changeMap(whichChapter)}
});
document.addEventListener('click',e=>{
 const el=e.target.closest('[data-op]'),g=room?.game;
 if(!el){
   if(selected&&e.target.closest('.battle')&&!e.target.closest('#hand')){
    if(g.hand[selected.idx]?.aim==='enemy')clearSelection();else play()
   }
   return;
 }
 const op=el.dataset.op,i=+el.dataset.i;
 if(el.disabled||actionPending||(op==='card'&&performance.now()<muteClick))return;
 if(!['card','enemy'].includes(op))clearSelection();
 if(op!=='sound')clickSound();
 switch(op){
  case 'sound':sound=!sound;remember('sfx',sound);clickSound();update('top',header(g));break;
  case 'close':clearModal();break;
  case 'createTab':
  case 'joinTab':{
   join=op==='joinTab';$('codefield').hidden=!join;
   $('entry').elements.code.required=join;
   $('entry').elements.code.disabled=!join;
   for(const b of document.querySelectorAll('.switch button'))b.classList.toggle('chosen',b===el);
   $('entry').elements.password.placeholder=join?'没有口令可留空':'可选，留空则不设口令';
   $('enter').innerHTML=(join?'加入队伍':'召集队友')+ico('next');break
  }
  case 'disconnect':returnToCamp(true);break;
  case 'resume':credentials=read(roomKey);if(credentials)poll();break;
  case 'copy':copy(room.code,'房间码');break;
  case 'invite':copy(location.origin+'/?room='+encodeURIComponent(room.code),'邀请链接');break;
  case 'start':{
   const seed=seedInput.trim();
   if(seed&&!/^[0-9]{1,18}$/.test(seed)){toast('种子需为不超过 18 位的非负整数。');break}
   send('start',{seed,chapter:whichChapter});break
  }
  case 'exit':modal('离开房间',g?'<p>你的座位将保留。重返此页可继续对局，离线期间房主可以代打。</p><button data-op="leave" class="primary wide">暂离队伍</button>':'<p>确认离开当前队伍？</p><button data-op="leave" class="primary wide">离开</button>','exit');break;
  case 'finish':case 'leave':send('leave');break;
  case 'auto':send('auto',{seq:room.nextSeq,seat:i});break;
  case 'info':{const n=node(g,i);toast(n.name+' · '+(n.blocked?'已封锁':n.id===g.current?'队伍在此':n.visited?'已经探访':'需从相邻地点前往'));break}
  case 'log':modal('旅途记录','<p class="tip">地图种子 '+esc(g.seed)+' · '+chapter(g.chapter)+'</p>'+g.logs.slice().reverse().map(x=>'<p class="item">'+esc(x)+'</p>').join(''),'log');break;
  case 'move':case 'interact':case 'choice':act(op,i);break;
  case 'end':act('end');break;
  case 'bag':case 'draw':case 'discard':showCollection(g,op);break;
  case 'potion':showPotion(g,i);break;
  case 'drink':{const pot=g.potions[i],v=+$('recipient').value;
   if(pot)act('potion',i,pot.aim==='enemy'?v:-1,pot.aim==='self'?v:-1,+el.dataset.ticket);break}
  case 'card':selectCard(i);break;
  case 'enemy':{
   if(selected){play(i);break}
   const foe=g.enemies.find(x=>x.id===i);
   toast(foe.name+' · '+foe.intent+(foe.target>=0?' → P'+(foe.target+1):'')+' '+foe.status);break
  }
 }
});
document.addEventListener('visibilitychange',()=>{if(!document.hidden&&!actionPending)schedule(10)});
window.addEventListener('blur',clearSelection);
$('embers').innerHTML=Array.from({length:23},(_,i)=>'<i style="--x:'+((i*73)%98)+'%;--delay:-'+(i*.9)+'s;--duration:'+(8+i%7)+'s"></i>').join('');
if(credentials&&(!roomCode||roomCode===credentials.code)){poll()}
else{credentials=null;renderCamp()}
