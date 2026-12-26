"""Render the authoritative map, shared battlefield and private decisions."""
from functools import lru_cache
from math import hypot

from .graphics import (BLUE, GOLD, GRAY, INK, LINE, MINT, RED, TEXT, TINT, Frame,
                       art_index)

KIND = dict(start='起点', combat='守军', elite='精英', event='事件', boss='首领')
ROAD = dict(road='', minecart='矿车', zipline='滑索', teleport='传送')
TOP = 136


def cost(item):
    return {-1: 'X', 99: '—'}.get(item['cost'], str(item['cost']))


@lru_cache(maxsize=8)
def map_points(coords, width, height):
    # Preserve authored landmarks. Resolve overlapping pins on compact displays.
    xs, ys = zip(*coords)
    left, right, upper, lower = min(xs), max(xs), min(ys), max(ys)
    pts = [[55 + (x - left) / max(1, right - left) * (width - 110),
            TOP + 40 + (y - upper) / max(1, lower - upper) * (height - 85)] for x, y in coords]
    for step in range(30):
        moved = False
        for i, a in enumerate(pts):
            for b in pts[:i]:
                dx, dy = a[0] - b[0], a[1] - b[1]
                distance = hypot(dx, dy)
                if distance < 56:
                    push = (56 - distance) * .5 / max(.01, distance)
                    for p, sign in ((a, 1), (b, -1)):
                        p[0] = min(width - 33, max(33, p[0] + sign * dx * push))
                        p[1] = min(TOP + height - 36, max(TOP + 34, p[1] + sign * dy * push))
                    moved = True
        if not moved:
            break
    return pts


