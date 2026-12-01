'use strict';
const catalog = JSON.parse(document.querySelector('#catalog').textContent);
const byId = new Map(catalog.map(e => [e.id, e]));
const groups = {
  cards: ['卡牌', '▤', '费用、效果与升级'],
  people: ['角色与古神', '♜', '开局与章节赠礼'],
  enemies: ['敌人', '♞', '生命、招式与阶段'],
  encounters: ['遭遇', '⚔', '地区与敌方编队'],
  events: ['事件', '◇', '条件、代价与分支'],
  relics: ['遗物', '◈', '获取途径与效果'],
  potions: ['药水', '⚗', '战斗中的消耗品'],
  rules: ['游戏机制', '≋', '行动与生成顺序'],
  training: ['单场训练', '◎', '旅人与守卫的独立规则']
};
const index =
    Object.fromEntries(Object.keys(groups).map(k => [k, catalog.filter(e => e.group === k)]));
const reverse = new Map(catalog.map(e => [e.id, []]));
for (const item of catalog)
  for (const to of item.links) reverse.get(to).push(item.id);
const textIndex =
    catalog.map(e => [e.name, e.tag, e.summary, e.id, ...e.fields.flat()].join(' ').toLowerCase());
const main = document.querySelector('#main'), nav = document.querySelector('#nav');
const find = document.querySelector('#find'), menu = document.querySelector('#menu'),
      side = document.querySelector('#side');
