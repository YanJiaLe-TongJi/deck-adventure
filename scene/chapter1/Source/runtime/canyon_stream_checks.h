#pragma once

namespace market {
// Walk onto the live nav mesh with D. Only the test clock changes between
// captures: same footfall, camera, weather, lights and other mechanisms.
inline void ChunkChapterScene::CheckCanyonKinetics() {
  const auto& rig = world_->Mechanisms();
  if (++frames_ > 240 || rig.Count() != 20 || !world_->UsesRealAssets() ||
      !world_->Navigation().Bake().Loaded())
    throw std::runtime_error("V5 bridge walk timed out or missing assets");
  size_t i = 0;
  while (i < rig.Count() && rig.At(i).id != "bridge_sway_15_11") ++i;
  if (i == rig.Count() || !rig.At(i).bridge_span) throw std::runtime_error("Missing canyon span");
  const auto& p = rig.At(i);
  const auto& span = *p.bridge_span;
  std::ofstream log(checks_ / "verification.txt", std::ios::app);
  if (frames_ == 1) {
    PlaceForgeFixture(12);
    Capture("01-ch2-shipwreck-fixed.png");
  } else if (frames_ == 2) {
    PlaceForgeFixture(7);
    if (Map().config().nodes[7].key != "ice_bridge") throw std::runtime_error("Wrong ice bridge");
    // Step right of the lamp so both the traveller and stair treads are visible.
    for (int j = 0; j < 40; ++j)
      if (!WalkStep(hero_ + Vec3(.05f, 0, 0))) throw std::runtime_error("Ice bridge walk blocked");
    ResetFeet(hero_);
    Capture("02-ch2-broken-bridge-bg-stairs.png");
  } else if (frames_ == 3) {
    PlaceForgeFixture(14);
    Press(Key::KEY_D);
  } else if (!kinetic_probe_) {
    const float u = span.U(wartable::Pos(hero_));
    if (u < .495f) return;
    Release(Key::KEY_D);
    if (u > .51f || !walking_ || rig.Loads()[i].Load() < .999f || rig.Loads()[i].speed < 5)
      throw std::runtime_error("Did not reach the loaded midspan on foot");
    kinetic_probe_ = KineticRig::Probe{p.id, (.25 - p.phase / kinetic::kTau) * p.period};
    Capture("03-ch2-bridge-sway-phaseA.png");
  } else {
    const auto feet = wartable::Pos(hero_);
    const auto pose = kinetic::Sample(p, kinetic_probe_->clock, rig.Loads()[i]);
    const float dy = kinetic::BridgeVerticalOffset(p, pose, feet);
    const float error = std::abs(world_->HeroFoot().y - (hero_.y + dy));
    if (error > .00001f || std::abs(pose.degrees) < p.amplitude_deg || glGetError() != GL_NO_ERROR)
      throw std::runtime_error("Bridge rider detached or missed loaded swing");
    log << p.id << " u=" << span.U(feet) << " speed=" << rig.Loads()[i].speed
        << " load=" << rig.Loads()[i].Load() << " clock=" << kinetic_probe_->clock
        << " roll_deg=" << pose.degrees << " heave_m=" << pose.offset.y << " sag_m=" << pose.sag
        << " foot_dy_m=" << dy << " foot_error_m=" << error << '\n';
    if (probe_world_.empty()) {
      probe_world_ = ReadWorld();
      if (probe_world_.empty()) throw std::runtime_error("Missing first bridge frame");
      kinetic_probe_->clock += p.period * .5;
      Capture("04-ch2-bridge-sway-phaseB.png");
      return;
    }
    const auto after = ReadWorld();
    if (after.size() != probe_world_.size())
      throw std::runtime_error("Missing second bridge frame");
    size_t depth = 0, rgb = 0;
    for (size_t j = 0; j + 3 < after.size(); j += 4) {
      depth += after[j + 3] != probe_world_[j + 3];
      rgb += !std::equal(after.begin() + j, after.begin() + j + 3, probe_world_.begin() + j);
    }
    if (depth < 500 || rgb < 4000) throw std::runtime_error("No visible bridge deformation");
    log << "PASS opposite phases, changed RGB pixels=" << rgb << " depth pixels=" << depth << '\n';
    result_ = 0;
    Director::getInstance()->end();
  }
}

inline void ChunkChapterScene::LogStreaming(const char* phase, int node,
                                      std::optional<int> target) const {
  const auto& s = world_->Streaming();
  const auto& config = Map().config();
  std::ofstream log(checks_ / "verification.txt", std::ios::app);
  log << phase << ' ' << config.nodes[node].key;
  if (target) log << " -> " << config.nodes[*target].key;
  log << " chunks=" << s.ActiveChunkCount() << " triangles=" << s.ActiveTriangleCount() << '/'
      << s.TotalTriangleCount() << " backdrop=" << s.BackdropTriangleCount()
      << " drawn_chunks=" << world_->DrawnChunks()
      << " drawn_triangles=" << world_->DrawnTriangles()
      << " batches=" << world_->ChunkDrawCalls(true) << '/' << world_->ChunkDrawCalls(false)
      << " reduction_pct="
      << (100. * (s.TotalTriangleCount() - s.ActiveTriangleCount()) / s.TotalTriangleCount())
      << " [";
  for (const auto& id : s.LoadedChunkIds()) log << ' ' << id;
  log << " ]\n";
}
inline bool ChunkChapterScene::CheckStreaming(float dt) {
  const auto& map = Map().config();
  const auto& streaming = world_->Streaming();
  if (perf_node_ > map.nodes.size()) return false;
  if (perf_node_ == map.nodes.size()) return CheckTransitionViews();
  // Render each stop for several frames, with no asset work in the frame loop.
  // The interval samples exclude logging, visibility changes and screenshot capture.
  // Three pairs of culled/reference frames at the centre and both yaw
  // limits. Reset the exit timer on each cut to expose any false culls.
  constexpr int frames_per_stop = 17;
  if (perf_sample_ == 0) {
    const auto node = static_cast<int>(perf_node_);
    // Freeze the streaming pairs at a non-rest pose, including the impact spray.
    if (!node && world_->Mechanisms().Count()) clock_ = 1.74f;
    ResetFeet(At(node));
    if (profile_.Forge()) {
      const auto pose = rig_.Pose();
      const float distance = node == map.boss ? 39.f : 33.5f;
      if (pose.yaw != 0 || pose.pitch != 24 || std::abs(pose.distance - distance) > .001f)
        throw std::runtime_error("Unexpected forge camera at " + map.nodes[node].key);
    }
    world_->UpdateForLocation(node);
    capture_node_ = node;
    RefreshHud();
    const auto count = streaming.ActiveChunkCount();
    if (!world_->VisibilityMatchesStreaming() || !streaming.BackdropTriangleCount() ||
        count >= streaming.Manifest().chunks.size() ||
        streaming.ActiveTriangleCount() >= streaming.TotalTriangleCount())
      throw std::runtime_error("Canyon stop is not bounded or backdrop is missing");
    perf_chunks_ += count;
    perf_max_ = std::max(perf_max_, count);
    perf_triangles_ += streaming.ActiveTriangleCount();

  } else if (perf_sample_ == 3 || perf_sample_ == 6 || perf_sample_ == 9) {
    rig_.Turn(perf_sample_ == 6 ? 2 : -1);
    ResetFeet(At(static_cast<int>(perf_node_)));
  } else if (perf_sample_ < 9 && perf_sample_ % 3 == 1) {
    // Compare the same frozen scene against every buffer enabled. This
    // catches a missing background shelf even when the graph counts agree.
    perf_reference_ = ReadWorld();
  } else if (perf_sample_ < 9 && perf_sample_ % 3 == 2) {
    VerifyCoverage(map.nodes[perf_node_].key);
  } else if (perf_sample_ >= 11) {
    perf_ms_.push_back(1000.f * dt);
  }
  Render();
  if (perf_sample_ == 0) {
    perf_batches_ += world_->ChunkDrawCalls(true);
    perf_draws_ += world_->DrawnChunks();
    perf_visible_ += world_->DrawnTriangles();
    LogStreaming("stop", static_cast<int>(perf_node_));
  }
  if (perf_sample_ == 0 && profile_.Forge()) {
    const auto name = std::to_string(perf_node_ + 1) + "-" + map.nodes[perf_node_].key + ".png";
    Capture(name.c_str());
  }
  if (perf_sample_ == 0 && !profile_.Forge() && perf_node_ == 0) Capture("00-canyon-valley.png");
  if (perf_sample_ == 0 && map.nodes[perf_node_].key == "frozen_falls")
    Capture("01-canyon-icefall.png");
  if (perf_sample_ == 0 && map.nodes[perf_node_].key == "rock_gallery")
    Capture("02-canyon-gallery.png");
  if (perf_sample_ == 0 && map.nodes[perf_node_].key == "east_iron_gate")
    Capture("03-canyon-iron-gate.png");
  if (perf_sample_ == 0 && !profile_.Forge() && perf_node_ == static_cast<size_t>(map.boss))
    Capture("04-canyon-summit.png");
  if (++perf_sample_ < frames_per_stop) return true;
  perf_sample_ = 0;
  if (++perf_node_ < map.nodes.size()) return true;
  const double stops = static_cast<double>(perf_node_);
  if (perf_draws_ / stops >= 4.96 || perf_visible_ / stops >= .85 * streaming.TotalTriangleCount())
    throw std::runtime_error("Visible set regression");
  if (perf_chunks_ / stops > 3.) throw std::runtime_error("Canyon average exceeded three chunks");
  std::sort(perf_ms_.begin(), perf_ms_.end());
  std::ofstream(checks_ / "verification.txt", std::ios::app)
      << "PASS streaming stops=" << perf_node_ << " avg_chunks=" << perf_chunks_ / stops
      << " avg_drawn_chunks=" << perf_draws_ / stops
      << " avg_drawn_triangles=" << perf_visible_ / stops << " max_chunks=" << perf_max_
      << " avg_triangles=" << perf_triangles_ / stops << '/' << streaming.TotalTriangleCount()
      << " avg_batches=" << perf_batches_ / stops << '/' << world_->ChunkDrawCalls(false)
      << " frame_interval_ms_p50=" << perf_ms_[perf_ms_.size() / 2]
      << " p95=" << perf_ms_[(perf_ms_.size() * 95 - 1) / 100]
      << " p99=" << perf_ms_[(perf_ms_.size() * 99 - 1) / 100] << " max=" << perf_ms_.back()
      << " samples=" << perf_ms_.size() << '\n';
  std::ofstream(checks_ / "verification.txt", std::ios::app)
      << "PASS culled and unculled world RGBA identical at " << perf_node_
      << " stops x 3 angles = " << 3 * perf_node_ << " views, zero exposed clear pixels\n";
  return true;
}
inline void ChunkChapterScene::VerifyCoverage(const std::string& location) {
  const auto everything = ReadWorld();
  if (perf_reference_.empty() || perf_reference_ != everything) {
    size_t clear = 0, changed = 0, depth = 0;
    for (size_t i = 0; i + 3 < everything.size(); i += 4) {
      if (everything[i] == 255 && everything[i + 1] == 0 && everything[i + 2] == 255) ++clear;
      if (i + 3 >= perf_reference_.size()) continue;
      if (everything[i + 3] != perf_reference_[i + 3]) ++depth;
      if (!std::equal(everything.begin() + i, everything.begin() + i + 4,
                      perf_reference_.begin() + i))
        ++changed;
    }
    throw std::runtime_error("Incomplete world at " + location + " yaw " +
                             std::to_string(rig_.Pose().yaw) + ", uncovered pixels " +
                             std::to_string(clear) + ", differing pixels " + std::to_string(changed) +
                             ", differing depths " + std::to_string(depth));
  }
  if (location == "ice_bridge") {
    // Equal frames alone can hide a hole behind the fallback curtain at
    // 218 m. Require real foreground geometry inside the linear depth range.
    unsigned peak = 0;
    size_t saturated = 0;
    for (size_t i = 3; i < everything.size(); i += 4) {
      peak = std::max(peak, unsigned(everything[i]));
      saturated += everything[i] == 255;
    }
    std::ofstream(checks_ / "verification.txt", std::ios::app)
        << "ice_bridge yaw=" << rig_.Pose().yaw << " far=" << camera_->getFarPlane()
        << " max_depth_m=" << peak * profile_.depth_range / 255.f << " saturated=" << saturated
        << "/" << everything.size() / 4 << '\n';
    if (saturated) throw std::runtime_error("Ice bridge terrain has exposed far background");
  }
  perf_reference_.clear();
}

// Probe both approaches to every road seam, three airborne cable phases and
// both sides of every discontinuous jump. Do not synthesize a view halfway
// across a teleport. Each pair uses identical lighting, pose and animation.
inline bool ChunkChapterScene::CheckTransitionViews() {
  using namespace exploration::presentation;
  const auto& map = Map().config();
  if (perf_edge_ < map.edges.size()) {
    const auto& edge = map.edges[perf_edge_];
    const bool reverse = perf_view_ > 0 && !edge.IsCable() && !edge.IsMinecart();
    const int from = reverse ? edge.to : edge.from, to = reverse ? edge.from : edge.to;
    if (perf_sample_ == 0) {
      world_->UpdateForLocation(from, to);
      capture_node_ = from;
      rig_.Turn(reverse ? 1 : -1);
      if (edge.IsRoad()) {
        const auto gate = world_->Navigation().Boundary(perf_edge_, reverse);
        if (gate.half_width <= 0) throw std::runtime_error("No road seam in coverage test");
        const auto point = wartable::Vec(gate.foot), dir = wartable::Vec(gate.direction);
        ResetFeet(point);
        // Approach at sprint speed so framing lags slightly behind the actor.
        rig_.Reset(point - dir * 1.1f);
        for (int i = 1; i <= 8; ++i) rig_.Update(point - dir * (1.1f * (8 - i) / 8), 1.f / 60);
      } else if (edge.IsCable()) {
        const auto frame = SampleZipline(CableFor(map, from, to), wartable::Pos(At(from)),
                                         wartable::Pos(At(to)), .3f + .2f * perf_view_);
        ResetFeet(wartable::Vec(frame.foot));
        slide_ = frame;
        auto tangent = wartable::Vec(frame.tangent);
        tangent.y = 0;
        rig_.Update(hero_, 1.f, 1.f, tangent.getNormalized());
      } else if (edge.IsMinecart()) {
        const auto* line=world_->Carts().Rails().Find(from,to);
        const auto frame=line->Sample(from,line->Duration()*(.21f+.29f*perf_view_),
                                      line->Dock(from),line->Dock(to));
        ResetFeet(wartable::Vec(frame.foot));
        world_->Carts().Ride(frame);
        rig_.Update(hero_,1.f,0.f,Vec3::ZERO,true);
      } else {
        const auto& pad = world_->Streaming().Manifest().portal_pads.at(from);
        ResetFeet(wartable::Vec(pad.center));
        world_->WarmExits(Map(), to);
      }
      Render();
      perf_sample_ = 1;
    } else if (perf_sample_ == 1) {
      perf_reference_ = ReadWorld();
      Render();
      perf_sample_ = 2;
    } else {
      VerifyCoverage(map.nodes[from].key + " -> " + map.nodes[to].key);
      rig_.Turn(reverse ? -1 : 1);
      ++perf_crossings_;
      perf_sample_ = 0;
      if (++perf_view_ == ((edge.IsCable() || edge.IsMinecart()) ? 3 : 2)) {
        perf_view_ = 0;
        ++perf_edge_;
      }
    }
    return true;
  }
  std::ofstream(checks_ / "verification.txt", std::ios::app)
      << "PASS " << perf_crossings_ << " transit views across " << map.edges.size()
      << " edges, identical RGBA and no exposed clear pixels\n";
  ++perf_node_;
  if (profile_.Forge() || profile_.Town()) {
    result_ = 0;
    Director::getInstance()->end();
    return true;
  }
  // Keep the original end-to-end cable ride after the visibility sweep.
  check_ = ChunkCheck::kZipline;
  ResetFeet(At(Map().current()));
  world_->UpdateForLocation(Map().current());
  capture_node_ = -1;
  RefreshHud();
  return true;
}
}  // namespace market
