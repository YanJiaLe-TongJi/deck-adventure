"""Small framebuffer and sprite helpers for the native LAN table."""
from functools import lru_cache
import os
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

INK = '#0a1625'
LINE = '#384e64'
TEXT = '#f3f1e9'
GRAY = '#a3b8cb'
GOLD = '#f9cd7c'
MINT = '#7de3c6'
RED = '#ff9884'
BLUE = '#88d5ff'
TINT = (GOLD, BLUE, '#ffb4b7', '#d0b1ff')
CARDS = ('打击 防御 痛击 愤怒 剑柄打击 耸肩无视 双重打击 铁斩波 闪电霹雳 上勾拳 燃烧 血墙 '
         '放血 重锤 火焰屏障 突破 战斗专注 旋风斩 恶魔形态 受伤 贪婪 岿然不动 祭品 恶魔之焰 '
         '妙计 亮剑 战略大师 潦草急就 拼命逃脱 瓦解 究极打击 究极防御 杀灭 压扁 腐朽 凡庸 '
         '霉运 羽化 开悟 进阶之灾').split()


def art_index(name):
    return next((i for i, n in enumerate(CARDS)
                 if name == n or name.startswith((n + '+', n + ' '))), None)


@lru_cache(maxsize=64)
def font(size, bold):
    base = Path(os.environ.get('WINDIR', 'C:/Windows')) / 'Fonts'
    fonts = ['msyhbd.ttc' if bold else 'msyh.ttc', 'simhei.ttf', 'NotoSansCJK-Regular.ttc',
             'Deng.ttf', 'simsun.ttc', 'arial.ttf', 'DejaVuSans.ttf']
    for name in fonts:
        try:
            source = base / name
            return ImageFont.truetype(str(source) if source.exists() else name, size,
                                      layout_engine=ImageFont.Layout.BASIC)
        except OSError:
            continue
    return ImageFont.load_default(size=size)


@lru_cache(maxsize=4096)
def _width(ch, size, bold):
    return font(size, bold).getlength(ch)


def lines(text, limit, size, bold, count):
    result = ['']
    used = 0
    for c in str(text):
        width = _width(c, size, bold)
        if c == '\n' or used + width > limit:
            if len(result) >= count:
                result[-1] = result[-1][:-1] + '…'
                break
            result.append('')
            used = 0
            if c == '\n':
                continue
        result[-1] += c
        used += width
    return result


class Art:
    def __init__(self, directory):
        self.directory = Path(directory)
        self.sources = {}
        # Keep this cache within the view lifetime, especially after leaving a room.
        self.scaled = lru_cache(maxsize=72)(self._scaled)

    def _scaled(self, name, width, height, tile):
        if name not in self.sources:
            with Image.open(self.directory / (name + '.png')) as source:
                self.sources[name] = source.convert('RGBA' if name in ('cards', 'goblin', 'player') else 'RGB')
        source = self.sources[name]
        if name == 'cards':
            w, h = source.width // 8, source.height // 5
            x, y = tile % 8 * w, tile // 8 * h
            source = source.crop((x, y, x + w, y + h))
        elif name in ('player', 'goblin'):
            # Distinguish party members and enemy groups in the pixel-art sprites.
            if tile:
                r, g, b, a = source.split()
                source = Image.merge('RGBA', ((b, r, r, a), (r, b, g, a), (g, b, r, a))[tile - 1])
            return source.resize((width, height), Image.Resampling.NEAREST)
        return source.resize((width, height), Image.Resampling.BILINEAR)


