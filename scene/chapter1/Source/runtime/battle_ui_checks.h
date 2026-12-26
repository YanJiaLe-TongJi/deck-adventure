#pragma once

namespace market {
// Seed 3 in River Town. Exercise the real GLFW callbacks, including a drag to
// the second enemy. The late fixtures exercise ten cards, zero energy and the reward draft.
inline void ChunkChapterScene::CheckBattleUI() {
  auto& f = run_.fight;
  const auto need = [](bool ok, const char* why) {
    if (!ok) throw std::runtime_error(why);
  };
  const auto center = [&](int i) {
    const auto pose = hand::Fan(i, int(f.hand.size()));
    return Vec2(pose.x, pose.y);
  };
  ++frames_;
  const bool recording = fs::is_directory(checks_ / "frames");
  const auto shot = [&](const char* name) {
    if (!recording) Capture(name);
  };
  if (frames_ >= 88 && frames_ <= 99) {
    const float t = (frames_ - 88) / 11.f;
    Pointer(center(1).lerp({374, 210}, t), frames_ == 88, false);
  }
  if (frames_ >= 125 && frames_ <= 183) {
    const auto to = battle_->EnemyCenter(1);
    const float t = std::min(1.f, (frames_ - 125) / 32.f);
    Pointer(center(1).lerp(to, t), frames_ == 125, frames_ == 183);
  }
  switch (frames_) {
    case 1:
      need(run_.screen == S::Fight && f.hand.size() == 5, "Expected initial five cards");
      need(!battle_->Hit(center(2)), "Dealing card caught input");
      break;
    case 15:
      shot("01-draw.png");
      break;
    case 51:
      for (int i = 0; i < int(f.hand.size()); ++i)
        need(battle_->Hit(center(i)) == BattleStage::kCard + i, "Card centre missed");
      shot("02-ready.png");
      break;
    case 52:
      Pointer(center(2), false, false);
      break;
    case 75:
      shot("03-inspect.png");
      break;
    case 82:
      Pointer(center(2), true, false);
      Pointer({460, 115}, false, true);
      need(!f.played && f.hand.size() == 5, "Invalid drag played a card");
      break;
    case 84:
      Pointer(center(1), true, false);
      Pointer({370, 208}, false, false);
      need(f.played == 0 && f.block == 0, "Self card resolved during drag");
      Pointer(center(1), false, true);
      need(f.played == 0 && f.energy == 3 && f.hand.size() == 5, "Drag back must cancel self card");
      break;
    case 96:
      need(!f.played && !f.block, "Defend played while held");
      shot("12-self-drag.png");
      break;
    case 99:
      need(!f.played && f.energy == 3 && !f.block && f.discard.empty() && f.hand.size() == 5,
           "Self card resolved before mouse-up");
      break;
    case 102:
      Pointer({374, 210}, false, true);
      need(f.played == 1 && f.energy == 2 && f.block == 5 && f.discard.size() == 1 &&
               f.hand.size() == 4,
           "Release did not resolve Defend exactly once");
      break;
    case 108:
      shot("04-discard.png");
      break;
    case 122:
      shot("15-discard-flight.png");
      break;
    case 124:
      need(f.foes.size() == 2 && f.hand[1].kind == act::Card::Strike, "Unexpected drag fixture");
      check_to_ = f.foes[1].hp;
      break;
    case 148:
      shot("13-free-aim.png");
      break;
    case 165:
      need(f.played == 1 && f.foes[1].hp == check_to_, "Attack resolved before release");
      shot("05-aim.png");
      break;
    case 184:
      need(f.foes[1].hp < check_to_ && f.played == 2 && f.discard.size() == 2,
           "Drag failed to play once against the second enemy");
      break;
    case 213:
      Click({829, 61});
      need(f.turn == 2 && f.hand.size() == 5, "End turn did not draw five cards");
      break;
    case 225:
      shot("06-end-turn.png");
      break;
    case 248:
      shot("07-refill.png");
      break;
    case 290:
      shot("10-debuff.png");
      break;
    case 299:
      Press(Key::KEY_SPACE);
      Release(Key::KEY_SPACE);
      need(f.turn == 3, "Space failed to end turn");
      break;
    case 338:
      shot("08-shuffle.png");
      break;
    case 400:
      need(battle_->Hit(center(2)) == BattleStage::kCard + 2, "Reshuffled cards not playable");
      f.hand.insert(f.hand.end(), f.draw.begin(), f.draw.end());
      f.draw.clear();
      need(f.hand.size() == 10, "Expected ten-card fixture");
      battle_->Reset();
      break;
    case 469:
      for (int i = 0; i < 10; ++i)
        need(battle_->Hit(center(i)) == BattleStage::kCard + i, "Packed card hit test");
      shot("09-full.png");
      break;
    case 470:
      Pointer(center(9), true, false);
      Pointer({480, 260}, false, false);
      Press(Key::KEY_ESCAPE);
      Release(Key::KEY_ESCAPE);
      Pointer({480, 260}, false, true);
      need(f.hand.size() == 10 && !f.played, "Canceled drag changed the hand");
      Press(Key::KEY_0);
      Release(Key::KEY_0);
      need(f.played == 1 && f.hand.size() == 9, "Zero key did not play tenth card");
      break;
    case 494:
      // Exercise the rarer damage tiers with real modifiers after the input checks.
      f.foes[0].hp = f.foes[0].max_hp / 2;
      f.foes[0].cursor = 0;
      f.foes[0].strength = 0;
      f.foes[1].strength = 14;
      f.foes[1].cursor = 0;
      f.vulnerable = 0;
      battle_->CancelTarget();
      break;
    case 498:
      shot("11-heavy-intents.png");
      break;
    case 504:
      // A click must still work when there is no drag.
      f.hand[0] = act::Copy{act::Card::Defend};
      f.hand[1] = act::Copy{act::Card::Wound};
      f.hand[2] = act::Copy{act::Card::Thunderclap};
      f.hand[3] = act::Copy{act::Card::Strike};
      f.hand[4] = act::Copy{act::Card::Defend};
      f.energy = 2;
      f.block = 0;
      battle_->Reset();
      break;
    case 570:
      Pointer(center(1), true, false);
      Pointer({390, 205}, false, true);
      need(f.hand.size() == 9 && f.energy == 2, "Unplayable card dispatched");
      break;
    case 588:
      Pointer(center(2), true, false);
      Pointer({360, 230}, false, false);
      need(f.hand.size() == 9 && f.energy == 2, "Area attack consumed as self card");
      break;
    case 596:
      shot("14-area.png");
      break;
    case 597:
      Pointer({360, 230}, false, true);
      need(f.hand.size() == 8 && f.energy == 1, "Area attack did not resolve on release");
      break;
    case 621:
      Click(center(0));
      need(f.hand.size() == 7 && f.energy == 0 && f.block == 5, "Self click regression");
      break;
    case 638:
      need(f.hand[1].kind == act::Card::Strike, "Zero-energy fixture lost strike");
      check_to_ = f.foes[1].hp;
      Pointer(center(1), true, false);
      break;
    case 640:
      Pointer(battle_->EnemyCenter(1), false, false);
      break;
    case 658:
      need(battle_->AimingAt(1) && f.energy == 0, "No target preview at zero energy");
      shot("16-no-energy-target.png");
      break;
    case 666:
      Pointer(battle_->EnemyCenter(1), false, true);
      need(f.hand.size() == 7 && f.foes[1].hp == check_to_ && f.energy == 0,
           "Unaffordable strike dealt damage");
      break;
    case 679:
      shot("17-no-energy-return.png");
      break;
    case 688:
      Click(center(1));
      Pointer(battle_->EnemyCenter(1), false, false);
      break;
    case 695:
      need(battle_->AimingAt(1), "Click aiming blocked at zero energy");
      Click(battle_->EnemyCenter(1));
      need(f.hand.size() == 7 && f.foes[1].hp == check_to_, "Unaffordable click played strike");
      break;
    case 703:
      Pointer(center(2), true, false);
      Pointer({370, 230}, false, false);
      Pointer({370, 230}, false, true);
      need(f.hand.size() == 7 && f.block == 5 && f.energy == 0,
           "Unaffordable self card gave block");
      break;
    case 716: {
      using C = act::Card;
      using P = act::Potion;
      f.energy = 3;
      f.potions = run_.player.potions = {P::Fire, P::Block, P::Swift};
      f.foes[1].hp = f.foes[1].max_hp;
      f.foes[1].block = 0;
      f.draw = {{C::Strike},     {C::Defend},    {C::Pommel, true}, {C::Thunderclap}, {C::Strike},
                {C::Impervious}, {C::Shrug},     {C::Whirlwind},    {C::Anger},       {C::IronWave},
                {C::Bash},       {C::DemonForm}, {C::Bloodletting}};
      f.discard.clear();
      battle_->Reset();
      break;
    }
    case 776:
      Click({914, 61});
      need(battle_->PileContents().kind == combat_ui::Pile::Discard &&
               battle_->PileContents().cards.empty(),
           "Empty discard not inspectable");
      break;
    case 779:
      shot("20-empty-discard.png");
      break;
    case 780:
      Press(Key::KEY_ESCAPE);
      Release(Key::KEY_ESCAPE);
      need(!battle_->Inspecting(), "Escape failed to close empty pile");
      f.discard = {
          {act::Card::Defend}, {act::Card::Strike, true}, {act::Card::Wound}, {act::Card::Bash}};
      break;
    case 792: {
      const auto rng = f.rng.state;
      const auto run_rng = run_.rng.state;
      const auto before = act::Fingerprint(run_);
      Click({46, 61});
      need(battle_->PileContents().kind == combat_ui::Pile::Draw &&
               battle_->PileContents().cards.size() == 13,
           "Draw pile click failed");
      Press(Key::KEY_SPACE);
      Release(Key::KEY_SPACE);
      Press(Key::KEY_2);
      Release(Key::KEY_2);
      need(act::Fingerprint(run_) == before && f.rng.state == rng && run_.rng.state == run_rng,
           "Viewing pile mutated game or hotkeys leaked through");
      break;
    }
    case 804:
      shot("21-draw-pile.png");
      break;
    case 809:
      Pointer({480, 354}, false, false);
      break;
    case 831:
      shot("22-pile-focus.png");
      break;
    case 839:
      Click(combat_ui::Middle(combat_ui::kLater));
      need(battle_->PileContents().page == 1, "Pile next page");
      break;
    case 853:
      shot("23-pile-page.png");
      break;
    case 862: {
      Press(Key::KEY_LEFT_ARROW);
      Release(Key::KEY_LEFT_ARROW);
      need(battle_->PileContents().page == 0, "Pile previous key");
      auto* view = static_cast<GLViewImpl*>(Director::getInstance()->getOpenGLView());
      auto* window = view->getWindow();
      const auto wheel = glfwSetScrollCallback(window, nullptr);
      glfwSetScrollCallback(window, wheel);
      need(wheel != nullptr, "Missing native GLFW wheel callback");
      wheel(window, 0, -1);
      need(battle_->PileContents().page == 1, "Wheel down must advance the pile page");
      wheel(window, 0, 1);
      need(battle_->PileContents().page == 0, "Wheel up must return to the first page");
      Click(combat_ui::Middle(combat_ui::kReturn));
      need(!battle_->Inspecting(), "Close pile");
      break;
    }
    case 871:
      Click({914, 61});
      need(battle_->PileContents().kind == combat_ui::Pile::Discard &&
               battle_->PileContents().cards.size() == 4,
           "Discard pile click failed");
      for (int i = 0; i < 4; ++i)
        need(battle_->PileContents().cards[i].kind == f.discard[i].kind, "Discard order changed");
      break;
    case 895:
      shot("24-discard-pile.png");
      break;
    case 925:
      Click(combat_ui::Middle(combat_ui::kReturn));
      break;
    case 935:
      check_to_ = f.foes[1].hp;
      Click(combat_ui::Middle(combat_ui::PotionRect(0, 3)));
      need(battle_->Bottle().Open() && f.potions.size() == 3, "Potion used on first click");
      break;
    case 944:
      Click(battle_->EnemyCenter(0));
      need(battle_->Bottle().Target().id == 0, "Select first enemy");
      break;
    case 961:
      Click(battle_->EnemyCenter(1));
      need(battle_->Bottle().Target().id == 1 && f.foes[1].hp == check_to_ && f.potions.size() == 3,
           "Target selection consumed potion");
      break;
    case 967:
      shot("25-potion-target.png");
      break;
    case 973:
      Press(Key::KEY_ENTER);
      Release(Key::KEY_ENTER);
      Click(combat_ui::Middle(combat_ui::kCancel));
      need(!battle_->Inspecting() && f.potions.size() == 3 && f.foes[1].hp == check_to_,
           "Cancel potion");
      break;
    case 981:
      Click(combat_ui::Middle(combat_ui::PotionRect(0, 3)));
      break;
    case 987:
      Click(battle_->EnemyCenter(1));
      break;
    case 1004:
      Click(combat_ui::Middle(combat_ui::kConfirm));
      need(f.potions.size() == 2 && run_.player.potions.size() == 2 &&
               f.foes[1].hp == check_to_ - 20 && !battle_->Inspecting(),
           "Fire potion did not commit to the selected enemy");
      battle_->Command(run_, BattleStage::kUsePotion);
      need(f.potions.size() == 2, "Confirmation double-spent a potion");
      break;
    case 1014:
      battle_->SetPotionParty(
          {[](act::Potion) { return std::vector<combat_ui::PotionParty::Ally>{{72, "测试队友"}}; },
           [this](act::Run&, const combat_ui::PotionUse& use) {
             check_to_ = use.target.id;
             return false;  // Rejected remote request must not become a local drink.
           }});
      Click(combat_ui::Middle(combat_ui::PotionRect(0, 2)));
      break;
    case 1019:
      Click(combat_ui::Middle(combat_ui::kRight));
      need(battle_->Bottle().Target().kind == combat_ui::Recipient::Ally, "Party target picker");
      break;
    case 1025:
      shot("26-party-hook.png");
      break;
    case 1030:
      Click(combat_ui::Middle(combat_ui::kConfirm));
      need(check_to_ == 72 && f.potions.size() == 2 && f.block == 5,
           "Party rejection consumed block");
      battle_->SetPotionParty({});
      break;
    case 1036:
      Click(combat_ui::Middle(combat_ui::PotionRect(0, 2)));
      need(battle_->Bottle().Count() == 1 && f.block == 5,
           "Local potion applied before confirmation");
      break;
    case 1053:
      shot("27-potion-self.png");
      break;
    case 1067:
      Click(combat_ui::Middle(combat_ui::kConfirm));
      need(f.potions.size() == 1 && f.block == 17, "Block potion not confirmed exactly once");
      break;
    case 1085:
      Click(combat_ui::Middle(combat_ui::PotionRect(0, 1)));
      need(f.hand.size() == 7, "Swift potion drew before confirmation");
      break;
    case 1102:
      Click(combat_ui::Middle(combat_ui::kConfirm));
      need(f.hand.size() == 10 && f.potions.empty() && f.draw.size() == 10 &&
               f.hand[7].kind == act::Card::Bloodletting &&
               f.hand[8].kind == act::Card::DemonForm && f.hand[9].kind == act::Card::Bash,
           "Viewing pile changed subsequent draws");
      break;
    case 1118:
      shot("28-swift-flight.png");
      break;
    case 1156:
      // Finish through the real victory and loot logic without changing the run RNG.
      f.energy = 3;
      for (auto& foe : f.foes)
        if (foe.Alive()) {
          foe.hp = 1;
          foe.block = 0;
        }
      f.hand[1] = act::Copy{act::Card::Thunderclap};
      battle_->Reset();
      break;
    case 1218:
      Click(center(1));
      need(run_.screen == S::Reward && run_.offer.size() == 3, "Reward screen missing");
      break;
    case 1254:
      for (int i = 0; i < 3; ++i)
        need(battle_->Hit({rewards::Center(i, 3), rewards::kRow}) == BattleStage::kChoice + i,
             "Reward card hit test failed");
      need(battle_->Hit({480, 56}) == BattleStage::kChoice + 3, "Reward skip hit test");
      shot("18-card-reward.png");
      break;
    case 1262:
      Pointer({480, rewards::kRow}, false, false);
      break;
    case 1293:
      shot("19-reward-hover.png");
      break;
    case 1328: {
      const auto old_size = run_.player.deck.size();
      const auto offered = run_.offer[1];
      const auto upgraded = run_.upgrades[1];
      const int gold = run_.player.gold;
      Click(recording ? Vec2(480, 56) : Vec2(480, rewards::kRow));
      need(run_.screen == S::Map && run_.player.gold == gold &&
               run_.player.deck.size() == old_size + (recording ? 0 : 1),
           "Reward or skip settlement");
      if (!recording)
        need(run_.player.deck.back().kind == offered && run_.player.deck.back().plus == upgraded,
             "Wrong reward card added");
      break;
    }
    case 1334:
      std::ofstream(checks_ / "verification.txt", std::ios::app)
          << "PASS deal, inspect, drag back, self on release, no early play, area cards, "
             "target lock and no spending at zero energy, discard, end turn, refill, shuffle, "
             "piles, true order, potion confirmation, cancel, ally dispatch, ten cards, mouse "
             "reward "
          << (recording ? "skip" : "pick") << "\n";
      result_ = 0;
      Director::getInstance()->end();
      return;
  }
  // Keep test setup and the mock party out of the recorded single-player clips.
  if (recording && frames_ % 2 == 1) {
    int frame = -1;
    if (frames_ < 400)
      frame = frames_ / 2;
    else if (frames_ >= 789 && frames_ < 1013)
      frame = 200 + (frames_ - 789) / 2;
    else if (frames_ >= 1035 && frames_ < 1155)
      frame = 312 + (frames_ - 1035) / 2;
    if (frame >= 0) {
      const auto file = "frames/" + std::to_string(frame) + ".png";
      Capture(file.c_str());
    }
  }
}
}  // namespace market
