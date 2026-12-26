// The HTTP parent owns connections and seats. One child owns one game.
// This is a local pipe, never a listening socket. Inputs are small ASCII records.
#include "coop/rules/session.h"
#include "chapter/valley.h"
#ifdef DECK_LAN_NATIVE
#include "coop/lan/projection/fields.h"
#include <tuple>
#endif

#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using coop::Phase;
using coop::Session;
using std::string;
using std::to_string;
namespace ex = exploration;

string quote(const string& raw) {
  static constexpr char digits[] = "0123456789abcdef";
  string s = "\"";
  for (unsigned char c : raw) {
    if (c < 32) {
      s += "\\u00";
      s += digits[c >> 4];
      s += digits[c & 15];
    } else {
      if (c == '\\' || c == '"') s += '\\';
      s += static_cast<char>(c);
    }
  }
  return s + '"';
}

struct Json {
  string data = "{";
  void field(const string& k, const string& v) {
    if (data.size() > 1) data += ',';
    data += quote(k) + ':' + v;
  }
  void text(const string& k, const string& v) { field(k, quote(v)); }
  template<class T> void num(const string& k, T v) { field(k, to_string(v)); }
  void flag(const string& k, bool v) { field(k, v ? "true" : "false"); }
  string str() const { return data + '}'; }
};
template<class F> string array(size_t count, F make) {
  string out = "[";
  for (int i = 0; i < static_cast<int>(count); ++i) {
    if (i) out += ',';
    out += make(i);
  }
  return out + ']';
}
string error(const string& reason, const string& message) {
  return "{\"ok\":false,\"reason\":" + quote(reason) + ",\"error\":" + quote(message) + "}";
}
string screen(act::Screen s) {
  using S = act::Screen;
  switch (s) {
    case S::Fight: return "战斗";
    case S::Map: return "探索";
    case S::Event: return "事件";
    case S::Neow: return "章节馈赠";
    case S::Rest: return "休息";
    case S::Shop: return "商店";
    case S::Treasure: return "宝箱";
    case S::Reward: return "战利品";
    case S::SelectCard: return "选择卡牌";
    case S::Won: return "胜利";
    case S::Lost: return "战败";
  }
  return "";
}
string status(const act::Fight& f) {
  string s;
  auto add = [&](const string& label, int v) {
    if (v) s += (s.empty() ? "" : " ") + label + to_string(v);
  };
  add("力量", f.strength); add("敏捷", f.dexterity); add("易伤", f.vulnerable);
  add("虚弱", f.weak); add("脆弱", f.frail); add("荆棘", f.thorns);
  add("束缚", f.constrict); add("缠绕", f.tangled); add("锁抽", f.draw_locked);
  return s;
}
#ifdef DECK_LAN_NATIVE
#include "coop/lan/projection/write.inc"
#endif
string card(act::Copy c, int id, const act::Fight* f, bool active) {
  Json j;
  const auto aim = act::Def(c.kind).aim;
  j.num("id", id);
  j.text("name", act::Name(c));
  j.text("text", act::Description(c));
  j.text("aim", aim == act::Aim::Enemy ? "enemy" : aim == act::Aim::All ? "all" : "self");
  j.num("cost", f ? act::Cost(*f, c) : act::Cost(act::Fight{}, c));
  j.flag("upgraded", c.plus);
#ifdef DECK_LAN_NATIVE
  j.num("kind", static_cast<int>(c.kind));
  lan::projection::CardFields(c, WriteFields{j});
#endif
  if (f) {
    bool selectable = false, legal = false;
    for (int t = -1; active && t < static_cast<int>(f->foes.size()); ++t) {
      const act::Action a{act::Action::Play, id, t};
      if (!act::CanSelect(*f, a)) continue;
      selectable = true;
      legal = act::Legal(*f, a);
      break;
    }
    j.flag("selectable", selectable);
    j.flag("legal", legal);
  }
  return j.str();
}
string gamePhase(Phase phase) {
  switch (phase) {
    case Phase::Map: return "map";
    case Phase::Choice: return "choice";
    case Phase::Fight: return "battle";
    case Phase::Won: return "won";
    case Phase::Lost: return "lost";
  }
  throw std::logic_error("unknown phase");
}

