// Pipe one native engine reply per line. Exercise every seat, including malformed snapshots.
#include "coop/lan/projection/read.h"

#include <iostream>
#include <stdexcept>
#include <string>

namespace {
void Check(bool ok) {
  if (!ok) throw std::runtime_error("native projection did not match the host");
}
void CheckView(rapidjson::Value& game, int& battles, int& rewards) {
  act::Run run;
  const auto screen = lan::projection::Text(game, "screen");
  if (screen != "战斗" && screen != "战利品") {
    Check(!lan::ReadRun(game, run));
    return;
  }
  Check(lan::ReadRun(game, run));
  Check(run.encounter && run.stage == 1 && !run.exploration);
  Check(!run.rng.state && !run.fight.rng.state);
  for (const auto& e : run.fight.foes) {
    Check(!act::NextMove(e).id.empty());
    (void)act::Threat(run.fight, e);
    (void)act::IntentText(run.fight, e);
  }
  if (run.screen == act::Screen::Fight) {
    ++battles;
    const auto& f = run.fight;
    Check(f.turn == game["turn"].GetInt());
    Check(f.draw.size() == game["draw"].Size() && f.discard.size() == game["discard"].Size());
    for (unsigned i = 0; i < f.hand.size(); ++i) {
      Check(act::Name(f.hand[i]) == game["hand"][i]["name"].GetString());
      Check(act::Cost(f, f.hand[i]) == game["hand"][i]["cost"].GetInt());
    }
    if (!f.hand.empty()) {
      const int kind = game["hand"][0u]["kind"].GetInt();
      game["hand"][0u]["kind"].SetInt(int(act::Card::Count));
      Check(!lan::ReadRun(game, run));
      game["hand"][0u]["kind"].SetInt(kind);
    }
    game["native"]["fight"]["foes"][0u]["cursor"].SetInt(-1);
  } else {
    ++rewards;
    Check(run.screen == act::Screen::Reward && run.offer.size() == 3);
    Check(run.loot.gold == game["loot"]["gold"].GetInt());
    for (unsigned i = 0; i < run.offer.size(); ++i) {
      const auto title = act::Name({run.offer[i], run.upgrades[i]});
      Check(std::string(game["choices"][i]["name"].GetString()).find(title) != std::string::npos);
    }
    game["native"]["offer"][0u]["kind"].SetInt(-1);
  }
  const auto* committed = run.encounter;
  Check(!lan::ReadRun(game, run));
  Check(run.encounter == committed);
}
}  // namespace

int main() {
  int n = 0, battles = 0, rewards = 0;
  try {
    std::string line;
    while (std::getline(std::cin, line)) {
      ++n;
      rapidjson::Document doc;
      Check(!doc.Parse(line.c_str()).HasParseError() && doc.HasMember("views"));
      auto& views = doc["views"];
      for (unsigned i = 0; i < views.Size(); ++i) CheckView(views[i], battles, rewards);
    }
    Check(battles > 0 && rewards > 0);
    std::cout << n << " snapshots, " << battles << " battle views, " << rewards << " reward views\n";
  } catch (const std::exception& e) {
    std::cerr << "snapshot " << n << ": " << e.what() << '\n';
    return 1;
  }
}
