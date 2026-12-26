#pragma once

#include <windows.h>

#include <array>
#include <cstdio>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "coop/lan/projection/read.h"
#include "intent_symbols.h"

namespace lan {
using Json = rapidjson::Value;
using Document = rapidjson::Document;
using Message = std::unique_ptr<Document>;

// Cocos writes GL diagnostics through printf. Keep only JSON on the launcher
// pipe, even in a windowed build where the CRT has no attached console.
struct CommandPipe {
  HANDLE handle = nullptr;
  void Open() {
    const HANDLE self = GetCurrentProcess();
    if (!DuplicateHandle(self, GetStdHandle(STD_OUTPUT_HANDLE), self, &handle,
                         0, FALSE, DUPLICATE_SAME_ACCESS))
      throw std::runtime_error("No launcher pipe");
    FILE* unused = nullptr;
    freopen_s(&unused, "NUL", "w", stdout);
  }
  ~CommandPipe() { if (handle) CloseHandle(handle); }
};
inline CommandPipe commands;

inline void Write(std::string line) {
  line += '\n';
  DWORD written = 0;
  if (!WriteFile(commands.handle, line.data(), DWORD(line.size()), &written,
                 nullptr) || written != line.size())
    throw std::runtime_error("Battle launcher disconnected");
}

class Input {
 public:
  Message Next() {
    HANDLE pipe = GetStdHandle(STD_INPUT_HANDLE);
    while (true) {
      auto end = input_.find('\n');
      if (end != std::string::npos) {
        auto result = std::make_unique<Document>();
        std::string text = input_.substr(0, end);
        input_.erase(0, end + 1);
        result->Parse(text.c_str());
        if (result->HasParseError() || !result->IsObject())
          throw std::runtime_error("Invalid launcher frame");
        return result;
      }
      DWORD available = 0, got = 0;
      if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr)) {
        closed = true;
        return {};
      }
      if (!available) return {};
      char buffer[16384];
      if (!ReadFile(pipe, buffer, std::min(available, DWORD(sizeof(buffer))), &got, nullptr) || !got) {
        closed = true;
        return {};
      }
      input_.append(buffer, got);
      if (input_.size() > 5 * 1024 * 1024)
        throw std::runtime_error("Oversized launcher frame");
    }
  }
  bool closed = false;

 private:
  std::string input_;
};

struct Peer {
  std::string name;
  bool online = false, ended = false, down = false, ready = false;
  int hp = 0, block = 0, energy = 0;
};

struct EnemyIntent {
  int attack, target;
  std::string intent;
};

struct RoomView {
  int seat = 0, host = 0, ap = 0;
  std::vector<Peer> people;
  std::vector<EnemyIntent> intents;
  std::vector<std::vector<int>> recipients;
  int64_t ticket = 0;
  bool battle = false, event = false;
  std::string end_label;
  // Pending slots are private. Indices are remapped by the host after each play.
  std::array<int, 10> ranks{};
  int pending = 0;
  bool Reserved(int slot) const {
    return slot >= 0 && slot < int(ranks.size()) && ranks[slot] != 0;
  }
  bool Available() const { return !battle || (!people[seat].down && !people[seat].ended); }
  bool CanCover(int id) const {
    if (pending || seat != host || id == seat || id < 0 || id >= int(people.size())) return false;
    const auto& p = people[id];
    return !p.online && (battle ? !p.ended && !p.down : !p.ready);
  }

