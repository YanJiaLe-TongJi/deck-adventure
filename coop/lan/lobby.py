"""Room controls. Draw the frames and typography in code, no illustration files."""
from functools import lru_cache
import math
import os
from pathlib import Path
import random
import tkinter as tk
from PIL import Image, ImageDraw, ImageFont, ImageOps, ImageTk

CHAPTERS = ("第一章    河谷镇", "第二章    雪岭冰关", "第三章    矮人熔炉")
GOLD = "#edc78b"
BONE = "#fff1cf"
DIM = "#adbfbe"
MINT = "#85ddcd"
INK = "#091518"
FIELD = "#0d2025"
BRASS = "#8d7247"
SCALE = 2
W, H = 1160, 680


@lru_cache(maxsize=100)
def face(size, role):
    root = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts"
    options = {"title": ["STZHONGS.TTF", "simkai.ttf", "simsun.ttc"],
               "number": ["georgiab.ttf", "consolab.ttf"],
               "label": ["msyhbd.ttc"], "body": ["msyh.ttc"]}
    for name in options[role] + ["msyh.ttc", "simsun.ttc", "arial.ttf"]:
        try:
            return ImageFont.truetype(str(root / name), size * SCALE, layout_engine=ImageFont.Layout.BASIC)
        except OSError:
            pass
    return ImageFont.load_default(size * SCALE)


def pt(x, y):
    return round(x*SCALE), round(y*SCALE)


def line(d, points, color, weight=1):
    d.line([pt(*p) for p in points], fill=color, width=max(1, round(weight*SCALE)), joint="curve")


def poly(d, points, fill, edge=None, stroke=1):
    d.polygon([pt(*p) for p in points], fill=fill)
    if edge:
        line(d, points + [points[0]], edge, stroke)


def box(d, x, y, w, h, clip, fill, edge=None, weight=1):
    c = clip
    poly(d, [(x+c, y), (x+w-c, y), (x+w, y+c), (x+w, y+h-c),
             (x+w-c, y+h), (x+c, y+h), (x, y+h-c), (x, y+c)], fill, edge, weight)


def gem(d, x, y, r, color=GOLD, fill=None):
    poly(d, [(x-r, y), (x, y-r), (x+r, y), (x, y+r)], fill, color, 1.25)


def star(d, x, y, r, color):
    poly(d, [(x-r*.73, y), (x-r*.21, y-r*.20), (x, y-r), (x+r*.21, y-r*.20),
             (x+r*.73, y), (x+r*.21, y+r*.20), (x, y+r), (x-r*.21, y+r*.20)], color)


def letters(d, x, y, msg, size, color, role="body", align="l", shadow=False):
    opts = dict(font=face(size, role), anchor=align+"m")
    if shadow:
        d.text(pt(x+1, y+2), msg, fill="#090b0c", stroke_width=1, **opts)
    d.text(pt(x, y), msg, fill=color, **opts)


def medallion(d, x, y, r):
    for radius, border, fill in [(r+4, "#62523d", INK), (r, GOLD, "#173b3e"), (r-5, BRASS, INK)]:
        d.ellipse([pt(x-radius, y-radius), pt(x+radius, y+radius)], fill, border, 2)
    for i in range(8):
        a = (i+0.5)*math.pi/4
        gem(d, x+math.cos(a)*(r-2), y+math.sin(a)*(r-2), 1, GOLD)
    star(d, x, y, r*.87, GOLD)
    gem(d, x, y, r*.39, BONE, "#267770")
    gem(d, x, y, r*.17, MINT, MINT)