const safe = text => String(text).replace(
    /[&<>"']/g, c => ({'&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', '\'': '&#39;'}[c]));
const url = (kind, id, filter) =>
    '#' + [kind, id, filter].filter(s => s !== undefined).map(encodeURIComponent).join('/');
const entryUrl = id => safe(url('entry', id));
const groupUrl = (key, filter) => safe(url('group', key, filter));
const navLink = (href, icon, name, n) => '<a class="navlink" href="' + href +
    '"><i aria-hidden="true">' + icon + '</i>' + safe(name) +
    (n === undefined ? '' : '<small>' + n + '</small>') + '</a>';
function makeNav() {
  const entry = k => navLink(groupUrl(k), groups[k][1], groups[k][0], index[k].length);
  nav.innerHTML = navLink('#home', '⌂', '档案总览') + '<div class="navlabel">图鉴</div>' +
      ['cards', 'people', 'enemies', 'encounters', 'events', 'relics', 'potions'].map(entry).join(
          '') +
      '<div class="navlabel">规则与训练</div>' + entry('rules') + entry('training');
}
function landscape() {
  const canvas = document.querySelector('#landscape');
  if (!canvas) return;
  const ctx = canvas.getContext('2d');
  if (!ctx) return;
  const w = canvas.width, h = canvas.height;
  const grad = ctx.createLinearGradient(0, 0, 0, h);
  grad.addColorStop(0, '#465657');
  grad.addColorStop(.66, '#a58c71');
  grad.addColorStop(1, '#596e5d');
  ctx.fillStyle = grad;
  ctx.fillRect(0, 0, w, h);
  function rect(x, y, a, b, color) {
    ctx.fillStyle = color;
    ctx.fillRect(x, y, a, b);
  }
  for (let i = 0; i < 55; i++) rect((i * 71 + 31) % w, (i * 17 + 9) % 53, 1, 1, '#bcb59c');
  for (let dy = -14; dy < 15; dy++) {
    const half = Math.floor(Math.sqrt(210 - dy * dy));
    rect(335 - half, 34 + dy, half * 2, 1, '#e1c68f');
  }
  function ridge(base, amp, step, color, phase) {
    for (let x = 0; x < w; x += step) {
      const peak = Math.abs(Math.sin(x * .017 + phase) * .61 + Math.sin(x * .048 + phase) * .39);
      const y = base - Math.round(peak * amp);
      rect(x, y, step, h - y, color);
    }
  }
  ridge(89, 52, 3, '#687977', .5);
  ridge(99, 33, 2, '#4c6861', 1.3);
  const tower = '#435853';
  rect(284, 60, 18, 42, tower);
  rect(282, 57, 22, 7, tower);
  rect(284, 52, 3, 7, tower);
  rect(291, 51, 3, 7, tower);
  rect(299, 53, 3, 7, tower);
  rect(303, 76, 10, 25, tower);
  rect(289, 66, 2, 6, '#b09b72');
  for (let layer = 0; layer < 2; layer++) {
    const color = layer ? '#263f37' : '#38544b';
    const base = layer ? 112 : 103;
    for (let n = 0; n < 33; n++) {
      const x = (n * 37 + layer * 19) % w, ht = 9 + ((n * 19) % 25);
      for (let y = 0; y < ht; y += 2) {
        const half = Math.floor(y * .22) + (y % 8 === 0 ? 1 : 0);
        rect(x - half, base - ht + y, 2 * half + 1, 2, color);
      }
    }
  }
  ridge(119, 10, 2, '#263b30', .4);
  rect(0, 120, w, 8, '#1d3028');
  const art = JSON.parse(document.querySelector('#hero-art').textContent);
  art.rows.forEach((row, y) => [...row].forEach((v, x) => {
    if (v !== '.') rect(307 + x * 2, 78 + y * 2, 2, 2, art.colors[Number(v)]);
  }));
}
function cover() {
  return '<section class="hero"><canvas aria-hidden="true" width="400" height="128" id="landscape"></canvas><div><span class="eyebrow">铁甲战士 · 三章冒险</span><h1>登塔档案</h1><p>查阅牌面、追踪敌人招式，了解每一步如何结算。</p><a class="action" href="' +
      groupUrl('cards') + '">查阅卡牌</a><a class="action secondary" href="' + entryUrl('turn') +
      '">回合结算</a></div></section>';
}
function tile(k) {
  const [name, symbol, desc] = groups[k];
  return '<a class="tile" href="' + groupUrl(k) + '"><span aria-hidden="true" class="badge t-' + k +
      '">' + symbol + '</span><span><strong>' + name + '</strong><small>' + desc +
      '</small></span><span class="count">' + index[k].length + '</span></a>';
}
function ruleTile(id) {
  const e = byId.get(id);
  return '<a class="rulelink" href="' + entryUrl(id) + '"><strong>' + safe(e.name) +
      '</strong><small>' + safe(e.summary) + '</small></a>';
}
function home() {
  main.innerHTML = cover() +
      '<section class="sect"><div class="sectionhead"><h2>游戏图鉴</h2><small>按类别查阅</small></div><div class="catalog">' +
      ['cards', 'people', 'enemies', 'encounters', 'events', 'relics', 'potions', 'training']
          .map(tile)
          .join('') +
      '</div></section><section class="sect"><div class="sectionhead"><h2>机制手册</h2><a href="' +
      groupUrl('rules') + '">全部机制</a></div><div class="rulegrid">' +
      ['turn', 'events-order', 'rewards', 'maps'].map(ruleTile).join('') + '</div></section>';
  landscape();
}
function results(list) {
  return list.length ? '<div class="results">' +
          list.map(
                  e => '<a class="result" data-tag="' + safe(e.tag) + '" href="' + entryUrl(e.id) +
                      '"><span class="tag">' + safe(e.tag) + '</span><strong>' + safe(e.name) +
                      '</strong><small>' + safe(e.summary) + '</small></a>')
              .join('') +
          '</div>' :
                       '<p class="empty">没有匹配的条目。可以换一个名称、效果或招式再查。</p>';
}
function category(k, tag) {
  const all = index[k], matched = tag ? all.filter(e => e.tag === tag) : all;
  const chips = ['', ...new Set(all.map(e => e.tag))]
                    .map(
                        t => '<a class="' + ((tag || '') === t ? 'active' : '') + '" href="' +
                            groupUrl(k, t || undefined) + '">' + safe(t || '全部') + '</a>')
                    .join('');
  main.innerHTML = '<header class="heading"><h1>' + groups[k][0] + '</h1><p>' + groups[k][2] +
      ' · ' + matched.length + ' 个条目</p></header><div class="filter" aria-label="按标签筛选">' +
      chips + '</div>' + results(matched);
}
function detail(e) {
  const related = [...new Set([...e.links, ...reverse.get(e.id)])];
  let facts;
  if (e.group === 'rules')
    facts = '<ol class="sequence">' +
        e.fields.map(([k, v]) => '<li><strong>' + safe(k) + '</strong><p>' + safe(v) + '</p></li>')
            .join('') +
        '</ol>';
  else
    facts = '<dl class="facts">' +
        e.fields.map(([k, v]) => '<div><dt>' + safe(k) + '</dt><dd>' + safe(v) + '</dd></div>')
            .join('') +
        '</dl>';
  const links =
      related.map(id => '<a href="' + entryUrl(id) + '">' + safe(byId.get(id).name) + '</a>')
          .join('');
  const note = e.group === 'enemies' ?
      '<p class="meta">招式列出模型的基础数值和标记。实际伤害、特殊效果与行动顺序以当前战斗意图为准。</p>' :
      '';
  main.innerHTML = '<a class="back" href="' + groupUrl(e.group) + '">全部' + groups[e.group][0] +
      '</a><article class="detail"><span class="tag">' + safe(e.tag) + '</span><h1>' +
      safe(e.name) + '</h1><p>' + safe(e.summary) + '</p>' + facts + note +
      (links ? '<h2>关联条目</h2><div class="relations">' + links + '</div>' : '') + '</article>';
}
function parsed() {
  try {
    return location.hash.slice(1).split('/').map(decodeURIComponent);
  } catch {
    return ['invalid'];
  }
}
function render() {
  const [kind, key, tag] = parsed();
  let active = '#home', title = '总览';
  if (kind !== 'search') find.value = '';
  if (kind === 'group' && Object.hasOwn(groups, key)) {
    category(key, tag);
    title = groups[key][0];
    active = groupUrl(key);
  } else if (kind === 'entry' && byId.has(key)) {
    const e = byId.get(key);
    detail(e);
    title = e.name;
    active = groupUrl(e.group);
  } else if (kind === 'search') {
    const q = (key || '').trim();
    find.value = key || '';
    const parts = q.toLowerCase().split(/\s+/);
    const list = q ? catalog.filter((_, i) => parts.every(p => textIndex[i].includes(p))) : [];
    list.sort(
        (a, b) => Number(b.name === q) - Number(a.name === q) ||
            Number(b.name.includes(q)) - Number(a.name.includes(q)));
    main.innerHTML = '<header class="heading"><h1>搜索结果</h1><p role="status">' + safe(q) +
        ' · ' + list.length + ' 个匹配条目</p></header>' + results(list);
    title = '检索';
    active = '';
  } else if (!kind || kind === 'home')
    home();
  else {
    main.innerHTML = '<h1>未找到这个条目</h1><a href="#home">返回档案总览</a>';
    title = '条目不存在';
  }
  document.title = title === '总览' ? '登塔档案 · 游戏 Wiki' : title + ' · 登塔档案';
  document.querySelector('#crumb').textContent = '游戏档案 / ' + title;
  for (const a of nav.querySelectorAll('a')) {
    const current = a.getAttribute('href') === active;
    a.classList.toggle('active', current);
    if (current)
      a.setAttribute('aria-current', 'page');
    else
      a.removeAttribute('aria-current');
  }
  side.classList.remove('open');
  menu.setAttribute('aria-expanded', 'false');
}
let origin = '';
function search() {
  const q = find.value, onSearch = parsed()[0] === 'search';
  if (!q) {
    if (onSearch) {
      history.replaceState(null, '', origin || '#home');
      render();
    }
    return;
  }
  if (!onSearch) origin = location.hash || '#home';
  history[onSearch ? 'replaceState' : 'pushState'](null, '', url('search', q));
  render();
  window.scrollTo(0, 0);
}
find.addEventListener('input', e => {
  if (!e.isComposing) search();
});
find.addEventListener('compositionend', search);
menu.onclick = () => {
  const open = side.classList.toggle('open');
  menu.setAttribute('aria-expanded', String(open));
  if (open) side.querySelector('nav a').focus();
};
document.addEventListener('keydown', e => {
  if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'k') {
    e.preventDefault();
    find.focus();
    find.select();
  }
  if (e.key === 'Escape' && document.activeElement === find) {
    find.value = '';
    search();
    find.blur();
  }
});
window.addEventListener('hashchange', () => {
  render();
  window.scrollTo(0, 0);
  main.focus({preventScroll: true});
});
makeNav();
render();
