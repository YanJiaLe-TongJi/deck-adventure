// Included beside Json and array in the native build of coop/engine/main.cc.
struct WriteFields {
  Json& j;
  void operator()(const char* name, int n, int = 0, int = 1000000) const { j.num(name, n); }
  void operator()(const char* name, bool b) const { j.flag(name, b); }
};

void CanonicalPile(std::vector<act::Copy>& cards) {
  const auto key = [](const act::Copy& c) {
    return std::tie(c.kind, c.plus, c.bound, c.extra_cost, c.combat_cost, c.turn_cost, c.acquired);
  };
  std::sort(cards.begin(), cards.end(), [&](const auto& a, const auto& b) { return key(a) < key(b); });
}

string FinalPile(const std::vector<act::Copy>& cards) {
  return array(cards.size(), [&](int i) {
    const auto& c = cards.at(i);
    Json card;
    card.num("id", i);
    card.num("kind", static_cast<int>(c.kind));
    card.flag("upgraded", c.plus);
    lan::projection::CardFields(c, WriteFields{card});
    return card.str();
  });
}

string NativeView(const act::Run& r) {
  Json j;
  j.num("version", lan::projection::kVersion);
  j.num("ascension", r.player.ascension);
  j.num("flower_turns", r.player.flower_turns);
  j.num("last_acquired", r.player.last_acquired);
  j.num("actual", static_cast<int>(r.actual));
  j.num("region", static_cast<int>(r.region));
  j.text("encounter", r.encounter ? r.encounter->id : "");
  j.num("relic", static_cast<int>(r.loot.relic));
  j.num("potion", static_cast<int>(r.loot.potion));
  const bool reward = r.screen == act::Screen::Reward;
  j.field("offer", array(reward ? r.offer.size() : 0, [&](int i) {
    Json v;
    v.num("kind", static_cast<int>(r.offer.at(i)));
    v.flag("upgraded", r.upgrades.at(i));
    return v.str();
  }));
  if (r.encounter) {
    const auto& f = r.fight;
    Json fight;
    lan::projection::FightFields(f, WriteFields{fight});
    fight.text("last", f.last);
    fight.num("outcome", static_cast<int>(f.outcome));
    if (reward) {
      // Preserve the terminal frame for the last play and draw animations.
      auto draw = f.draw;
      CanonicalPile(draw);
      fight.field("hand", FinalPile(f.hand));
      fight.field("draw", FinalPile(draw));
      fight.field("discard", FinalPile(f.discard));
      // Reward items have already been credited to player, not to the final fight.
      fight.field("potions", array(f.potions.size(), [&](int i) {
        return to_string(static_cast<int>(f.potions.at(i)));
      }));
      fight.field("relics", array(f.relics.size(), [&](int i) {
        return to_string(static_cast<int>(f.relics.at(i)));
      }));
    }
    fight.field("foes", array(f.foes.size(), [&](int i) {
      const auto& e = f.foes.at(i);
      Json enemy;
      enemy.text("key", e.model->id);
      lan::projection::EnemyFields(e, WriteFields{enemy});
      return enemy.str();
    }));
    j.field("fight", fight.str());
  }
  return j.str();
}