@lru_cache(maxsize=1)
def backdrop():
    fog = Image.radial_gradient("L").resize(pt(W, H))
    base = ImageOps.colorize(fog, "#254447", "#050c11", mid="#10252c", midpoint=142)
    d = ImageDraw.Draw(base, "RGBA")
    rng = random.Random(101)
    for _ in range(290):
        x, y = rng.randint(0, W), rng.randint(0, H)
        d.ellipse([pt(x, y), pt(x+1, y+1)], (255, 218, 151, rng.randint(12, 80)))
    # Brass rules and corner knotwork around the room selector.
    box(d, 23, 19, W-46, H-38, 21, None, "#665638", 1)
    box(d, 28, 24, W-56, H-48, 19, None, "#3c4744", .5)
    for sx, sy in ((1,1), (-1,1), (1,-1), (-1,-1)):
        x0, y0 = (23 if sx == 1 else W-23), (19 if sy == 1 else H-19)
        def rule(points, color=BRASS, weight=1):
            line(d, [(x0+sx*x, y0+sy*y) for x, y in points], color, weight)
        rule([(0,89),(0,21),(21,0),(89,0)], GOLD, 1.5)
        rule([(0,53),(13,40),(13,13),(40,13),(53,0)], BRASS, 1.5)
        rule([(5,45),(30,20),(19,20),(19,30),(45,5)], GOLD)
        gem(d, x0+sx*9, y0+sy*9, 6, GOLD, "#20615d")
    for x in (W/2-265, W/2+265):
        line(d, [(x-127,86),(x+127,86)], BRASS)
        for dx in (-128, 128):
            gem(d, x+dx, 86, 3, GOLD)
    # Title and panel are deliberately independent of the game artwork.
    box(d, 114, 156, 932, 438, 24, "#091215", "#04090b", 4)
    box(d, 114, 151, 932, 438, 24, "#11282e", BRASS, 1.5)
    box(d, 120, 157, 920, 426, 21, None, "#5a5542", 1)
    box(d, 126, 163, 908, 414, 18, "#102228")
    poly(d, [(144,163),(500,163),(500,577),(144,577),(126,559),(126,181)], "#152f34")
    for x in (138, 1022):
        for y in (175, 565):
            gem(d, x, y, 5, BRASS, INK)
            gem(d, x, y, 2, GOLD, GOLD)
    line(d, [(500,168),(500,572)], BRASS)
    for y in (188,552):
        gem(d, 500, y, 7, GOLD, "#163b41")
        gem(d, 500, y, 3, MINT, MINT)
    for sign in (-1, 1):
        a, b = W/2+sign*17, W/2+sign*133
        line(d, [(a,151),(b,151)], GOLD)
        line(d, [(a,589),(b,589)], GOLD)
        gem(d, b,151,3,GOLD)
        gem(d, b,589,3,GOLD)
    for y in (151, 589):
        gem(d, W/2, y, 12, GOLD, "#143337")
        star(d, W/2, y, 8, MINT)
    return base


