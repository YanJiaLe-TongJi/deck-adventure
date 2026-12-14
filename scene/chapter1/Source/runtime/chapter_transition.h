#pragma once

namespace market {
inline Color3B PassageColor(bool snow) {
  return snow ? Color3B(226,237,245) : Color3B(38,10,8);
}
inline std::string ChunkChapterScene::LocalAction() const {
  if (!OnMap() || desk_->Visible() || flat_map_ || !motion_.empty() || Locked()) return {};
  if (CanExit()) return profile_.Town()
      ? "E / 点击   跨过雪线北关，步入凛冬雪岭（前往第二章）"
      : "E / 点击   推开封印石扉，深入矮人熔炉（前往第三章）";
  const int from=Map().current();
  if (act::InTown(run_)) {
    const auto& plan=Map().plans()[from];
    if (plan.Guarded()) return "E / 点击   挑战驻军 · "+act::ValleyEncounter(plan.encounter).name;
    for (const auto& f : plan.features)
      if (!f.consumed) return "E / 点击   "+act::ValleyEvent(f.content).name;
  }
  const auto* line=world_->Carts().Rails().At(from);
  if (!line || !line->Within(from,wartable::Pos(hero_))) return {};
  const int to=line->Other(from);
  if (!line->Allows(from,to)) return "单向重力矿车终点站（不可逆行）";
  const auto& cfg=Map().config();
  const auto& goal=cfg.nodes[to].name;
  const int edge=cfg.FindEdge(from,to);
  if (edge<0 || Map().blocked()[edge]) {
    for (const auto& p : Map().blocked_boundary_portals())
      if (p.edge==edge) return "矿车停运 · "+goal+" · "+p.reason;
    return "矿车停运 · "+goal+"已被灾变封锁";
  }
  return (line->directed ? "E / 点击   搭乘单向重力矿车  →  " :
                           "E / 点击   乘坐蒸汽动力矿车  →  ")+goal;
}
inline void ChunkChapterScene::InteractLocal() {
  if (LocalAction().empty()) return;
  if (CanExit()) {
    BeginExit();
    return;
  }
  const auto from=Map().current();
  if (act::InTown(run_)) {
    const auto& plan=Map().plans()[from];
    int slot=-1;
    if (!plan.Guarded()) {
      for (size_t i=0;i<plan.features.size();++i)
        if (!plan.features[i].consumed) { slot=int(i); break; }
    }
    if (act::Interact(run_,slot)) {
      battle_->Reset();
      RefreshHud();
    }
    return;
  }
  const auto* line=world_->Carts().Rails().At(from);
  if (!line) return;
  const int to=line->Other(from);
  const auto legal=Map().GetLegalMoves();
  if (!line->Allows(from,to) || std::find(legal.begin(),legal.end(),to)==legal.end()) return;
  ClearInput();
  show_routes_=false;
  Move(to);
}
inline void ChunkChapterScene::BeginExit() {
  if (departing_ || changing_ || profile_.Forge()) return;
  if (!preload_(profile_.Town() ? ChapterKind::kGlacierCanyon : ChapterKind::kForgeDepths)) {
    Notice("未找到下一章验收包");
    return;
  }
  ClearInput();
  rig_.FaceForward();
  flat_map_=show_routes_=false;
  departing_=true;
  snow_=profile_.Town();
  arrival_time_=-1;
  exit_time_=0;
  auto& passage=world_->Passage();
  // An overtime interception can finish far from the exit. Cover the
  // relocation to the gate rather than walking through closed districts.
  if (!passage.Near(hero_)) approach_fade_=.64f;
  else passage.Begin(hero_);
}
inline bool ChunkChapterScene::TickExit(float dt) {
  auto& passage=world_->Passage();
  if (approach_fade_>0) {
    const float prev=approach_fade_;
    approach_fade_=std::max(0.f,prev-dt);
    if (prev>.32f && approach_fade_<=.32f) {
      world_->UpdateForLocation(Map().config().boss);
      ResetFeet(passage.Approach());
      passage.Begin(hero_);
    }
    return false;
  }
  if (exit_time_>=passage.Seconds()) {
    JumpTo(snow_ ? ChapterKind::kGlacierCanyon : ChapterKind::kForgeDepths);
    return true;
  }
  exit_time_=std::min(exit_time_+dt,passage.Seconds());
  const auto old=hero_;
  hero_=focus_=passage.Sample(exit_time_);
  Stride(hero_-old,hero_.distance(old),dt,false);
  row_=3;
  if (!walking_) stride_=0;
  return false;
}
inline void ChunkChapterScene::JumpTo(ChapterKind target) {
  if (!switch_chapter_ || changing_ || target==profile_.kind) return;
  if (!preload_(target)) { Notice("未找到该章验收包"); return; }
  ClearInput();
  changing_=true;
  const bool snow=departing_ ? snow_ : target!=ChapterKind::kForgeDepths;
  if (!checks_.empty())
    std::ofstream(checks_/"verification.txt",std::ios::app)
        << "Switch " << int(profile_.kind) << " -> " << int(target) << " age=" << exit_time_
        << " angle=" << world_->Passage().Angle() << " end_gap=" << hero_.distance(world_->Passage().End())
        << " mode=" << (Map().scenic_roam() ? "scenic" : "combat") << '\n';
  switch_chapter_(target,snow,Map().scenic_roam() ? std::nullopt : std::make_optional(run_));
}
inline void ChunkChapterScene::ChapterOverlay() {
  float cover=0, title=0;
  if (departing_) {
    if (approach_fade_>0)
      cover=wartable::Ease(1.25f-std::abs(approach_fade_-.32f)/.26f);
    else {
      const float left=world_->Passage().Seconds()-exit_time_;
      const float fog=snow_ ? .29f*world_->Passage().Weather() : 0;
      cover=fog+(1-fog)*wartable::Ease(1-left/(snow_ ? .97f : .62f));
    }
  } else if (arrival_time_>=0) {
    cover=1-wartable::Ease(arrival_time_/.84f);
    title=wartable::Ease((arrival_time_-.25f)/.57f)*wartable::Ease((2.65f-arrival_time_)/.68f);
  }
  veil_->setVisible(cover>0);
  veil_->setColor(PassageColor(snow_));
  veil_->setOpacity(static_cast<GLubyte>(255*cover));
  title_band_->setVisible(title>0);
  title_band_->setOpacity(static_cast<GLubyte>(154*title));
  chapter_title_->setVisible(title>0);
  chapter_title_->setOpacity(static_cast<GLubyte>(255*title));
}
}  // namespace market