class Table(Frame):
    def __init__(self, width, height, view):
        super().__init__(width, height, view.art, view.hover)
        self.view = view
        room = self.room = view.snapshot
        self.g = room['game']
        self.seat = room['seat']
        self.me = self.g['players'][self.seat]
        self.phase = self.g['phase']
        self.nodes = self.g['nodes']
        self.here = self.nodes[self.g['current']]
        self.pages = 1

    def name(self, idx):
        return self.room['players'][idx]['name']

    def render(self):
        self.header()
        self.roster()
        if self.phase == 'map':
            self.atlas()
        elif self.phase == 'battle':
            self.backdrop()
            self.label(self.w / 2, self.h / 2, '正在进入战场…', 28, GOLD, True, 'm')
        elif self.phase == 'choice':
            self.choices()
        else:
            self.result()
        if self.view.modal:
            self.modal()
        return self

    def header(self):
        room, g, w = self.room, self.g, self.w
        self.box(0, 0, w, 56, '#081422', r=0)
        self.icon('diamond', 29, 28, GOLD, 1.27)
        self.label(51, 27, '第' + '一二三'[g['chapter'] - 1] + '章', 21, GOLD, True)
        self.label(133, 27, g['mapName'], 20, TEXT, True, width=w - 835)
        self.label(w - 690, 28, '房间  ' + room['code'], 16, GRAY, True)
        self.label(w - 520, 28, f"金币  {self.me['gold']}", 17, GOLD, True)
        self.button('bag', w - 403, 11, 118, 34, '牌组与遗物', size=16)
        self.button('log', w - 276, 11, 84, 34, '记录', size=16)
        self.button('sound', w - 183, 11, 88, 34, '音效 ' + ('开' if self.view.sound else '关'), size=16)
        self.button('leave', w - 86, 11, 72, 34, '离开', size=16, accent=RED)

    def roster(self):
        players = self.g['players']
        w = (self.w - 28 - 10 * (len(players) - 1)) / len(players)
        for p in players:
            i = p['id']
            x, y = 14 + i * (w + 10), 58
            mine, host = i == self.seat, self.room['host'] == i
            offline = not self.room['players'][i]['online']
            info = f"P{i+1}  {self.name(i)}   金币 {p['gold']}   牌组 {p['deckCount']} 张"
            if p['status']:
                info += '\n' + p['status']
            hot = self.hit(('member', i), x, y, w, 68, info)
            self.box(x, y, w, 68, '#213a4c' if hot else '#13283d' if mine else '#111f30',
                     TINT[i] if mine or hot else LINE, 7)
            self.box(x + 10, y + 9, 35, 22, TINT[i], r=4)
            self.label(x + 27, y + 19, 'P' + str(i + 1), 15, INK, True, 'm')
            tag = ('房主' if host else '') + (' · 我' if mine and host else '我' if mine else '')
            room = w - 150 - (68 if mine and host else 38 if tag else 0)
            self.label(x + 52, y + 19, self.name(i), 17, TEXT, True, width=room)
            if tag:
                self.label(x + 56 + room, y + 19, tag, 14, TINT[i])
            if self.phase == 'battle':
                flag = '倒地' if p['down'] else '已结束' if p['ended'] else f"能量 {p['energy']}  牌 {p['handCount']}"
                can_act = not (p['down'] or p['ended'])
            elif self.phase == 'map':
                can_act = self.g['votes'][i] < 0
                flag = '待投票' if can_act else '已投票'
                if not self.g['moves']:
                    flag = '待互动'
            elif self.phase == 'choice':
                can_act = not p['ready']
                flag = '选择中' if can_act else '已确认'
            else:
                can_act, flag = False, '已结算'
            self.label(x + w - 11, y + 20, '已离线' if offline else flag, 14,
                       RED if offline or p['down'] else GRAY if can_act else MINT, True, 'r')
            self.hp(x + 11, y + 39, w - 105, p, True)
            if offline and not mine and self.seat == self.room['host'] and can_act:
                self.button('auto', x + w - 85, y + 34, 76, 28, '代打一步', i, True, size=15)
            else:
                self.label(x + w - 12, y + 48,
                           f"格挡 {p['block']}" if self.phase == 'battle' else f"牌组 {p['deckCount']}",
                           15, BLUE if p['block'] else GRAY, True, 'r')

    def atlas(self):
        g, w, h = self.g, self.w - 350, self.h - TOP - 45
        # The actual chapter graph supplies all geometry. No decorative map artwork.
        tint = ('#172d30', '#172734', '#31242a')[g['chapter']-1]
        self.box(0, TOP, w, h, tint, r=0)
        for c in range(20, int(w), 37):
            for y in range(20, int(h), 37):
                self.circle(c, y+TOP, 1, '#d4c5882c')
        pts = map_points(tuple((n['x'], n['y']) for n in self.nodes), w, h)
        paths = {}
        for edge in g['edges']:
            a, b = edge['from'], edge['to']
            x, y = pts[a]
            u, v = pts[b]
            shut = edge['blocked']
            dest = b if a == g['current'] else a if b == g['current'] else None
            opened = not shut and dest in g['moves'] and (not edge['directed'] or a == g['current'])
            if opened:
                paths[dest] = ROAD.get(edge['kind'], '')
            color = GOLD if opened else '#a54e47' if shut else BLUE if edge['kind'] != 'road' else '#d5c7a9'
            self.line([(x, y), (u, v)], '#0c1022d0', 7 if opened else 5)
            self.line([(x, y), (u, v)], color, 4 if opened else 2)
            if edge['directed']:
                d = max(.01, hypot(u - x, v - y))
                dx, dy = (u - x) / d, (v - y) / d
                m, n = (x + u) / 2, (y + v) / 2
                self.poly([(m + dx * 9, n + dy * 9), (m - 7 * dx + 6 * dy, n - 7 * dy - 6 * dx),
                           (m - 7 * dx - 6 * dy, n - 7 * dy + 6 * dx)], color)
        for n, (x, y) in zip(self.nodes, pts):
            i = n['id']
            here, opened = i == g['current'], i in g['moves']
            mark = ('here' if here else 'blocked' if n['blocked'] else
                    'visited' if n['visited'] else n['kind'])
            tint = dict(blocked=RED, event=BLUE, elite=RED, boss=GOLD, visited=MINT).get(mark, TEXT)
            hot = self.hit(('pin' if opened else 'node', i), x - 24, y - 24, 48, 48,
                           n['name'] + ' · ' + KIND[n['kind']] + ('  |  单击投票' if opened else ''))
            hot = hot or self.hover == ('move', i)
            radius = 21 if here or opened else 16
            if opened or here or hot:
                self.circle(x, y, radius + 5, '#081422d8', MINT if here else GOLD, 2)
            self.circle(x, y, radius, MINT if here else GOLD if opened else '#341c24' if n['blocked'] else INK,
                        TEXT if hot else GOLD if opened else tint, 2)
            self.icon(mark, x, y, INK if opened or here else tint, 1.2 if opened or here else 1)
            if opened:
                self.circle(x - 18, y - 17, 11, INK, GOLD)
                self.label(x - 18, y - 18, chr(65 + g['moves'].index(i)), 14, GOLD, True, 'm')
            if i in g['votes']:
                self.circle(x + 18, y - 17, 11, INK, GOLD)
                self.label(x + 18, y - 18, g['votes'].count(i), 14, GOLD, True, 'm')
        legend = [('here', '所在', MINT), ('combat', '守军', TEXT), ('event', '事件', BLUE),
                  ('elite', '精英', RED), ('boss', '首领', GOLD), ('visited', '到过', MINT),
                  ('blocked', '封锁', RED)]
        for i, (kind, title, tint) in enumerate(legend):
            x = (i + .5) * w / len(legend)
            self.icon(kind, x - 24, self.h - 23, tint, .9)
            self.label(x - 3, self.h - 24, title, 16, GRAY)
        self.route_panel(w, paths)

    def route_panel(self, left, paths):
        g = self.g
        x = left + 20
        self.box(left, TOP, 350, self.h - TOP, '#101f30', r=0)
        self.label(x, TOP + 28, '队伍位置', 16, GRAY)
        self.label(x + 311, TOP + 28, f"共享行动力  {g['ap']}", 17,
                   GOLD if g['ap'] > 0 else RED, True, 'r')
        self.label(x, TOP + 70, self.here['name'], 26, TEXT, True, width=310)
        self.line([(x, TOP + 100), (x + 310, TOP + 100)])
        votes = g['votes']
        voted = sum(v >= 0 for v in votes)
        self.label(x, TOP + 126, '互动与投票' if g['moves'] and g['interactions'] else
                   '投票选路' if g['moves'] else '当前地点', 18, GOLD, True)
        if g['moves']:
            self.label(x + 310, TOP + 126, f'{voted} / {len(votes)} 人已投票', 16, GRAY, False, 'r')
        options = [('interact', f['id'], f['name']) for f in g['interactions']]
        options.extend(('move', i, self.nodes[i]['name']) for i in g['moves'])
        slots = max(1, int((self.h - TOP - 275) / 43))
        self.pages = max(1, (len(options) + slots - 1) // slots)
        page = min(self.view.page, self.pages - 1)
        shown = options[page * slots:(page + 1) * slots]
        dy = min(68, (self.h - TOP - 266) / max(1, len(shown)))
        for row, (op, i, title) in enumerate(shown):
            y, h = TOP + 152 + row * dy, dy - 7
            special = op == 'interact'
            selected = not special and i == votes[self.seat]
            hot = self.hit((op, i), x, y, 310, h, title + (' · 已投票' if selected else ''))
            hot = hot or (not special and self.hover == ('pin', i))
            self.box(x, y, 310, h, '#2a3847' if hot else '#413425' if special else
                     '#143a3c' if selected else '#192f43', GOLD if hot or special else MINT if selected else LINE)
            if special:
                self.icon('combat' if i < 0 else 'event', x + 23, y + h / 2, GOLD)
            else:
                self.circle(x + 23, y + h / 2, 12, INK, MINT if selected else GOLD)
                self.label(x + 23, y + h / 2 - 1, chr(65 + g['moves'].index(i)), 15,
                           MINT if selected else GOLD, True, 'm')
            names = [] if special else [j for j, v in enumerate(votes) if v == i]
            label = title + (' · ' + paths[i] if not special and paths.get(i) else '')
            self.label(x + 46, y + h / 2 - 1, label, 17, MINT if selected else TEXT, True,
                       width=250 - 27 * len(names))
            for k, j in enumerate(reversed(names)):
                self.label(x + 299 - 27 * k, y + h / 2 - 1, f'P{j + 1}', 15, TINT[j], True, 'r')
        if self.pages > 1:
            self.pager(left + 175, self.h - 96, page)
        msg = ('全员投票后按多数票出发。平票时，席位靠前的投票优先。' if g['moves']
               else '点击互动，全队一起进入战斗或事件。')
        if g['ap'] <= 0:
            msg = '行动力已耗尽，继续行进会触发追击。'
        self.line([(x, self.h - 72), (x + 310, self.h - 72)])
        self.label(x, self.h - 38, msg, 16, RED if g['ap'] <= 0 else GRAY, width=309, count=3)

    def pager(self, cx, y, page):
        self.button('prev', cx - 145, y - 15, 90, 32, '上一页', active=page > 0, size=15)
        self.label(cx, y, f'{page + 1} / {self.pages}', 16, TEXT, True, 'm')
        self.button('next', cx + 55, y - 15, 90, 32, '下一页', active=page + 1 < self.pages, size=15)


    def backdrop(self):
        self.box(0, TOP, self.w, self.h - TOP, '#051322ae', r=0)

    def choices(self):
        self.backdrop()
        g, cx = self.g, self.w / 2
        waiting = self.me['ready'] or not g['choices']
        loot = g['loot']
        gains = [loot['relic'], loot['potion']]
        if loot['gold']:
            gains.append(f"金币 +{loot['gold']}")
        if loot['healed']:
            gains.append(f"生命 +{loot['healed']}")
        gain = '    '.join(x for x in gains if x)
        self.box(cx - 530, TOP + 23, 1060, self.h - TOP - 46, '#091728f1', '#957851', 14)
        self.label(cx, TOP + 67, '等待队友' if waiting else g['screen'], 29, GOLD, True, 'm')
        self.label(cx, TOP + 100, f"个人选择  ·  P{self.seat + 1}    {self.name(self.seat)}    {gain}",
                   17, MINT, True, 'm', 980)
        if waiting:
            self.label(cx, TOP + 164, g['last'], 18, TEXT, False, 'm', 940, 3)
            self.label(cx, TOP + 245, '全队确认后继续前进', 22, TEXT, True, 'm')
            self.standings(TOP + 326)
            return
        desc = g['story'] or ('选择一张牌加入牌组，或跳过本次选牌。' if gain else g['last'])
        self.label(cx, TOP + 154, desc, 17, TEXT, False, 'm', 954, 3)
        entries = g['choices']
        self.pages = max(1, (len(entries) + 5) // 6)
        page = min(self.view.page, self.pages - 1)
        shown = entries[page * 6:page * 6 + 6]
        cols = 2 if len(shown) > 3 else 1
        rows = (len(shown) + cols - 1) // cols
        width = 490 if cols > 1 else 850
        height = min(116, (self.h - TOP - 267) / max(1, rows))
        for j, item in enumerate(shown):
            x = cx - width * cols / 2 + j % cols * width + 6
            y = TOP + 202 + j // cols * height
            self.option('choice', item, x, y, width - 12, height - 9)
        if self.pages > 1:
            self.pager(cx, self.h - 51, page)

    def option(self, op, item, x, y, width, height):
        active = item.get('enabled', True)
        tip = item['name'] + '\n' + item['text']
        hot = self.hit((op, item['id']), x, y, width, height, tip) if op else False
        self.box(x, y, width, height, '#254154' if hot else '#172c40' if active else '#182230',
                 GOLD if hot and active else LINE)
        art = art_index(item['name'])
        if art is not None:
            self.sprite('cards', x + 12, y + (height - 61) / 2, 86, 61, art)
            x += 96
            width -= 96
        self.label(x + 14, y + 20, item['name'], 18, GOLD if active else GRAY,
                   True, width=width - 32)
        self.label(x + 14, y + height / 2 + 14, item['text'], 16, TEXT if active else GRAY,
                   width=width - 30, count=2)
        if not active:
            self.box(x + width - 12, y + 12, 4, height - 24, '#985342')

    def standings(self, y):
        players = self.g['players']
        for p in players:
            i = p['id']
            x = self.w / 2 + (i - (len(players) - 1) / 2) * 240
            self.box(x - 111, y - 55, 222, 110, '#122437', TINT[i])
            self.label(x, y - 19, f'P{i + 1}   {self.name(i)}', 17, TINT[i], True, 'm', 200)
            result = f"金币 {p['gold']}    牌组 {p['deckCount']}"
            if self.phase == 'choice':
                result = '已确认' if p['ready'] else '选择中'
            self.label(x, y + 18, result, 17, TEXT, False, 'm')

    def result(self):
        self.backdrop()
        cx = self.w / 2
        y = (self.h + TOP) / 2
        won = self.phase == 'won'
        self.box(cx - 530, y - 219, 1060, 438, '#091728f1', GOLD if won else RED, 14)
        self.label(cx, y - 144, '远 征 胜 利' if won else '旅 途 终 止', 42, GOLD if won else RED, True, 'm')
        self.label(cx, y - 78, self.g['last'], 18, TEXT, False, 'm', 960)
        self.standings(y + 24)
        self.button('finish', cx - 120, y + 117, 240, 58, '离开房间', primary=True, size=20)

    def modal(self):
        g, mode, index = self.g, self.view.modal[0], self.view.modal[1]
        self.box(0, 0, self.w, self.h, '#030b17bf', r=0)
        self.boxes.clear()
        self.tips.clear()
        cx, top = self.w / 2, (self.h - 580) / 2
        self.box(cx - 480, top, 960, 580, '#0d1c2c', '#92764f', 12)
        self.button('close', cx + 360, top + 18, 96, 38, '关 闭')
        heading = dict(bag='牌组与遗物', draw='抽牌堆 · 随机展示顺序', discard='弃牌堆',
                       potions='药水', potion='选择药水目标', log='旅途记录', member='队员信息', node='地点信息')
        self.label(cx - 448, top + 37, heading[mode], 23, GOLD, True)
        self.line([(cx - 448, top + 73), (cx + 448, top + 73)])
        if mode == 'log':
            self.label(cx + 340, top + 37, f"地图种子  {g['seed']}", 16, GRAY, False, 'r')
            for j, row in enumerate(g['logs']):
                self.label(cx - 441, top + 103 + j * 38, row, 17, TEXT, width=882)
            return
        if mode == 'node':
            n = self.nodes[index]
            self.label(cx, top + 236, n['name'], 32, TEXT, True, 'm')
            note = '队伍所在' if n['id'] == g['current'] else '已封锁' if n['blocked'] else (
                '曾经到访' if n['visited'] else '尚未到访')
            self.label(cx, top + 307, KIND[n['kind']] + '  ·  ' + note, 21, GOLD, True, 'm')
            return
        if mode == 'member':
            p = g['players'][index]
            self.sprite('player', cx - 70, top + 110, 140, 158, index)
            self.label(cx, top + 300, f'P{index+1}   {self.name(index)}', 26, TINT[index], True, 'm')
            self.hp(cx - 114, top + 337, 228, p, True)
            stats = f"格挡 {p['block']}     能量 {p['energy']}     金币 {p['gold']}     牌组 {p['deckCount']} 张"
            self.label(cx, top + 395, stats, 20, TEXT, True, 'm')
            self.label(cx, top + 452, p['status'], 18, GRAY, False, 'm', 840, 3)
            return
        entries = (g['relics'] + g['potions'] + g['deck']) if mode == 'bag' else g[mode]
        op = 'potion' if mode == 'potions' and not (self.me['down'] or self.me['ended']) else ''
        self.pages = max(1, (len(entries) + 7) // 8)
        page = min(self.view.modal_page, self.pages - 1)
        if not entries:
            self.label(cx, top + 260, '暂无卡牌', 22, GRAY, False, 'm')
        if mode == 'potions':
            self.label(cx, top + 37, '点击药水选择目标' if op else '本回合已结束', 17, GRAY, False, 'm')
        for j, item in enumerate(entries[page * 8:(page + 1) * 8]):
            x, y = cx - 450 + j % 2 * 455, top + 90 + j // 2 * 108
            if 'cost' in item:
                item = dict(item, name=item['name'] + '   ' + cost(item) + ' 费')
            self.option(op, item, x, y, 445, 99)
        if self.pages > 1:
            self.pager(cx, top + 546, page)
