#pragma once

#include <iomanip>
#include <sstream>

// Native acceptance runs in the actual scene. Only fixture placement and
// settling prior encounters are scripted. Every checked crossing is driven
// by the interactive key, mouse, map, navigation and fade paths.
namespace market {
// Freeze the furnace, lights, actor, camera and all other machines.
// Opaque motion must change both color and depth. The additive strike and
// its spill light must change color with byte-identical depth.
inline void ChunkChapterScene::CheckForgeKinetics() {
  std::ofstream log(checks_ / "verification.txt", std::ios::app);
  const auto& rig = world_->Mechanisms();
  auto* fx = world_->Atmosphere();
  const auto finish = [&] {
    result_ = 0;
    Director::getInstance()->end();
  };
  if (forge_phase_ == 0) {
    const auto props = kinetic::Load("Assets");
    if (props.size() != rig.Count() || (!props.empty() && !rig.Triangles()))
      throw std::runtime_error("Incomplete kinetic upload");
    for (size_t i = 0; i < props.size(); ++i) {
      if (props[i].id != rig.At(i).id) throw std::runtime_error("Kinetic upload mismatch");
      log << "loaded " << props[i].id << " chunk=" << props[i].chunk << '\n';
    }
    PlaceForgeFixture(5);
    if (!Move(1) || motion_.empty()) throw std::runtime_error("Missing 06 stair approach");
    // Exercise the real queued route, including the turns between flights.
    const float middle = (At(5).y + At(1).y) * .5f;
    float length = 0, peak = 0;
    int frames = 0;
    while (!motion_.empty() && hero_.y < middle && ++frames < 1800) {
      const Vec3 before = hero_;
      Advance(1.f / 60);
      const float d = hero_.distance(before);
      peak = std::max(peak, d * 60);
      length += d;
      footwork_.Track(hero_.y, 1.f / 60);
      rig_.Update(hero_, 1.f / 60);
    }
    if (hero_.y < middle || peak > kWalkSpeed + .002f || rig_.Pose().yaw != 0 ||
        rig_.Pose().pitch != 24)
      throw std::runtime_error("Stair speed or camera regression");
    log << "PASS 06->02 first half rise, frames=" << frames << " length=" << length
        << " peak_mps=" << peak << " yaw=0 pitch=24\n";
    ++forge_phase_;
    Capture("06-west-iron-stair.png");
    return;
  }
  if (forge_phase_ == 1) {
    while (!motion_.empty()) Advance(.1f);
    if (!rig.Count()) {
      log << "PASS legacy package without kinetic props\n";
      finish();
      return;
    }
    forge_phase_ = 2;
  }
  static constexpr int nodes[] = {8, 10, 21, 9};
  static constexpr const char* names[] = {"09-cogwheel", "11-pendulum", "22-crystal", "10-hammer"};
  const int node = nodes[forge_index_];
  const auto& key = Map().config().nodes[node].key;
  const std::string name = names[forge_index_];
  const kinetic::Prop* hammer = nullptr;
  for (size_t i = 0; i < rig.Count(); ++i) {
    const auto& part = rig.At(i);
    if (part.node == key && part.motion == kinetic::Motion::Hammer && part.spark)
      hammer = &part;
  }
  switch (forge_phase_) {
    case 2:
      PlaceForgeFixture(node);
      kinetic_probe_ = KineticRig::Probe{key, 0};
      fx->EnableImpacts(false);
      Capture((name + "-0.0.png").c_str());
      break;
    case 3:
      probe_world_ = ReadWorld();
      kinetic_probe_->clock = .8;
      Capture((name + "-0.8.png").c_str());
      break;
    case 4: {
      const auto after = ReadWorld();
      if (after.empty() || after.size() != probe_world_.size())
        throw std::runtime_error("Missing mechanism FBO");
      size_t color = 0, depth = 0;
      for (size_t i = 0; i < after.size(); i += 4) {
        const auto* p = &probe_world_[i];
        const auto* q = &after[i];
        if (std::abs(int(p[0]) - q[0]) + std::abs(int(p[1]) - q[1]) +
                std::abs(int(p[2]) - q[2]) > 11)
          ++color;
        if (p[3] != q[3]) {
          ++depth;
          const float front = std::min(p[3], q[3]) * profile_.depth_range / 255.f;
          if (std::abs(front - rig_.Pose().distance) > 13.f)
            throw std::runtime_error("Invalid moving surface depth at " + name);
        }
      }
      log << name << " t=0/0.8 isolated_rgb=" << color << " changed_depth=" << depth << '\n';
      if (color < 100 || depth < 25) throw std::runtime_error("Stationary geometry at " + name);
      if (node != 9) {
        ++forge_index_;
        forge_phase_ = 2;
        return;
      }
      if (!hammer) throw std::runtime_error("Missing hammer emitter");
      const double hit = kinetic::kContact - hammer->phase;
      kinetic_probe_->clock = (hit + std::ceil(.8 / hammer->period - hit)) * hammer->period;
      log << "contact_sec=" << kinetic_probe_->clock << " particles=" << kinetic::kSparks << '\n';
      kinetic_probe_->clock += .055;
      Render();
      break;
    }
    case 5:
      probe_world_ = ReadWorld();
      fx->EnableImpacts(true);
      Capture("10-hammer-flash.png");
      break;
    case 6: {
      const auto flash = DifferentPixels(probe_world_, ReadWorld());
      if (!flash || fx->StrikeLight().w <= 0) throw std::runtime_error("Missing impact light");
      log << "PASS flash_rgb=" << flash << " alpha_changed=0\n";
      kinetic_probe_->clock += .16;
      fx->EnableImpacts(false);
      Render();
      break;
    }
    case 7:
      probe_world_ = ReadWorld();
      fx->EnableImpacts(true);
      Capture("10-hammer-sparks.png");
      break;
    case 8: {
      const auto sparks = DifferentPixels(probe_world_, ReadWorld());
      if (sparks < 10 || fx->StrikeLight().w != 0) throw std::runtime_error("Missing strike sparks");
      log << "PASS sparks_rgb=" << sparks << " alpha_changed=0 flash_expired=1\n";
      finish();
      return;
    }
  }
  ++forge_phase_;
}

// Read the real world FBO on successive frames. Keep even the opaque
// cutout sprites frozen while varying the two translucent batches alone.
inline void ChunkChapterScene::CheckForgeAtmosphere() {
  static constexpr int stops[] = {1, 5, 8, 9, 11, 14, 15, 17, 19, 20, 22, 24, 25, 26};
  static constexpr float delay = .72f;
  auto* fx = world_->Atmosphere();
  if (!fx || fx->LivePads() != 3 || fx->Embers() < 160 || fx->Plumes() < 5 ||
      !world_->RendererState().FireCards())
    throw std::runtime_error("Missing forge fire, vents or live gates");
  if (forge_index_ == std::size(stops)) {
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << "PASS atmosphere stops=" << forge_index_ << " alpha_changed=0\n";
    result_ = 0;
    Director::getInstance()->end();
    return;
  }
  const int id = stops[forge_index_];
  const auto name =
      (id < 10 ? "0" : "") + std::to_string(id) + "-" + Map().config().nodes.at(id - 1).key;
  if (forge_phase_ == 0) {
    capture_node_ = id - 1;
    clock_ = 2.f;
    ResetFeet(At(capture_node_));
    world_->UpdateForLocation(capture_node_);
    RefreshHud();
    fx->setVisible(false);
    Render();
  } else if (forge_phase_ == 1) {
    probe_world_ = ReadWorld();
    fx->setVisible(true);
    Capture((name + "-a.png").c_str());
  } else if (forge_phase_ == 2) {
    auto lit = ReadWorld();
    const auto visible = DifferentPixels(probe_world_, lit);
    if (visible < 200 || world_->RendererState().ActiveLights() != 24)
      throw std::runtime_error("Missing practicals or visible atmosphere at " + name);
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << name << " pixels=" << lit.size() / 4 << " fx_rgb=" << visible;
    probe_world_ = std::move(lit);
    const auto pose = rig_.Pose();
    fx->Sync(pose, pose.target + pose.Back() * pose.distance, hero_, clock_ + delay, {});
  } else if (forge_phase_ == 3) {
    const auto moving = DifferentPixels(probe_world_, ReadWorld());
    if (moving < 150) throw std::runtime_error("Stationary effects at " + name);
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << " moving_rgb=" << moving << " alpha_changed=0\n";
    // Advance the whole scene for the second public screenshot.
    clock_ += delay;
    Capture((name + "-b.png").c_str());
    if (id == 8 || id == 17 || id == 20 || id >= 24) {
      ++forge_phase_;
      return;
    }
    ++forge_index_;
    forge_phase_ = 0;
    return;
  } else if (forge_phase_ == 6) {
    // Reach the island through the scenic graph, then actually step out
    // from under the canopy. Keep the follow lens and the player HUD.
    PlaceForgeFixture(id - 1);
    Press(Key::KEY_S);
    for (int i = 0; i < 12; ++i) WalkManual(1.f / 30);
    Release(Key::KEY_S);
    if (!AtVault() || OnPad() || hero_.distance(At(id - 1)) < 1.8f)
      throw std::runtime_error("Vault lookout is not reachable");
    ResetFeet(hero_);
    Press(Key::KEY_R);
    for (int i = 0; i < 30; ++i) UpdateVaultLook(1.f / 30);
    if (vault_look_ != 1) throw std::runtime_error("R did not raise the vault camera");
    clock_ += 1;
    Capture((name + "-overlook.png").c_str());
  } else if (forge_phase_ == 7) {
    perf_reference_ = ReadWorld();
    size_t hot = 0;
    for (size_t i = 0; i + 3 < perf_reference_.size(); i += 4) {
      const auto* p = &perf_reference_[i];
      // Near basket flames and the sky cannot pass for magma on the floor.
      if (p[0] >= 200 && p[2] < 100 && p[3] * profile_.depth_range / 255.f > 49.f) ++hot;
    }
    if (hot < perf_reference_.size() / 400 || !hot)
      throw std::runtime_error("No luminous pool below the vault");
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << "vault overlook deep_hot_pixels=" << hot << " foot_offset=" << hero_.distance(At(id - 1))
        << '\n';
    Render();
    world_->ShowAllForComparison();
    pass_->ProbeCoverage(true);
  } else if (forge_phase_ == 8) {
    VerifyCoverage("vault overlook");
    clock_ += delay;
    Capture((name + "-overlook-b.png").c_str());
  } else if (forge_phase_ == 9) {
    Press(Key::KEY_Q);
    Release(Key::KEY_Q);
    rig_.Update(hero_, 1.f);
    if (rig_.Pose().yaw > -29.f) throw std::runtime_error("Vault manual yaw unavailable");
    Release(Key::KEY_R);
    for (int i = 0; i < 30; ++i) {
      UpdateVaultLook(1.f / 30);
      rig_.Update(hero_, 1.f / 30);
    }
    if (vault_look_ != 0 || std::abs(rig_.Pose().yaw) > .01f || rig_.Pose().pitch != 24)
      throw std::runtime_error("Vault camera did not return to front");
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << "PASS vault overlook R press/release, culled and full scene RGBA identical\n";
    ++forge_index_;
    forge_phase_ = 0;
    return;
  } else {
    const bool left = forge_phase_ == 4;
    rig_.Turn(left ? -1 : 2);
    ResetFeet(At(capture_node_));
    Capture((name + (left ? "-left.png" : "-right.png")).c_str());
    if (!left) {
      rig_.Turn(-1);
      if (id == 26) {
        ++forge_phase_;
        return;
      }
      ++forge_index_;
      forge_phase_ = 0;
      return;
    }
  }
  ++forge_phase_;
}

// Independent reference run. No encounter shortcuts, warps, or direct writes to the scene's run.
inline void ChunkChapterScene::CheckForgeCampaign() {
  const auto need = [&](bool ok, const char* reason) {
    if (!ok)
      throw std::runtime_error("Forge campaign step " + std::to_string(campaign_steps_) + " at " +
                               std::to_string(Map().current() + 1) + ": " + reason);
  };
  need(++frames_ < 5000 && campaign_steps_ < 500, "campaign timeout");
  if (frames_ < 6 || !motion_.empty() || portal_.Active() || pending_portal_) return;
  if (!campaign_reference_)
    campaign_reference_ =
        std::make_unique<act::Run>(act::StartValley(run_.seed, 0, profile_.Map()));
  auto& expected = *campaign_reference_;
  need(battle_ && !Map().scenic_roam(), "expected a combat session");
  need(act::Fingerprint(run_) == act::Fingerprint(expected), "reference playthrough mismatch");
  need(run_.screen != S::Lost, "test party was defeated");
  if (run_.stage != 1) {
    need(run_.stage == 2 && saw_vault_ && saw_boss_ && saw_fight_, "incomplete chapter");
    if (!std::exchange(saw_victory_, true)) {
      Capture("04-victory.png");
      return;
    }
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << "PASS chapter opening, real battles/rewards, 05 -> 26, boss and chapter victory"
        << " seed=" << run_.seed << " commands=" << campaign_steps_ << " hp=" << run_.player.hp
        << " fingerprint=" << std::hex << act::Fingerprint(run_) << '\n';
    result_ = 0;
    Director::getInstance()->end();
    return;
  }
  if (Map().current() == 25 && !std::exchange(saw_vault_, true)) {
    need(OnPad() || run_.screen != S::Map, "missed vault rune");
    Capture("02-vault.png");
    return;
  }
  if (run_.screen == S::Fight) {
    need(!hud_->isVisible(), "exploration HUD visible through encounter");
    if (run_.encounter->rank == act::Rank::Boss && !std::exchange(saw_boss_, true)) {
      Capture("03-boss.png");
      return;
    }
    if (!std::exchange(saw_fight_, true)) {
      Capture("01-fight.png");
      return;
    }
  }
  using I = act::Input;
  auto action = act::Recommend(expected);
  if (OnMap() && !saw_vault_) {
    constexpr int source = 4, vault = 25;
    const auto path = Map().ShortestPath(Map().current(), source);
    need(Map().current() == source || path.size() > 1, "could not reach vault entrance");
    action = {I::Route, Map().current() == source ? vault : path[1]};
  }
  need(act::Execute(expected, action), "invalid reference action");
  ++campaign_steps_;
  CampaignCommand(action);
}
inline void ChunkChapterScene::CampaignCommand(act::Input action) {
  using I = act::Input;
  const auto command = [&](int cmd) { Choose("!" + std::to_string(cmd)); };
  switch (action.type) {
    case I::Route:
      Choose(Map().config().nodes.at(action.index).key);
      break;
    case I::Cast:
      command(BattleStage::kCard + action.index);
      if (action.target >= 0 && run_.screen == S::Fight)
        command(BattleStage::kEnemy + action.target);
      break;
    case I::EndTurn:
      Press(Key::KEY_ENTER);
      Release(Key::KEY_ENTER);
      break;
    case I::Drink:
      if (action.target >= 0) command(BattleStage::kEnemy + action.target);
      command(BattleStage::kPotion + action.index);
      command(BattleStage::kUsePotion);
      break;
    case I::Option:
      command(BattleStage::kChoice + action.index);
      break;
    default:
      throw std::runtime_error("Unknown scene action");
  }
}

inline void ChunkChapterScene::PlaceForgeFixture(int to) {
  const auto path = Map().ShortestPath(Map().current(), to);
  if (path.empty()) throw std::runtime_error("No route to forge fixture " + std::to_string(to + 1));
  for (size_t i = 1; i < path.size(); ++i) {
    if (!act::Travel(run_, path[i])) throw std::runtime_error("Forge fixture travel failed");
    if (run_.screen == S::Fight) run_.exploration->ResolveBattle(true);
    if (run_.screen == S::Event) run_.exploration->ResolveEvent();
    run_.screen = S::Map;
  }
  run_.exploration->TakeEvents();
  world_->UpdateForLocation(to);
  ResetFeet(At(to));
  RefreshHud();
}

// Reuse the town's --capture-walk interface. Fixed 30 Hz so image encoding
// time cannot change a flame, the portal cut or the speed of the smoke.
inline void ChunkChapterScene::CaptureForgeReel() {
  constexpr int stops[] = {1, 8, 20, 17, 24, 25, 11, 5};
  constexpr int length = 90;
  constexpr int transfer = (int(std::size(stops)) - 1) * length;
  if (frames_ == transfer + 270) {
    if (!AtVault() || portal_.Active() || vault_look_ != 0)
      throw std::runtime_error("Reel missed vault");
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << "PASS scenic reel frames=" << frames_ << " fps=30 portal=05->26 overlook=R\n";
    result_ = 0;
    Director::getInstance()->end();
    return;
  }
  if (frames_ <= transfer && frames_ % length == 0) {
    const int node = stops[frames_ / length] - 1;
    if (node != Map().current()) PlaceForgeFixture(node);
    if (frames_ == transfer) {
      const auto& pad = world_->Streaming().Manifest().portal_pads.at(node);
      ResetFeet(wartable::Vec(travel::PadFoot(world_->Navigation(), node, pad).value()));
    }
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << "frame=" << frames_ << " node=" << node + 1 << '\n';
  }
  if (frames_ == transfer + 60) {
    Press(Key::KEY_E);
    Release(Key::KEY_E);
  }
  if (frames_ == transfer + 105) Press(Key::KEY_S);
  if (frames_ == transfer + 117) Release(Key::KEY_S);
  if (frames_ == transfer + 129) Press(Key::KEY_R);
  if (frames_ == transfer + 234) {
    if (vault_look_ != 1 || OnPad()) throw std::runtime_error("Reel missed vault lookout");
    Release(Key::KEY_R);
  }
  std::ostringstream name;
  name << "forge-" << std::setw(4) << std::setfill('0') << frames_++ << ".png";
  Capture(name.str().c_str());
}

inline void ChunkChapterScene::CheckForge() {
  const auto need = [&](bool ok, const std::string& what) {
    if (!ok)
      throw std::runtime_error("Forge check " + std::to_string(forge_index_) + " phase " +
                               std::to_string(forge_phase_) + ": " + what);
  };
  need(++frames_ < 3600, "timed out");
  if (frames_ < 6) return;
  const auto& manifest = world_->Streaming().Manifest();
  const auto& pads = manifest.portal_pads;
  const auto& nav = world_->Navigation();
  const auto scenic = Map().scenic_roam();
  const auto& c = Map().config();
  const auto tap = [&](Key k) {
    Press(k);
    Release(k);
  };
  if (forge_phase_ == 0) {
    need(c.nodes.size() == 26 && pads.size() == 3 && world_->UsesRealAssets(),
         "authored geometry and pads");
    need(world_->RendererState().ActiveLights() == 24 && world_->RendererState().HasFloorAO() &&
             world_->RendererState().AuthoredLights() &&
             world_->RendererState().ShadowPixels() > 10000,
         "shadow, AO or practical lights");
    need(scenic == !bool(battle_), "travel mode");
    need(world_->Atmosphere() && (!scenic || world_->Atmosphere()->LivePads() == 3),
         "missing live portal altars");
    for (size_t i = 0; i < c.edges.size(); ++i) {
      const auto& edge = c.edges[i];
      if (!edge.IsTeleport() || Map().blocked()[i]) continue;
      need(!edge.directed && nav.Boundary(int(i), false).half_width == 0, "teleport boundary");
      for (const auto from : {edge.from, edge.to}) {
        const int to = from == edge.from ? edge.to : edge.from;
        if (!scenic && !forge_cases_.empty()) continue;
        const auto path = Map().ShortestPath(Map().current(), from);
        if (path.empty() || std::find(path.begin(), path.end(), c.boss) != path.end()) continue;
        const auto input = !scenic && from != 25         ? ForgeInput::FlatMap
                           : from != 25 && from % 2 != 0 ? ForgeInput::Button
                                                         : ForgeInput::Key;
        forge_cases_.push_back({from, to, input});
      }
    }
    need(!forge_cases_.empty() && (!scenic || forge_cases_.size() == 4), "no open teleport");
    if (scenic) {
      forge_cases_.push_back({25, 4, ForgeInput::Button});
      forge_cases_.push_back({4, 25, ForgeInput::FlatMap});
      forge_cases_.push_back({4, 25, ForgeInput::Desk});
    }
    Capture("00-entrance.png");
    forge_phase_ = 1;
    return;
  }
  if (forge_phase_ == 1) {
    tap(Key::KEY_M);
    desk_->Skip();
    need(desk_->Visible() && desk_->Forge() && !desk_->Cold(), "wrong table theme");
    need(desk_->WeatherCount() ==
             wartable::kEmberCount + wartable::kSparkCount + wartable::kAshCount,
         "missing embers, sparks or ash");
    if (external_table_) {
      need(desk_->IndependentMiniatures() == 26 && desk_->TexturedMiniatures() == 26 &&
               desk_->AuthoredPositions() == 26 && desk_->UsesScrollArt(),
           "incomplete v6 table");
      for (auto zone : Map().selected_zones())
        need(desk_->UsesDisasterArt(zone), "missing industrial wreck");
    }
    need(!scenic || (desk_->PortalCount() == 2 && desk_->CartCount()==2), "wrong number of portal arcs");
    const size_t builds = desk_->FogBuilds();
    desk_->Prepare(Here(), &run_);
    need(builds == desk_->FogBuilds(), "identical view rebuilt the fog stencil");
    forge_phase_ = 2;
    return;
  }
  if (forge_phase_ == 2) {
    if (desk_->WeatherTime() < .6f) return;
    if (scenic && external_table_)
      need(desk_->OtherPortalClearance(25) > .16f, "unrelated arc over vault at 70 degrees");
    Capture(scenic ? "01-war-table.png" : "01-combat-table.png");
    forge_phase_ = scenic ? 11 : 3;
    return;
  }
  if (forge_phase_ == 11) {
    tap(Key::KEY_R);
    forge_phase_ = 12;
    return;
  }
  if (forge_phase_ == 12) {
    if (desk_->Angle() > 45.001f) return;
    if (external_table_)
      need(desk_->OtherPortalClearance(25) > .16f, "unrelated arc over vault at 45 degrees");
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << "PASS angled and high desk views, 45 degree vault clearance="
        << desk_->OtherPortalClearance(25) << "m\n";
    Capture("01b-war-table-tilted.png");
    forge_phase_ = 3;
    return;
  }
  if (forge_phase_ == 7 && !scenic && run_.seed == 15) {
    // V6 seed 15 leaves 14 connected to the vault, with 05 and 19 closed.
    run_ = act::StartValley(run_.seed, 0, profile_.Map());
    PlaceForgeFixture(25);
    need(travel::Exits(Map()) == std::vector<int>{13} && OnPad(), "vault single exit");
    Render();
    need(portal_buttons_.size()==1 && portal_buttons_.front().first==c.nodes[13].key &&
             SealedAltar().find(c.nodes[4].name)!=std::string::npos,"blocked vault destination");
    const auto before=act::Fingerprint(run_);
    need(!Move(4) && act::Fingerprint(run_)==before && world_->Atmosphere()->LivePads()==2,
         "sealed altar still offered");
    Capture("06-single-exit.png");
    forge_phase_=8;
    return;
  }
  if (forge_phase_==8) {
    run_=act::StartValley(run_.seed,0,profile_.Map());
    PlaceForgeFixture(7);
    ResetFeet(wartable::Vec(world_->Carts().Rails().At(7)->Dock(7)));
    Render();
    need(!OnPad() && LocalAction().find("停运")!=std::string::npos,"sealed cart offered");
    const auto original=act::Fingerprint(run_);
    tap(Key::KEY_E);
    need(!Move(18) && motion_.empty() && original==act::Fingerprint(run_),"sealed cart consumed AP");
    std::ofstream(checks_/"verification.txt",std::ios::app)
        << "PASS 26 -> 14 single exit, 26 -> 05 and 08 -> 19 sealed with reason, no charge\n";
    Capture("07-sealed-station.png");
    forge_phase_=9;
    return;
  }
  if (forge_phase_ == 7 || forge_phase_ == 9) {
    if (capture_pending_) return;
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << "PASS forge v6, 26 miniatures, industrial weather, fog cache, " << forge_cases_.size()
        << " transfers, mode=" << (scenic ? "scenic" : "combat") << '\n';
    result_ = 0;
    Director::getInstance()->end();
    return;
  }
  const auto& f = forge_cases_.at(forge_index_);
  const bool quick = f.input == ForgeInput::Desk;
  const bool keypress = f.input == ForgeInput::Key;
  const bool flat = f.input == ForgeInput::FlatMap;
  if (forge_phase_ == 10) {
    need(Map().current() == f.from && Map().remaining_ap() == check_ap_ && pending_portal_ &&
             world_->Pinned(f.from) && world_->Pinned(f.to),
         "approach changed campaign");
    const auto support = nav.Bake().At(wartable::Pos(hero_));
    need(support && std::abs(support->height - hero_.y) < .003f, "approach lost ground");
    if (!portal_.Active()) return;
    need(travel::Within(pads.at(f.from), wartable::Pos(hero_)), "flat map skipped pad");
    forge_frames_ = 0;
    forge_phase_ = 5;
    return;
  }
  if (forge_phase_ == 3) {
    desk_->Close();
    PlaceForgeFixture(f.from);
    if (flat) {
      check_ap_ = Map().remaining_ap();
      need(!OnPad(), "workshop should be away from pad");
      tap(Key::KEY_TAB);
      Click({872, 467});
      const auto destination = FlatPoint(f.to);
      need(flat_map_ && Hit(destination) == c.nodes[f.to].key, "cannot pick portal in flat view");
      Click(destination);
      need(pending_portal_ && !motion_.empty() && !portal_.Active() &&
               Map().remaining_ap() == check_ap_,
           "map click must start physical approach");
      forge_phase_ = 10;
      return;
    }
    const auto foot = travel::PadFoot(nav, f.from, pads.at(f.from));
    need(bool(foot), "no standing support on source");
    // Enter across the baked surface. Exercise the real local step and the
    // physical pad trigger even when the workshop pin is several metres away.
    const auto path = nav.Path(f.from, f.from, wartable::Pos(hero_), *foot);
    need(!path.empty(), "pad inaccessible");
    const bool off_center = keypress && f.from == 4;
    for (auto p : path) {
      const auto start = hero_;
      const auto end = wartable::Vec(p);
      const int n = std::max(1, int(std::ceil(start.distance(end) / world_->MaxStride())));
      for (int i = 1; i <= n; ++i) {
        need(WalkStep(start.lerp(end, float(i) / n)), "manual pad approach failed");
        if (off_center && OnPad()) break;
      }
      if (off_center && OnPad()) break;
    }
    ResetFeet(hero_);
    need(OnPad() && Map().current() == f.from, "not on pad");
    Render();
    const auto exits = travel::Exits(Map());
    need(portal_hud_->isVisible() && portal_buttons_.size() == exits.size(),
         "missing portal prompt");
    if (scenic && f.from == 25) need(exits.size() == 2, "vault must expose both exits");
    const auto name = "pad-" + std::to_string(f.from + 1) + ".png";
    Capture(name.c_str());
    forge_phase_ = 4;
    return;
  }
  if (forge_phase_ == 4) {
    const auto exits = travel::Exits(Map());
    const auto found = std::find(exits.begin(), exits.end(), f.to);
    need(found != exits.end(), "exit not offered");
    const size_t index = size_t(found - exits.begin());
    const auto& key = c.nodes[f.to].key;
    check_ap_ = Map().remaining_ap();
    if (quick) {
      tap(Key::KEY_M);
      desk_->Skip();
      if (!desk_->QuickMove()) tap(Key::KEY_F);
      need(desk_->QuickMove(), "F did not enable fast travel");
      const auto p = desk_->Pin(key);
      desk_->Hover(p);
      need(desk_->Hit(p) == key, "cannot pick teleport landmark");
      Click(p);
    } else if (!keypress) {
      const auto& button = portal_buttons_.at(index);
      const auto point = Vec2(button.second.getMidX(), button.second.getMidY());
      need(Hit(point) == key, "button does not match target");
      Click(point);
    } else {
      if (exits.size() > 1) {
        tap(Key::KEY_E);
        need(!pending_portal_ && !portal_.Active(), "vault E skipped choice");
      }
      forge_key_ = exits.size() > 1 ? (index ? Key::KEY_2 : Key::KEY_1) : Key::KEY_E;
      Press(forge_key_);
    }
    need(pending_portal_ && pending_portal_->to == f.to && portal_.Active(),
         "input did not start fade");
    need(world_->Pinned(f.from) && world_->Pinned(f.to), "endpoints not warmed");
    if (scenic && f.to == 25)
      need(world_->Pinned(4) && world_->Pinned(13), "vault exits not warmed");
    forge_frames_ = 0;
    forge_phase_ = 5;
    return;
  }
  if (forge_phase_ == 5) {
    ++forge_frames_;
    if (!portal_.Arriving()) {
      need(Map().current() == f.from && Map().remaining_ap() == check_ap_ &&
               world_->Pinned(f.from) && world_->Pinned(f.to),
           "early commit or pin released");
      if (forge_frames_ == 5 && forge_index_ == 0) Capture("02-rune-charge.png");
      return;
    }
    need(forge_frames_ == 15 && curtain_->getOpacity() == 255 && portal_.Cover() == 1,
         "cut must be opaque at 0.25 s");
    const auto foot = travel::PadFoot(nav, f.to, pads.at(f.to));
    need(Map().current() == f.to && Map().remaining_ap() == check_ap_ - int(!scenic) && foot &&
             hero_.distance(wartable::Vec(*foot)) < .002f,
         "wrong AP, node or landing");
    const auto pose = rig_.Pose();
    need(pose.target.distance(hero_ + Vec3(0, 1.35f, 0)) < .003f &&
             std::abs(pass_->FocusOffset() - CanyonCameraRig::FocusOffset(pose, hero_)) < .005f,
         "camera/focus carried over");
    need(!pending_portal_ && !Move(f.from), "second commit on cut");
    if (quick) need(desk_->Visible() && desk_->Hopping(), "F did not animate the piece");
    if (forge_index_ == 0) Capture("03-covered-cut.png");
    forge_phase_ = 6;
    return;
  }
  if (forge_phase_ == 6) {
    if (portal_.Active() || desk_->Hopping()) return;
    need(Map().current() == f.to && Map().remaining_ap() == check_ap_ - int(!scenic),
         "duplicate AP charge");
    if (keypress) {
      need(portal_.Latched() && !Move(f.from), "held input bounced on arrival");
      Release(forge_key_);
      need(!portal_.Latched(), "release did not rearm");
    }
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << "PASS portal " << f.from + 1 << " -> " << f.to + 1 << " via "
        << (quick          ? "F+landmark"
            : flat         ? "flat+walk"
            : !keypress    ? "click"
            : f.from == 25 ? "1/2"
                           : "E")
        << " AP " << check_ap_ << " -> " << Map().remaining_ap()
        << " 0.25s opaque cut, camera and focus reset, safe landing\n";
    if (forge_index_ == 0 || quick) Capture(quick ? "05-quick-move.png" : "04-arrival.png");
    if (++forge_index_ < forge_cases_.size()) {
      forge_phase_ = 3;
      return;
    }
    forge_phase_ = 7;
    return;
  }
}
}  // namespace market
