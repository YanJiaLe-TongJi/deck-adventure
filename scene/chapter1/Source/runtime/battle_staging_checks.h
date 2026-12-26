#pragma once

namespace market {
// An isolated visual fixture. Even peaceful sites get a full set of shots,
// without changing their exploration plans or creating saves.
inline void ChunkChapterScene::CheckBattleStaging() {
  const bool ice = std::filesystem::is_directory(checks_ / "warden");
  if (ice || std::filesystem::is_directory(checks_ / "dragon")) {
    auto& f = run_.fight;
    const bool disrupt = std::filesystem::is_directory(checks_ / "interrupt");
    const bool record = std::filesystem::is_directory(checks_ / "record");
    if (run_.screen != S::Fight || f.foes.size() != 1 ||
        f.foes.front().model->id != (ice ? "ICE_WARDEN" : "FORGE_DRAGON"))
      throw std::runtime_error("Expected the specified chapter boss");
    if (frames_ == 84 || frames_ == 168 || frames_ == 294)
      battle_->Command(run_, BattleStage::kEnd);
    if (frames_ == 170) {
      if (act::NextMove(f.foes.front()).id != (ice ? "WARDEN_CHARGE" : "DRAGON_BREATH"))
        throw std::runtime_error("Missing counter window");
      check_to_ = f.hp;
      if (disrupt) {
        // Isolated deterministic counter fixture. The recorded normal path
        // plays only the actual cards and enemy moves from the seed.
        f.hand = {{act::Card::Strike},{act::Card::Strike}};
        battle_->Reset();
      }
    }
    if (disrupt && (frames_ == 217 || frames_ == 260))
      battle_->Command(run_, BattleStage::kCard);
    if (frames_ == 286 && disrupt && act::NextMove(f.foes.front()).id != (ice ? "WARDEN_STUMBLE" : "DRAGON_CHOKE"))
      throw std::runtime_error("Boss counter failed");
    if (frames_ == 390) {
      if (f.turn != 4 || f.hp != check_to_ - (disrupt ? 0 : 24))
        throw std::runtime_error("Unexpected boss damage");
      std::ofstream(checks_ / "verification.txt", std::ios::app)
          << (ice ? "PASS warden " : "PASS dragon ") << (disrupt ? "counter" : ice ? "charge" : "breath") << ", damage "
          << check_to_ - f.hp << "\n";
      result_ = 0;
      Director::getInstance()->end();
      return;
    }
    battle_dt_ = 1.f / 60;
    battle_->Advance(battle_dt_);
    Render();
    if (record || frames_ == 78 || frames_ == 129 || frames_ == 207 || frames_ == 278 ||
        frames_ == 304 || frames_ == 322 || frames_ == 340 || frames_ == 385)
      Capture(((ice ? "warden/" : "dragon/") + std::to_string(frames_) + ".png").c_str());
    ++frames_;
    return;
  }
  if (std::filesystem::is_directory(checks_ / "boss")) {
    if (run_.screen != S::Fight || run_.actual != act::Room::Boss ||
        Map().current() != Map().config().boss || run_.fight.foes.empty() ||
        run_.fight.foes.front().model->id != Map().config().boss_visual)
      throw std::runtime_error("Wrong chapter boss or location");
    battle_dt_ = 1.f / 60.f;
    battle_->Advance(battle_dt_);
    Render();
    if (frames_ == 78) {
      if (!arena_->Showing(int(profile_.kind), Map().current()) || !battle_->HandReady())
        throw std::runtime_error("Boss preview did not enter the 2D arena");
      Capture("boss/encounter.png");
    }
    if (++frames_ == 82) {
      std::ofstream(checks_ / "verification.txt", std::ios::app)
          << "PASS " << run_.encounter->name << " in " << Map().config().nodes.at(Map().current()).name << "\n";
      result_ = 0;
      Director::getInstance()->end();
    }
    return;
  }
  // Optional 60 fps capture of real combat transitions with a fixed test hand.
  // This fixture has its own fight, and deliberately never advances a save.
  if (std::filesystem::is_directory(checks_ / "frames")) {
    auto& f = run_.fight;
    if (frames_ == 0) {
      staging_node_ = 23;
      run_.encounter = &act::ValleyEncounter("barlok");
      run_.screen = S::Fight;
      f = act::BeginFight(run_.player, *run_.encounter, 3);
      using C = act::Card;
      f.hand = {{C::Strike}, {C::Twin}, {C::Defend, true}, {C::Bash}, {C::Strike}};
      f.draw = {{C::Defend}, {C::Strike}, {C::Bash}, {C::Defend}, {C::Bludgeon}};
      check_to_ = f.hp;
      f.foes.at(0).block = 5;
      battle_->Reset();
      arena_->Hide();
    }
    if (frames_ == 60 || frames_ == 107 || frames_ == 160 || frames_ == 275)
      battle_->Command(run_, BattleStage::kCard);
    if (frames_ == 202) battle_->Command(run_, BattleStage::kEnd);
    if (frames_ == 341) {
      if (f.turn != 2 || f.energy != 0 || f.foes.at(0).hp != 33 || f.hp != check_to_)
        throw std::runtime_error("Impact sequence changed its combat results");
      std::ofstream(checks_ / "verification.txt", std::ios::app)
          << "PASS shield break, double hit, guard, incoming block, heavy swing\n";
      result_ = 0;
      Director::getInstance()->end();
      return;
    }
    battle_dt_ = 1.f / 60;
    battle_->Advance(battle_dt_);
    Capture(("frames/" + std::to_string(frames_) + ".png").c_str());
    ++frames_;
    return;
  }
  if (std::filesystem::is_directory(checks_ / "poses")) {
    // Run one real Strike and one enemy turn per model in an isolated fight.
    const auto& catalog = act::ValleyMonsters();
    const int slot = frames_ / 5;
    if (slot == int(catalog.size())) {
      std::ofstream(checks_ / "verification.txt", std::ios::app)
          << "PASS " << slot << " enemy types, idle, attack, stagger, recovery and return strike\n";
      result_ = 0;
      Director::getInstance()->end();
      return;
    }
    const auto& species = catalog.at(slot);
    const int phase = frames_++ % 5;
    const auto check = [&](bool ok) {
      if (!ok) throw std::runtime_error(species.id + " motion step " + std::to_string(phase));
    };
    auto& fight = run_.fight;
    if (phase == 0) {
      battle_->Reset();
      arena_->Hide();
      staging_node_ = (5 + slot * 3) % int(Map().config().nodes.size());
      static act::Encounter duel = act::ValleyEncounter("barlok");
      duel.name = species.name;
      duel.formation = {{species.id}};
      run_.encounter = &duel;
      run_.screen = S::Fight;
        // End-turn resolution writes damage back to the persistent player.
        // Each pose test is a fresh duel, independent of the catalog order.
        run_.player.hp = run_.player.max_hp;
      fight = act::BeginFight(run_.player, duel, 3);
      fight.hand.at(0) = {act::Card::Strike};
      auto& enemy = fight.foes.at(0);
      for (size_t n = 0; n < species.cycle.size() && act::Threat(fight, enemy) == 0; ++n)
        ++enemy.cursor;
      check(act::Threat(fight, enemy) > 0);
      Render();
      return;
    }
    if (phase == 2) battle_->Command(run_, BattleStage::kCard);
    if (phase == 4) battle_->Command(run_, BattleStage::kEnd);
    battle_dt_ = phase == 1 ? .90f : phase == 3 ? .54f : .18f;
    battle_->Advance(battle_dt_);
    Render();
    const int player = arena_->Cell(true, 0), foe = arena_->Cell(false, 0);
    if (phase == 1 || phase == 3) check(player < 8 && foe < 8);
    if (phase == 2) check(fight.played == 1 && player == 11 && foe == 17);
    if (phase == 4) check(fight.turn == 2 && player == 17 && foe == 11);
    if (phase != 3) {
      const auto name = "poses/" + species.id +
          (phase == 1 ? "-idle.png" : phase == 2 ? "-hurt.png" : "-attack.png");
      Capture(name.c_str());
    }
    return;
  }
  const int sample = frames_ / 2;
  const int count = sample % 3 + 1;
  staging_node_ = sample / 3;
  if (staging_node_ == int(Map().config().nodes.size())) {
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << "PASS " << sample << " 2D encounters, suspended exploration and target picking\n";
    result_ = 0;
    Director::getInstance()->end();
    return;
  }
  const auto& node = Map().config().nodes.at(staging_node_);
  auto require = [&](bool ok, const std::string& reason) {
    if (!ok) throw std::runtime_error(node.key + "/" + std::to_string(count) + ": " + reason);
  };
  if (frames_++ % 2 == 0) {
    battle_->Reset();
    world_->UpdateForLocation(staging_node_);
    ResetFeet(At(staging_node_));
    static const auto trio = [] {
      auto fight = act::ValleyEncounter("gate_guard");
      fight.formation.push_back({"VALLEY_SPIDER"});
      return fight;
    }();
    run_.encounter = count == 3 ? &trio : &act::ValleyEncounter(count == 1 ? "barlok" : "gate_guard");
    run_.fight = act::BeginFight(run_.player, *run_.encounter, 3);
    run_.screen = S::Fight;
    Render();
    return;
  }
  clock_ += 1.f;
  battle_->Advance(.85f);
  battle_->Advance(.15f);
  Render();
  require(arena_->Showing(int(profile_.kind), staging_node_) && battle_->HandReady(),
          "2D stage or hand did not settle");
  require(!pass_->isVisible() && !camera_->isVisible() && !screen_->isVisible(), "3D scene still active");
  require(hero_.distance(At(staging_node_)) < .001f, "presentation moved the pawn");
  for (int j = 0; j < count; ++j) {
    const auto center = battle_->EnemyCenter(j);
    require(center.x > kWidth * .5f && battle_->Hit(center) == BattleStage::kEnemy + j,
            "right-side target picking");
  }
  const int id = staging_node_ + 1;
  const std::string file = (id < 10 ? "0" : "") + std::to_string(id) + "-" +
                           std::to_string(count) + ".png";
  Capture(file.c_str());
}
}  // namespace market
