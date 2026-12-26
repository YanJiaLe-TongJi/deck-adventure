"""Pending LAN plays. The room lock guards both this FIFO and the C++ engine."""

from collections import deque
from dataclasses import dataclass

from coop.server.room import Fault, command


FIRST_WAIT = .80
BURST_LIMIT = 1.70
PLAY_INTERVAL = .46
MAX_PENDING = 4 * 10  # Native clients accept up to four hands of ten cards.


def _card(game, ticket, index, target):
    if ticket != game["ticket"]:
        raise Fault(409, "stale", "局面已变化，请确认当前手牌和目标。")
    me = game["players"][game["seat"]]
    if game["phase"] != "battle" or me["ended"] or me["down"]:
        raise Fault(409, "illegal", "当前不能出牌。")
    if not 0 <= index < len(game["hand"]):
        raise Fault(409, "illegal", "这张牌已不在手中。")
    card = game["hand"][index]
    if card["aim"] == "enemy":
        foes = game["enemies"]
        if not 0 <= target < len(foes) or not foes[target]["selectable"]:
            raise Fault(409, "illegal", "原目标已失效，请重新选择敌人。")
    elif target != -1:
        raise Fault(409, "illegal", "这张牌不需要指定敌人。")
    if not card["legal"]:
        raise Fault(409, "illegal", "当前不能使用这张牌，请检查状态和能量。")
    return card


def _identity(card):
    # The older headless engine only provides the name, upgrade and position.
    # A current acquisition number alone is not a unique ID (e.g. status cards).
    return card.get("acquired"), card.get("kind"), card["name"], card["upgraded"]


@dataclass
class _Play:
    id: int
    seat: int
    index: int
    target: int
    cost: int
    ticket: int
    identity: tuple

    def view(self, viewer):
        _, kind, name, upgraded = self.identity
        if kind is None:
            kind = {"打击": 0, "防御": 1, "痛击": 2}.get(name.rstrip("+"), -1)
        return dict(id=self.id, seat=self.seat, index=self.index if viewer == self.seat else -1,
                    target=self.target, cost=self.cost, kind=kind, name=name, upgraded=upgraded)

    def checked_command(self, game):
        card = _card(game, self.ticket, self.index, self.target)
        if _identity(card) != self.identity:
            raise Fault(409, "stale", "原手牌已变化，已跳过这张牌。")
        self.cost = card["cost"]
        return command(self.seat, dict(kind="play", index=self.index, target=self.target,
                                       ticket=self.ticket))

    def after_removal(self, previous, game):
        # Apply only the one known edit to the same hand. A draw appends, it
        # never shifts the other cards. Never search for a same-name substitute.
        if self.seat != previous.seat or self.ticket != previous.ticket or self.index < 0:
            return
        if self.index > previous.index:
            self.index -= 1
        hand = game["hand"]
        if self.index >= len(hand) or _identity(hand[self.index]) != self.identity:
            self.index = -1  # e.g. Fiend Fire consumed the entire hand
            return
        self.ticket = game["ticket"]
        self.cost = hand[self.index]["cost"]


class PlayQueue:
    def __init__(self):
        self.pending = deque()
        self.resolved = None
        self.next_id = 1
        self.due = self.first_limit = 0.
        self.turn = None

    def enqueue(self, game, index, target, ally, ticket, now):
        if ally != -1:
            raise Fault(409, "illegal", "出牌不能指定队友。")
        card = _card(game, ticket, index, target)
        seat = game["seat"]
        available = game["players"][seat]["energy"]
        for play in self.pending:
            if play.seat != seat or play.index < 0:
                continue
            if play.index == index:
                raise Fault(409, "already_queued", "这张牌已经在队列中。")
            # A negative cost is an X card: it spends the remaining energy.
            available = 0 if play.cost < 0 else available - play.cost
        if card["cost"] > available:
            raise Fault(409, "insufficient_energy", "扣除队列中已预留的费用后，剩余能量不足。")
        if len(self.pending) >= MAX_PENDING:
            raise Fault(409, "queue_busy", "出牌队列已满，请稍后再试。")

        if not self.pending:
            self.turn = game["turn"]
            self.first_limit = now + BURST_LIMIT
        if self.first_limit:
            # Gather a short burst, with an absolute cap. Once the first card
            # resolves, new arrivals can no longer push the next deadline back.
            self.due = min(self.first_limit, now + FIRST_WAIT)
        self.pending.append(_Play(self.next_id, seat, index, target, card["cost"],
                                  ticket, _identity(card)))
        self.next_id += 1

    def finish(self, game, now, reason):
        played = self.pending.popleft()
        self.resolved = played, reason
        self.first_limit = 0.
        self.due = now + PLAY_INTERVAL
        # A self-damaging card can knock out the last active seat and cause
        # the engine to finish the round even without an explicit end command.
        if game["phase"] != "battle" or game["turn"] != self.turn:
            self.pending.clear()
        elif not reason:
            for play in self.pending:
                play.after_removal(played, game)

    def publish(self, game):
        seat = game["seat"]
        game["queue"] = [play.view(seat) for play in self.pending]
        game["resolved"] = None
        if self.resolved:
            played, reason = self.resolved
            game["resolved"] = dict(played.view(seat), ok=not reason, reason=reason)