class Lobby(tk.Canvas):
    def __init__(self, parent, app):
        super().__init__(parent, bg="#070e12", highlightthickness=0, bd=0)
        self.app = app
        self.controls = {}
        self.fields = {}
        self.visible_fields = set()
        self.hover = self.focused = self.pressed = None
        self.scale_factor = 1
        self.pending = None
        self.item = self.create_image(0, 0, anchor="center")
        self.bind("<Configure>", lambda e: self.redraw())
        self.bind("<Motion>", self.motion)
        self.bind("<Leave>", lambda e: self.highlight(None))
        self.bind("<ButtonPress-1>", self.press)
        self.bind("<ButtonRelease-1>", self.release)

    def redraw(self):
        if self.pending is None:
            self.pending = self.after_idle(self.paint)

    def _loc(self, x, y):
        return (round((x-W/2)*self.scale_factor)+self.winfo_width()//2,
                round((y-H/2)*self.scale_factor)+self.winfo_height()//2)

    def _hit(self, e):
        for name, ((x,y,w,h), _) in self.controls.items():
            a,b = self._loc(x,y)
            c,d = self._loc(x+w,y+h)
            if a <= e.x <= c and b <= e.y <= d:
                return name
        return None

    def motion(self, e):
        self.highlight(self._hit(e))

    def highlight(self, name):
        if name != self.hover:
            self.hover = name
            self.configure(cursor="hand2" if name else "")
            self.redraw()

    def press(self, e):
        self.focus_set()
        self.pressed = self._hit(e)
        self.redraw()

    def release(self, e):
        key = self._hit(e)
        do = self.pressed and self.pressed == key
        self.pressed = None
        if do:
            self.invoke(key)
        self.redraw()

    def invoke(self, key):
        if key in self.controls:
            self.controls[key][1]()

    def register(self, key, x, y, w, h, func):
        self.controls[key] = ((x, y, w, h), func)
        return self.hover == key

    def popup(self, x, y, var, values):
        menu = tk.Menu(self, tearoff=False, bg=FIELD, fg=BONE, bd=1,
                       activebackground="#27585a", activeforeground=BONE, font=("Microsoft YaHei UI", -17))
        def choose(value):
            var.set(value)
            self.redraw()
        for item in values:
            menu.add_command(label="   "+item+"    ", command=lambda v=item: choose(v))
        a,b = self._loc(x,y)
        try:
            menu.tk_popup(self.winfo_rootx()+a,self.winfo_rooty()+b)
        finally:
            menu.grab_release()
            menu.destroy()

    def text(self, x, y, msg, size=16, color=BONE, role="body", align="l", shadow=False):
        letters(self.d,x,y,msg,size,color,role,align,shadow)

    def field(self, key, x, y, w, var, choices=()):
        d = self.d
        hot = self.focused == key or self.hover == key
        box(d, x, y, w, 45, 6, "#071214", GOLD if hot else "#7b7256", 1.5 if hot else 1)
        box(d, x+3, y+3, w-6, 39, 4, FIELD)
        if choices:
            self.register(key, x, y, w, 45, lambda: self.popup(x,y+46,var,choices))
            s = var.get()
            while len(s) > 2 and face(17,"label").getlength(s) > (w-58)*SCALE:
                s = s[:-2]+"…"
            self.text(x+15,y+21,s,17,BONE,"label")
            poly(d, [(x+w-31,y+19),(x+w-17,y+19),(x+w-24,y+27)], GOLD)
        else:
            self.visible_fields.add(key)
            def focus(value):
                self.focused = value
                self.redraw()
            if key not in self.fields:
                e = self.fields[key] = tk.Entry(self, bg=FIELD, fg=BONE, relief="flat", bd=0, insertbackground=GOLD,
                                              textvariable=var, selectforeground=BONE, selectbackground="#325e60")
                e.bind("<FocusIn>",lambda e: focus(key))
                e.bind("<FocusOut>",lambda e: focus(None))
            e = self.fields[key]
            s = self.scale_factor
            e.configure(font=("Microsoft YaHei UI", -round(s*18)))
            a,b = self._loc(x+15,y+6)
            e.place(x=a, y=b, width=round((w-30)*s), height=round(33*s))

    def action(self, key, x, y, w, msg, command, active=True):
        d = self.d
        hot = active and self.register(key,x,y,w,58,command)
        y += 2 if self.pressed == key else 0
        box(d,x,y+4,w,57,13,"#050a0e")
        rim, edge = (("#fff2bd", "#c28f52") if hot else (GOLD, "#8c633a")) if active else ("#657471","#485858")
        box(d,x,y,w,57,13,"#37291e" if active else "#203137",rim,1.6)
        box(d,x+4,y+4,w-8,49,10,("#b75436" if hot else "#923e2b") if active else "#283e41",edge,1)
        line(d,[(x+8,y+17),(x+17,y+8),(x+w-17,y+8),(x+w-8,y+17)],"#e18953" if active else "#475555",1)
        line(d,[(x+8,y+40),(x+17,y+49),(x+w-17,y+49),(x+w-8,y+40)],"#5c291f" if active else "#263333",2)
        for dx in (27,w-27):
            gem(d,x+dx,y+28,6,rim)
            gem(d,x+dx,y+28,2,rim,rim)
        self.text(x+w/2,y+27,msg,24 if active else 20,BONE if active else DIM,"title","m",True)

    def minor(self,key,x,y,w,h,msg,command):
        hot = self.register(key,x,y,w,h,command)
        box(self.d,x,y,w,h,6,"#265152" if hot else "#1d3a3f",GOLD if hot else BRASS,1)
        self.text(x+w/2,y+h/2-1,msg,16,BONE if hot else GOLD,"label","m")

    def tab(self, y, name, text, sub):
        app, d = self.app, self.d
        active = app.tab == name
        hot = self.register(name,145,y,357,88,lambda: app.home(name))
        border = GOLD if active else "#65877d" if hot else "#335056"
        pts = [(148,y+12),(161,y),(467,y),(500,y+44),(467,y+88),(161,y+88),(148,y+76)]
        poly(d,pts,("#285657" if hot else "#204749") if active else ("#1a373c" if hot else "#12272d"),border,1.5)
        if active:
            line(d,[(160,y+80),(154,y+74),(154,y+14),(164,y+6),(464,y+6),(493,y+44),(464,y+82),(164,y+82)],"#6a8267")
            gem(d,500,y+44,10,GOLD,INK)
            star(d,500,y+44,6,MINT)
        x, cy = 198, y+44
        ink = BONE if active or hot else "#98aca7"
        gem(d,x,cy,25,border,"#0e2023")
        gem(d,x,cy,21,"#4e6e63")
        if name == "host":
            # Three-point crown.
            poly(d,[(x-12,cy-6),(x-5,cy),(x,cy-9),(x+5,cy),(x+12,cy-6),(x+9,cy+6),(x-9,cy+6)],ink)
            line(d,[(x-9,cy+9),(x+9,cy+9)],ink,2)
        else:
            line(d,[(x-11,cy),(x+5,cy)],ink,2.6)
            line(d,[(x-2,cy-7),(x+5,cy),(x-2,cy+7)],ink,2.6)
            line(d,[(x+2,cy-10),(x+9,cy-10),(x+9,cy+10),(x+2,cy+10)],ink,2)
        self.text(242,y+29,text,24,ink,"title",shadow=True)
        self.text(242,y+61,sub,15,DIM)


    def paint(self):
        self.pending = None
        w, h = self.winfo_width(), self.winfo_height()
        if w < 64 or h < 64:
            return
        self.scale_factor = s = min(w/W, h/H)
        im = backdrop().copy()
        self.d = ImageDraw.Draw(im, "RGBA")
        self.controls.clear()
        self.visible_fields.clear()
        app = self.app
        seated = bool(app.link and app.state)
        self.text(W/2,82,"队 伍 大 厅" if seated else "联 机 远 征",48,BONE,"title","m",True)
        for x in (W/2-174,W/2+174):
            medallion(self.d,x,86,18)
        if seated:
            self.room()
        else:
            self.entry()
        for key, e in self.fields.items():
            if key not in self.visible_fields:
                e.place_forget()
        self.text(W/2,621, app.hint,15,app.hint_color,"body","m")
        self.photo = ImageTk.PhotoImage(im.resize((round(W*s),round(H*s)), Image.Resampling.LANCZOS),master=self)
        self.coords(self.item,w//2,h//2)
        self.itemconfigure(self.item, image=self.photo)

    def entry(self):
        app = self.app
        x, w = 551, 426
        hosting = app.tab == "host"
        self.text(184,224,"卡组构筑冒险",25,GOLD,"title")
        self.text(184,255,"局域网协作    /    2 – 4 人",16,DIM)
        self.tab(296,"host","创建房间","由这台电脑担任房主")
        self.tab(402,"join","加入房间","与同一局域网的队友会合")
        self.text(184,534,"F11  全屏       Esc  退出全屏",14,"#829c9c")
        self.text(x,201,"玩家昵称",17,GOLD,"label")
        self.field("nickname",x,221,w,app.name)
        if hosting:
            self.text(x,295,"局域网地址",17,GOLD,"label")
            self.minor("refresh",x+w-89,278,89,31,"刷新网卡",app.refresh)
            self.field("adapter",x,316,w,app.nic,[a.label for a in app.networks])
            self.text(x,394,"端口",17,GOLD,"label")
            self.field("port",x,414,144,app.port)
            def toggle():
                app.visible.set(not app.visible.get())
            hot = self.register("visible",x+168,413,256,48,toggle)
            p = x+188
            gem(self.d,p,436,12,BONE if hot else GOLD,INK)
            if app.visible.get():
                gem(self.d,p,436,7,"#4ca993",MINT)
            self.text(p+24,436,"允许队友查找房间",17,BONE if hot else DIM)
        else:
            self.text(x,295,"房主地址或完整邀请",17,GOLD,"label")
            self.minor("find",x+w-101,278,101,31,"查找中…" if app.searching else "查找房间",app.search)
            self.field("address",x,316,w,app.address)
            self.text(x,394,"六位房间码",17,GOLD,"label")
            self.text(x+w,394,"已粘贴完整邀请时留空",15,DIM,align="r")
            self.field("code",x,414,w,app.code)
        self.action("connect",x,495,w,("创建房间" if hosting else "连接房主")
                    if not app.link else "连接中…",app.connect,not app.link)

    def room(self):
        app, d = self.app, self.d
        snap, s = app.state, app.link.settings
        p = snap["players"]
        self.text(162,208,"同行队员",23,GOLD,"title")
        self.text(460,208,f"{len(p)} / 4",20,GOLD,"number","r")
        for i in range(4):
            y = 269 + 63*i
            line(d, [(163,y-31),(461,y-31)],"#3b5555")
            if i < len(p):
                online = p[i]["online"]
                nick = p[i]["name"]
                if len(nick)>8:
                    nick = nick[:7]+"…"
                mine = i == snap["seat"]
                gem(d,183,y,19,GOLD if i==0 else "#70a199",INK)
                self.text(183,y,str(i+1),17,GOLD if i==0 else MINT,"number","m")
                self.text(218,y-10,nick,17,BONE,"label")
                self.text(218,y+12,("房主" if i==0 else "队员")+("  ·  你" if mine else ""),14,
                          GOLD if i==0 else DIM)
                self.text(461,y,"在线" if online else "离线",15,MINT if online else "#f09875",align="r")
            else:
                gem(d,183,y,15,"#45615f")
                self.text(218,y,"等待队员加入",16,"#87a09e")
        self.minor("leave",163,507,298,44,"解散房间" if s.hosting else "离开房间",app.leave)
        x,w=551,426
        self.text(x,206,"房主地址",16,GOLD,"label")
        self.text(x,243,f"{s.address}:{app.link.peer.port}",22,BONE,"label")
        self.text(x,299,"房间码",16,GOLD,"label")
        self.text(x,340," ".join(snap["code"]),34,BONE,"label")
        self.minor("copy",x+w-123,315,123,48,"复制邀请",app.copy_invite)
        line(d,[(x,377),(x+w,377)],"#395253")
        if s.hosting:
            self.text(x,404,"起始章节",16,GOLD,"label")
            self.text(x+247,404,"种子",16,GOLD,"label")
            self.text(x+w,404,"留空随机",14,DIM,align="r")
            self.field("chapter",x,424,227,app.chapter,CHAPTERS)
            self.field("seed",x+247,424,w-247,app.seed)
            ready = len(p)>=2 and all(player["online"] for player in p)
            self.action("start",x,494,w,"开始冒险" if ready else "等待队友上线" if len(p)>1 else
                        "至少需要两名玩家",app.start,ready)
        else:
            self.text(x,420,"由房主选择章节和种子。",18,DIM)
            self.text(x,451,"开局后将自动进入队伍地图。",18,DIM)
            self.action("waiting",x,494,w,"等待房主开局",None,False)
