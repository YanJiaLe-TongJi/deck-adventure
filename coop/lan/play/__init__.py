"""Tk client for a private player view of the room's authoritative C++ game."""
import tkinter as tk

from PIL import ImageTk

from .graphics import Art, INK
from .table import Table

try:
    import winsound
except ImportError:
    winsound = None


class PlayView(tk.Frame):
    def __init__(self, parent, assets, send, leave):
        super().__init__(parent, bg=INK)
        self.art = Art(assets)
        self.send, self.leave = send, leave
        self.sound = winsound is not None
        self.snapshot = None
        self.hover = self.selected = self.modal = self.press = None
        self.page = self.modal_page = 0
        self.hitboxes = {}
        self.tips = {}
        self.pages = 1
        self.canvas = tk.Canvas(self, bg=INK, highlightthickness=0, bd=0, takefocus=True)
        self.canvas.pack(fill='both', expand=True)
        self.scene = self.canvas.create_image(0, 0, anchor='nw')
        self.pending = self.tip_timer = None
        self.canvas.bind('<Configure>', self._resize)
        self.canvas.bind('<Motion>', self._motion)
        self.canvas.bind('<Leave>', lambda e: self._hover(None))
        self.canvas.bind('<ButtonPress-1>', self._down)
        self.canvas.bind('<ButtonRelease-1>', self._up)
        self.canvas.bind('<Button-3>', lambda e: self.cancel())
        self.canvas.bind('<MouseWheel>', lambda e: self.invoke('prev' if e.delta > 0 else 'next'))
        self.canvas.bind('<KeyPress>', self._key)
        self.canvas.bind('<FocusOut>', lambda e: self._stop_drag())
        self.canvas.focus_set()

    def destroy(self):
        self._hide_tip()
        if self.pending is not None:
            self.after_cancel(self.pending)
            self.pending = None
        self.art.scaled.cache_clear()
        self.art.sources.clear()
        super().destroy()

    def update_state(self, snapshot):
        if snapshot == self.snapshot:
            return
        old = self.snapshot and self.snapshot['game']
        game = snapshot['game']
        self.snapshot = snapshot
        # Another player's vote or attack changes the room revision but not
        # this seat's ticket. Preserve selection and pointer capture in that case.
        if not old or old['ticket'] != game['ticket']:
            self._stop_drag()
            self.hover = self.selected = None
            self.page = 0
            if not old or old['phase'] != game['phase'] or (
                    self.modal and self.modal[0] in ('potions', 'potion', 'node')):
                self.modal = None
        self._hide_tip()
        self._paint()

    def _resize(self, event):
        self._stop_drag()
        self._hide_tip()
        self.art.scaled.cache_clear()
        if self.pending is not None:
            self.after_cancel(self.pending)
        self.pending = self.after(45, self._paint)

    def _paint(self):
        if self.pending is not None:
            self.after_cancel(self.pending)
            self.pending = None
        if not self.snapshot:
            return
        w, h = self.canvas.winfo_width(), self.canvas.winfo_height()
        if min(w, h) < 40:
            return
        table = Table(w, h, self).render()
        self.hitboxes, self.tips, self.pages = table.boxes, table.tips, table.pages
        self.photo = ImageTk.PhotoImage(table.image, master=self.canvas)
        self.canvas.itemconfig(self.scene, image=self.photo)

    def _at(self, x, y):
        for key in reversed(self.hitboxes):
            x1, y1, x2, y2 = self.hitboxes[key]
            if x1 <= x <= x2 and y1 <= y <= y2:
                return key
        return None

    def _hide_tip(self):
        self.canvas.delete('tip')
        if self.tip_timer is not None:
            self.after_cancel(self.tip_timer)
            self.tip_timer = None

    def _show_tip(self):
        self.tip_timer = None
        if self.press or self.hover not in self.tips:
            return
        c = self.canvas
        w, h = c.winfo_width(), c.winfo_height()
        x1, y1, x2, y2 = self.hitboxes[self.hover]
        item = c.create_text(0, 0, text=self.tips[self.hover], width=min(400, w // 2),
                             fill='#fff2cc', anchor='nw', tags='tip',
                             font=('Microsoft YaHei UI', -max(14, round(min(w / 86, h / 49)))))
        a, b, u, v = c.bbox(item)
        x = max(16, min((x1 + x2 - u + a) / 2, w - u + a - 16))
        y = y1 - v + b - 20
        c.coords(item, x, y if y >= 16 else y2 + 16)
        a, b, u, v = c.bbox(item)
        bg = c.create_rectangle(a - 10, b - 7, u + 10, v + 7, fill=INK, outline='#c39b63', tags='tip')
        c.tag_lower(bg, item)

    def _hover(self, key):
        if self.hover == key:
            return
        self._hide_tip()
        self.hover = key
        self.canvas.configure(cursor='hand2' if key and key[0] != 'field' else '')
        if key in self.tips:
            self.tip_timer = self.after(310, self._show_tip)
        if self.pending is None:
            self.pending = self.after_idle(self._paint)

    def _motion(self, event):
        self._hover(self._at(event.x, event.y))
    def _down(self, event):
        self.canvas.focus_set()
        self._hide_tip()
        key = self._at(event.x, event.y)
        self.press = (key, event.x, event.y) if key else None

    def _stop_drag(self):
        self.press = None
        self.canvas.delete('aim')

    def _up(self, event):
        if not self.press:
            return
        key = self.press[0]
        self._stop_drag()
        target = self._at(event.x, event.y)
        if target == key:
            self.invoke(*key)

    def _key(self, event):
        key = event.keysym
        if key == 'Escape':
            self.cancel()
        elif key in ('Prior', 'Next'):
            self.invoke('prev' if key == 'Prior' else 'next')

    def cancel(self):
        self._hide_tip()
        self._stop_drag()
        if self.modal:
            self.modal = None
        else:
            self.selected = None
        self.hover = None
        self._paint()

    def _act(self, kind, index=-1, target=-1, ally=-1):
        data = {'action': {'kind': kind, 'index': index, 'target': target, 'ally': ally}}
        if self.send('act', data) is False:
            return
        self.modal = self.selected = self.hover = None
        self._paint()

    def _chime(self):
        if self.sound and winsound:
            try:
                winsound.PlaySound(str(self.art.directory / 'chime.wav'),
                                   winsound.SND_FILENAME | winsound.SND_ASYNC | winsound.SND_NODEFAULT)
            except (OSError, RuntimeError):
                pass

    def invoke(self, op, index=-1):
        """Dispatch only controls visible on this seat and in this screen."""
        if (op, index) not in self.hitboxes:
            return
        game = self.snapshot['game']
        self._hide_tip()
        if op == 'sound':
            self.sound = not self.sound
        self._chime()
        if op in ('leave', 'finish'):
            return self.leave()
        if op == 'auto':
            return self.send('auto', {'seat': index})
        if op == 'pin':
            op = 'move'
        if op == 'move' and game['votes'][self.snapshot['seat']] == index:
            return
        if op == 'choice' and not game['choices'][index]['enabled']:
            return
        if op in ('move', 'interact', 'choice', 'end'):
            return self._act(op, index)
        if op in ('close', 'cancel'):
            return self.cancel()
        if op in ('bag', 'draw', 'discard', 'potions', 'potion', 'member', 'node', 'log'):
            self.modal = op, index
            self.modal_page = 0
            self.hover = None
        if op in ('prev', 'next'):
            page = self.modal_page if self.modal else self.page
            page = max(0, min(self.pages - 1, page + (-1 if op == 'prev' else 1)))
            if self.modal:
                self.modal_page = page
            else:
                self.page = page
        self._paint()