class Room {
 public:
  Room(int count, std::uint64_t seed, int chapter)
      : state_(count, seed, chapter), seed_(seed) {
    tickets_.fill(1);
    log_.push_back(to_string(count) + " 人出发 · " + state_.map().config().name);
  }

  string apply(int seat, const coop::Command& cmd, std::int64_t ticket) {
    if (seat < 0 || seat >= state_.count()) return error("seat", "无效座位");
    const bool delegated = cmd.type == "auto";
    if (!(delegated && ticket == -1) && ticket != tickets_[seat])
      return error("stale", "局面已变化，请确认当前手牌和目标。");
    const auto phase = state_.phase();
    const int chapter = state_.chapter(), node = state_.map().current(), turn = round();
    const string info = describe(seat, cmd);
    string problem;
    if (!(delegated ? state_.Auto(seat, problem) : state_.Apply(seat, cmd, problem)))
      return error("illegal", problem.empty() ? "当前不能执行该操作。" : problem);
    ++revision_;
    // A different player's card need not invalidate my simultaneous input.
    // My slot, affected inventory or a shared phase transition must invalidate it.
    const bool epoch = phase != state_.phase() || chapter != state_.chapter() ||
                       node != state_.map().current() || turn != round();
    for (int p = 0; p < state_.count(); ++p) {
      if (epoch || p == seat || (cmd.type == "potion" && p == cmd.ally))
        ++tickets_[p];
    }
    log_.push_back("P" + to_string(seat + 1) + " " + info);
    if (node != state_.map().current() || chapter != state_.chapter())
      log_.push_back("全队抵达 " + state_.map().config().nodes.at(state_.map().current()).name);
    if (state_.phase() == Phase::Fight && round() != turn)
      log_.push_back("第 " + to_string(round()) + " 回合");
    if (phase == Phase::Fight && state_.phase() == Phase::Choice)
      log_.push_back("战斗结束 · 各自结算奖励");
    while (log_.size() > 12) log_.pop_front();
    return views();
  }

  string views() const {
    const auto common = publicState();
    const auto views = array(state_.count(), [&](int seat) {
      auto view = common;
      addPrivate(view, seat);
      return view.str();
    });
    return "{\"ok\":true,\"views\":" + views + "}";
  }

 private:
  Session state_;
  std::uint64_t seed_;
  std::int64_t revision_ = 0;
  std::array<std::int64_t, 4> tickets_{};
  std::deque<string> log_;