  void Decode(const Json& snapshot, const Json& game, const act::Run& run) {
    using namespace projection;
    battle = run.screen == act::Screen::Fight;
    event = run.fight.foes.empty();
    ap = Number(game, "ap", -1000000);
    const auto& list = List(game, "players", 4);
    const auto& profiles = List(snapshot, "players", 4);
    Require(list.Size() == profiles.Size() && list.Size() >= 2);
    const int hi = int(list.Size()) - 1;
    seat = Number(snapshot, "seat", 0, hi);
    host = Number(snapshot, "host", 0, hi);
    Require(seat == Number(game, "seat", 0, hi));
    const auto& id = At(game, "ticket");
    Require(id.IsInt64() && id.GetInt64() >= 0);
    ticket = id.GetInt64();
    people.clear();
    for (unsigned i = 0; i < list.Size(); ++i) {
      const auto& p = list[i];
      const auto& user = profiles[i];
      Number(p, "id", i, i);
      Number(user, "seat", i, i);
      people.push_back({Text(user, "name", 128), Flag(user, "online"), Flag(p, "ended"),
                        Flag(p, "down"), Flag(p, "ready"), Number(p, "hp"),
                        Number(p, "block"), Number(p, "energy")});
    }
    const auto& me = people[seat];
    ranks.fill(0);
    pending = 0;
    if (battle && game.HasMember("queue")) {
      const auto& queue = List(game, "queue", 40);
      for (unsigned pos = 0; pos < queue.Size(); ++pos) {
        const auto& entry = queue[pos];
        if (Number(entry, "seat", 0, hi) == seat) {
          const int slot = Number(entry, "index", -1, int(ranks.size()) - 1);
          if (slot < 0) continue;  // A prior effect consumed this copy.
          Require(slot < int(run.fight.hand.size()) && ranks[slot] == 0);
          ranks[slot] = int(pos + 1);
        }
      }
      pending = int(queue.Size());
    }
    end_label = me.down ? "已倒地" : me.ended ? "等待队友" :
                pending ? "结算中 " + std::to_string(pending) : "结束回合";
    const auto& foes = List(game, "enemies", 32);
    intents.clear();
    for (unsigned i = 0; i < foes.Size(); ++i)
      intents.push_back({Number(foes[i], "attack", -1), Number(foes[i], "target", -1, hi),
                         Text(foes[i], "intent")});
    recipients.clear();
    const auto& bottles = List(game, "potions", 32);
    for (unsigned i = 0; i < bottles.Size(); ++i) {
      const auto& allies = List(bottles[i], "allies", 4);
      recipients.emplace_back();
      for (unsigned j = 0; j < allies.Size(); ++j) {
        Require(allies[j].IsInt() && allies[j].GetInt() >= 0 && allies[j].GetInt() <= hi);
        recipients.back().push_back(allies[j].GetInt());
      }
    }
  }
};

// One Cocos process owns one local seat. Every action waits for an explicit
// owner acknowledgement. Tick and hand animations keep running in the meantime.
struct Bridge : RoomView {
  std::optional<act::Action> sent;
  bool waiting = false;
  bool Request(std::string kind, int index, int target, int ally) {
    if (waiting || !Available()) return false;
    Write("{\"op\":\"act\",\"action\":{\"kind\":\"" + kind +
          "\",\"index\":" + std::to_string(index) + ",\"target\":" + std::to_string(target) +
          ",\"ally\":" + std::to_string(ally) + ",\"ticket\":" + std::to_string(ticket) + "}}");
    waiting = true;
    return true;
  }
  bool Send(act::Action action, int ally = -1) {
    if (!battle) return false;
    if (action.kind == act::Action::Play ? Reserved(action.index) : pending != 0) return false;
    const auto kind = action.kind == act::Action::End ? "end" :
                      action.kind == act::Action::Drink ? "potion" : "play";
    if (!Request(kind, action.kind == act::Action::End ? -1 : action.index, action.target, ally))
      return false;
    sent = action;
    return true;
  }
  bool Choose(int index) {
    if (!battle) Request("choice", index, -1, -1);
    return false;  // The client must not settle loot or advance the map.
  }
  void Cover(int id) {
    if (waiting || !CanCover(id)) return;
    Write("{\"op\":\"auto\",\"seat\":" + std::to_string(id) + "}");
    waiting = true;
  }
  std::string Name(size_t index, const std::string& name) const {
    auto& e = intents.at(index);
    return e.target < 0 || e.attack <= 0 ? name : name + " → P" + std::to_string(1 + e.target);
  }
  auto Intents(size_t index, const act::Fight& fight, const act::Enemy& foe) const {
    using namespace market::marks;
    auto symbols = market::marks::Intents(fight, foe);
    // Preserve the campaign icons, but damage follows the owner's chosen seat.
    int amount = intents.at(index).attack;
    if (amount == act::Threat(fight, foe)) return symbols;
    if (!symbols.empty() && (symbols.front().icon == Icon::Wait ||
                            symbols.front().icon <= Icon::Scythe))
      symbols.erase(symbols.begin());
    if (amount > 0) {
      const int hits = std::max(1, act::NextMove(foe).hits);
      symbols.insert(symbols.begin(), Mark{AttackIcon(amount), amount / hits, hits});
    }
    if (symbols.empty()) symbols.push_back({Icon::Wait});
    return symbols;
  }
};
inline Bridge room;
}  // namespace lan