class Frame:
    def __init__(self, width, height, art, hover):
        self.image = Image.new('RGB', (width, height), INK)
        self.draw = ImageDraw.Draw(self.image, 'RGBA')
        self.scale = min(width / 1200, height / 700)
        self.w, self.h = width / self.scale, height / self.scale
        self.art = art
        self.hover = hover
        self.boxes = {}
        self.tips = {}

    def px(self, value):
        return round(value * self.scale)

    def bounds(self, x, y, w, h):
        return self.px(x), self.px(y), self.px(x + w), self.px(y + h)

    def box(self, x, y, w, h, fill, edge=None, r=6, weight=1):
        self.draw.rounded_rectangle(self.bounds(x, y, w, h), radius=self.px(r), fill=fill,
                                    outline=edge, width=max(1, self.px(weight)))

    def circle(self, x, y, r, fill, edge=None, weight=1):
        self.draw.ellipse(self.bounds(x - r, y - r, r * 2, r * 2), fill, edge,
                          width=max(1, self.px(weight)))

    def line(self, points, color=LINE, weight=1):
        self.draw.line([(self.px(x), self.px(y)) for x, y in points],
                       fill=color, width=max(1, self.px(weight)), joint='curve')

    def poly(self, points, color):
        self.draw.polygon([(self.px(x), self.px(y)) for x, y in points], color)

    def label(self, x, y, text, size=17, color=TEXT, bold=False, align='l',
              width=None, count=1, shadow=False):
        px = max(9, self.px(size))
        rows = lines(text, self.px(width), px, bold, count) if width else [str(text)]
        gap = round(px * 1.35)
        for i, row in enumerate(rows):
            self.draw.text((self.px(x), round(self.px(y) + (i - (len(rows) - 1) / 2) * gap)),
                           row, fill=color, font=font(px, bold), anchor=align + 'm',
                           stroke_width=int(shadow), stroke_fill=INK)

    def sprite(self, key, x, y, w, h, tile=0):
        left, top, right, bottom = self.bounds(x, y, w, h)
        pic = self.art.scaled(key, max(1, right - left), max(1, bottom - top), tile)
        self.image.paste(pic, (left, top), pic if pic.mode == 'RGBA' else None)

    def hit(self, key, x, y, w, h, tip=''):
        self.boxes[key] = self.bounds(x, y, w, h)
        if tip:
            self.tips[key] = tip
        return self.hover == key

    def button(self, op, x, y, w, h, title, index=-1, primary=False, active=True,
               tip='', size=17, accent=GOLD):
        hot = active and self.hit((op, index), x, y, w, h, tip)
        fill, edge, color = '#122639', LINE, TEXT
        if not active:
            fill, edge, color = '#122031', '#2a3c50', '#71879a'
        elif primary:
            fill, edge, color = '#ffdf9e' if hot else accent, '#fff1c1', INK
        elif hot:
            fill, edge, color = '#223e52', accent, accent
        self.box(x, y, w, h, fill, edge, r=6)
        self.label(x + w / 2, y + h / 2 - 1, title, size, color, True, 'm', w - 8)

    def hp(self, x, y, width, stats, party=False):
        val, total = stats['hp'], stats['max_hp']
        self.box(x, y, width, 19, '#230e1b', '#82464c', 5)
        fill = (width - 4) * max(0, min(val / max(1, total), 1))
        if fill > 0:
            self.box(x + 2, y + 2, fill, 15, '#b53d48' if party else '#ae4337', r=3)
            self.line([(x + 3, y + 3), (x + fill, y + 3)], '#e98369')
        self.label(x + width / 2, y + 9, f'{val} / {total}', 14, TEXT, True, 'm', shadow=True)

    def icon(self, kind, x, y, color, scale=1.0):
        def path(*points, width=2):
            self.line([(x + a * scale, y + b * scale) for a, b in points], color, width)
        if kind in ('combat', 'elite'):
            for s in (1, -1):
                path((-8*s, 8), (8*s, -8), (6*s, -4))
                path((-7*s, 1), (-1*s, 7))
            if kind == 'elite':
                path((-6, -10), (0, -13), (6, -10))
        elif kind == 'blocked':
            path((-6, -6), (6, 6))
            path((-6, 6), (6, -6))
        elif kind == 'boss':
            path((-8, 6), (-10, -6), (-4, -1), (0, -9), (4, -1), (10, -6), (8, 6), (-8, 6))
        elif kind in ('here', 'start'):
            path((-5, 9), (-5, -9), (7, -6), (-5, -1))
        elif kind == 'visited':
            path((-8, 0), (-2, 6), (8, -6))
        elif kind == 'event':
            self.label(x, y, '?', 20 * scale, color, True, 'm')
        else:
            path((0, -11), (3, -3), (9, 0), (3, 3), (0, 11), (-3, 3),
                 (-9, 0), (-3, -3), (0, -11))