  int round() const {
    if (state_.phase() != Phase::Fight) return 0;
    for (int i = 0; i < state_.count(); ++i)
      if (!state_.down(i)) return state_.run(i).fight.turn;
    return 0;
  }
  string describe(int seat, const coop::Command& a) const {
    const auto& r = state_.run(seat);
    auto valid = [](int i, size_t size) { return i >= 0 && size_t(i) < size; };
    if (a.type == "play" && valid(a.index, r.fight.hand.size())) {
      string s = "打出 " + act::Name(r.fight.hand[a.index]);
      if (valid(a.target, r.fight.foes.size())) s += " → " + r.fight.foes[a.target].model->name;
      return s;
    }
    if (a.type == "potion" && valid(a.index, r.fight.potions.size()))
      return string("使用 ") + act::Name(r.fight.potions[a.index]) +
             (a.ally >= 0 && a.ally < state_.count() ? " → P" + to_string(a.ally + 1) : "");
    if (a.type == "move" && valid(a.index, state_.map().config().nodes.size()))
      return "提议前往 " + state_.map().config().nodes[a.index].name;
    if (a.type == "choice") return "完成了一次个人选择";
    if (a.type == "interact") return "发起节点互动";
    if (a.type == "end") return "结束回合";
    return "由房主代行一步";
  }
  Json publicState() const {
    Json j;
    const auto& map = state_.map();
    const auto& cfg = map.config();
    const bool battle = state_.phase() == Phase::Fight;
    j.text("phase", gamePhase(state_.phase()));
    j.num("revision", revision_); j.num("chapter", state_.chapter());
    j.text("seed", to_string(seed_)); j.text("mapName", cfg.name);
    j.num("ap", map.remaining_ap()); j.num("overtime", map.overtime_steps());
    j.num("current", map.current()); j.num("turn", round());
    j.field("nodes", array(cfg.nodes.size(), [&](int i) {
      const auto& n = cfg.nodes[i];
      const auto pin = n.map_pin.value_or(ex::Vec2{n.position.x, n.position.z});
      Json v;
      v.num("id", i); v.text("name", n.name); v.text("key", n.key);
      v.num("x", pin.x); v.num("y", pin.y);
      static constexpr const char* kinds[]{"start", "combat", "elite", "event", "boss"};
      v.text("kind", kinds[static_cast<int>(n.kind)]);
      v.flag("blocked", !map.blocked_nodes().empty() && map.blocked_nodes().at(i));
      v.flag("visited", i == map.current() ||
             (!map.states().empty() && map.states().at(i) == ex::NodeState::kCleared) ||
             (!map.visibility().empty() && map.visibility().at(i) == ex::VisibilityState::kVisited));
      return v.str();
    }));
    j.field("edges", array(cfg.edges.size(), [&](int i) {
      const auto& e = cfg.edges[i];
      Json v;
      v.num("from", e.from); v.num("to", e.to);
      v.flag("blocked", map.blocked().at(i)); v.flag("directed", e.directed);
      static constexpr const char* types[]{"road", "zipline", "teleport", "minecart"};
      v.text("kind", types[static_cast<int>(e.traversal)]);
      return v.str();
    }));
    const auto moves = state_.phase() == Phase::Map ? map.GetLegalMoves() : std::vector<int>{};
    j.field("moves", array(moves.size(), [&](int i) { return to_string(moves[i]); }));
    j.field("votes", array(state_.count(), [&](int i) { return to_string(state_.vote(i)); }));
    const auto options = state_.interactions();
    j.field("interactions", array(options.size(), [&](int i) {
      Json v; v.num("id", options[i].first); v.text("name", options[i].second); return v.str();
    }));
    j.field("players", array(state_.count(), [&](int i) {
      const auto& r = state_.run(i);
      const auto& f = r.fight;
      Json v;
      v.num("id", i); v.num("hp", battle ? f.hp : r.player.hp);
      v.num("max_hp", r.player.max_hp); v.num("block", battle ? f.block : 0);
      v.num("energy", battle ? f.energy : 0); v.num("gold", r.player.gold);
      v.num("deckCount", r.player.deck.size()); v.num("handCount", battle ? f.hand.size() : 0);
      v.flag("down", state_.down(i)); v.flag("ended", state_.ended(i)); v.flag("ready", state_.ready(i));
      v.text("status", battle ? status(f) : "");
      return v.str();
    }));
    const auto& foes = state_.run(0).fight.foes;
    j.field("enemies", array(battle ? foes.size() : 0, [&](int i) {
      const auto& e = foes[i];
      const int who = state_.enemy_target(i);
      const auto& target = state_.run(who >= 0 && who < state_.count() ? who : 0).fight;
      Json v;
      v.num("id", i); v.text("name", e.model->name); v.text("key", e.model->id);
      v.num("hp", e.hp); v.num("max_hp", e.max_hp); v.num("block", e.block);
      v.num("target", who); v.num("attack", act::Threat(target, e));
      v.text("intent", act::IntentText(target, e)); v.text("status", act::EnemyStatus(e));
      v.flag("selectable", e.Alive() && !e.bursting);
      return v.str();
    }));
    j.field("logs", array(log_.size(), [&](int i) { return quote(log_[i]); }));
    return j;
  }
  void addPrivate(Json& j, int seat) const {
    const auto& r = state_.run(seat);
    const auto& f = r.fight;
    const bool battle = state_.phase() == Phase::Fight;
    const bool live = battle && !state_.down(seat) && !state_.ended(seat);
    j.num("ticket", tickets_[seat]); j.num("seat", seat);
    j.text("screen", screen(r.screen)); j.text("last", r.last);
    j.text("story", r.screen == act::Screen::Event && r.event ? r.event->story : "");
    j.num("drawCount", battle ? f.draw.size() : 0);
    j.num("discardCount", battle ? f.discard.size() : 0);
    if (battle) {
      // Presentation has a separate stream. Never expose the actual draw order.
      auto shuffled = f.draw;
#ifdef DECK_LAN_NATIVE
      // A known presentation seed must not reveal the original pile permutation.
      CanonicalPile(shuffled);
#endif
      act::Random presentation{seed_ ^ (0xa74d82e87b50636dULL + seat) ^
                               (std::uint64_t(tickets_[seat]) << 8)};
      presentation.Shuffle(shuffled);
      j.field("draw", array(shuffled.size(), [&](int i) { return card(shuffled[i], i, &f, false); }));
      j.field("discard", array(f.discard.size(), [&](int i) { return card(f.discard[i], i, &f, false); }));
    }
    j.field("hand", array(battle ? f.hand.size() : 0, [&](int i) { return card(f.hand[i], i, &f, live); }));
    j.field("deck", array(r.player.deck.size(), [&](int i) { return card(r.player.deck[i], i, nullptr, false); }));
    j.field("relics", array(r.player.relics.size(), [&](int i) {
      auto item = r.player.relics[i];
      Json v; v.text("name", act::Name(item)); v.text("text", act::Description(item));
#ifdef DECK_LAN_NATIVE
      v.num("kind", static_cast<int>(item));
#endif
      return v.str();
    }));
    const auto& potions = battle ? f.potions : r.player.potions;
    j.field("potions", array(potions.size(), [&](int i) {
      auto item = potions[i];
      Json v; v.num("id", i); v.text("name", act::Name(item)); v.text("text", act::Description(item));
#ifdef DECK_LAN_NATIVE
      v.num("kind", static_cast<int>(item));
#endif
      v.text("aim", item == act::Potion::Fire ? "enemy" : item == act::Potion::Explosive ? "all" : "self");
      std::vector<int> allies;
      for (int t = 0; live && t < state_.count(); ++t)
        if (state_.can_give(seat, i, t)) allies.push_back(t);
      v.field("allies", array(allies.size(), [&](int t) { return to_string(allies[t]); }));
      return v.str();
    }));
    const auto choices = state_.phase() == Phase::Choice && !state_.ready(seat)
                             ? act::Choices(r) : std::vector<act::Choice>{};
    j.field("choices", array(choices.size(), [&](int i) {
      Json v; v.num("id", i); v.text("name", choices[i].title); v.text("text", choices[i].detail);
      v.flag("enabled", act::Enabled(r, i)); return v.str();
    }));
    Json loot;
    const bool reward = r.screen == act::Screen::Reward;
    loot.num("gold", reward ? r.loot.gold : 0); loot.num("healed", reward ? r.loot.healed : 0);
    loot.text("relic", reward && r.loot.relic != act::Relic::Count ? act::Name(r.loot.relic) : "");
    loot.text("potion", reward && r.loot.potion != act::Potion::Count ? act::Name(r.loot.potion) : "");
    j.field("loot", loot.str());
#ifdef DECK_LAN_NATIVE
    if (battle || reward) j.field("native", NativeView(r));
#endif
  }
};
}  // namespace

int main() {
  std::ios::sync_with_stdio(false);
  std::unique_ptr<Room> room;
  string line;
  while (std::getline(std::cin, line)) {
    if (line.size() > 180) return 2;
    std::istringstream in(line);
    string op, extra;
    in >> op;
    int number, chapter;
    std::uint64_t seed;
    coop::Command cmd;
    std::int64_t ticket;
    try {
      string result;
      if (!room && op == "start" && (in >> number >> seed >> chapter) && !(in >> extra) &&
          number >= 2 && number <= 4 && chapter >= 1 && chapter <= 3) {
        room = std::make_unique<Room>(number, seed, chapter);
        result = room->views();
      } else if (room && op == "act" &&
                 (in >> number >> cmd.type >> cmd.index >> cmd.target >> cmd.ally >> ticket) && !(in >> extra)) {
        result = room->apply(number, cmd, ticket);
      } else {
        result = error("protocol", "请求格式或开局参数错误");
      }
      std::cout << result << '\n' << std::flush;
    } catch (const std::exception& ex) {
      std::cerr << "room exception: " << ex.what() << '\n';
      std::cout << error("engine", "本局运行异常，已停止接收动作。") << '\n' << std::flush;
      return 2;
    }
  }
}
