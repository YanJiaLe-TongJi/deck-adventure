#pragma once

namespace market {
// Stop fixtures use legal scenic routes. From each fixture onward the real
// keyboard, native mouse, navigation and render loop drive every crossing.
inline void ChunkChapterScene::CheckUnified() {
  const auto need=[&](bool ok,const char* message) {
    if (!ok) throw std::runtime_error("Demo ch"+std::to_string(int(profile_.kind))+
        " phase "+std::to_string(unified_phase_)+": "+message);
  };
  need(++unified_frames_<760 && Map().scenic_roam(),"scenic timeout or wrong mode");
  const auto tap=[&](Key k){Press(k); Release(k);};
  const auto at=[&](int n,const char* name) {
    PlaceForgeFixture(n-1);
    need(Map().current()==n-1,"fixture did not reach requested node");
    Render();
    if (name) Capture(name);
  };
  auto& exit=world_->Passage();
  const bool town=profile_.Town();
  const auto& rails=world_->Carts().Rails();
  int& phase=unified_phase_;
  if (phase==0) {
    need(world_->UsesRealAssets() && world_->Navigation().Bake().Loaded() &&
         world_->RendererState().HasFloorAO() && world_->RendererState().ActiveLights()==24 &&
         world_->RendererState().FireCards()>0,"incomplete chapter materials");
    need(world_->Mechanisms().Count()==(town ? 8 : profile_.Forge() ? 12 : 20),"mechanism count");
    need(Map().current()==0 && hero_.distance(At(0))<.01f && rig_.Pose().yaw==0 &&
         rig_.Pose().pitch==24 && rig_.Pose().distance==33.5f,"spawn or camera");
    if (arrival_time_>=0) {
      if (arrival_time_<1.f) return;
      need(chapter_title_->isVisible() && chapter_title_->getOpacity()>240,"missing title");
      Capture(profile_.Forge() ? "11-forge-title.png" : "06-glacier-title.png");
    }
    ++phase;
    return;
  }
  if (arrival_time_>=0) return;
  if (!profile_.Forge()) {
    if (departing_) {
      need(Locked() && !hud_->isVisible() && Hit({874,510}).empty(),"input leaked during exit");
      tap(Key::KEY_F3);
      need(!changing_,"chapter shortcut interrupted exit");
      if (town) {
        if (phase==7 && exit_time_>=.42f) { Capture("04b-crossing.png"); ++phase; }
        if (phase==8 && exit_time_>=2.25f) { Capture("05-snow-forest.png"); ++phase; }
      } else {
        if (exit.Angle()<=62) need(exit.Blocked(exit.Threshold()) && hero_.z>exit.Threshold().z,
                                    "crossed a closed door");
        else need(!exit.Blocked(exit.Threshold()),"open gate still solid");
        if (phase==7 && exit_time_>=1.47f) { Capture("09b-opening.png"); ++phase; }
        if (phase==8 && exit.Angle()>=77.95f) { Capture("10-open-cavern.png"); ++phase; }
        if (phase==9 && exit_time_>=3.55f) { Capture("10b-mine-gallery.png"); ++phase; }
      }
      if (exit_time_>=exit.Seconds()) {
        need(hero_.distance(exit.End())<.01f && veil_->getOpacity()==255,"uncovered chapter cut");
        need(phase==(town ? 9 : 10),"missing transition frame");
      }
      return;
    }
    switch (phase++) {
      case 1: at(town ? 16 : 18, town ? "01-market.png" : "07-ice-dam.png"); break;
      case 2:
        rig_.Turn(town ? 1 : -1);
        at(town ? 13 : 20, town ? "02-waterwheel.png" : "08-fortress.png");
        rig_.FaceForward();
        break;
      case 3: at(town ? 22 : 23, town ? "03-bell-tower.png" : "08b-keep.png"); break;
      case 4: at(town ? 24 : 19, town ? "03b-falls.png" : "08c-east-gate.png"); break;
      case 5:
        at(25,town ? "04-northgate.png" : "09-sealed-doors.png");
        need(CanExit() && Hit({480,47})=="@interact","no threshold prompt");
        if (!town) need(exit.Angle()==0 && exit.Blocked(exit.Threshold()),"door not sealed");
        break;
      case 6:
        if (town) tap(Key::KEY_E); else Click({480,47});
        need(departing_,"gate input rejected");
        break;
      default: need(false,"missing exit");
    }
    return;
  }
  need(rails.Lines().size()==2,"missing rolling stock");
  const auto dock=[&](int id){return wartable::Vec(rails.At(id)->Dock(id));};
  const auto station=[&](int id) {
    at(id+1,nullptr);
    const auto walk=world_->Navigation().Path(id,id,wartable::Pos(hero_),rails.At(id)->Dock(id));
    need(!walk.empty(),"disconnected station");
    for (auto p: walk) {
      const auto a=hero_, b=wartable::Vec(p);
      const int count=std::max(1,int(std::ceil(a.distance(b)/world_->MaxStride())));
      for (int j=1;j<=count;++j) need(WalkStep(a.lerp(b,float(j)/count)),"station approach");
    }
    ResetFeet(hero_);
    Render();
    need(Hit({480,47})=="@interact" && hero_.distance(dock(id))<.01f,"station HUD or dock");
  };
  switch(phase) {
    case 1:
      station(7);
      check_ap_=Map().remaining_ap();
      Capture("12-powered-station.png");
      ++phase;
      break;
    case 2:
      tap(Key::KEY_E);
      need(Map().current()==18 && !motion_.empty(),"motor did not depart");
      ++phase;
      break;
    case 3: case 7: {
      need(RidingCart(), "cart stopped before the viaduct");
      const auto& leg = motion_.front();
      const auto frame = leg.line->Sample(leg.source, age_, {}, {});
      if (frame.progress < (phase == 3 ? .64f : .47f)) return;
      need(world_->Pinned(motion_.front().source) && world_->Pinned(Map().current()) &&
           std::abs(rig_.Pose().distance-37.5f)<.02f && rig_.Pose().yaw==0,"cart framing/residency");
      const float pitch = CC_RADIANS_TO_DEGREES(std::asin(frame.tangent.y));
      need((leg.line->directed ? pitch >= -26 && pitch <= 0 : std::abs(pitch) <= 20) &&
           frame.speed > 0 && hero_.distance(wartable::Vec(frame.foot)) < .001f, "V7 ride");
      std::ofstream(checks_/"verification.txt",std::ios::app)
          << "ride " << leg.line->id << " progress=" << frame.progress << " pitch=" << pitch
          << " seconds=" << leg.line->seconds << " arc_m=" << leg.line->Length() << '\n';
      Capture(phase==3 ? "13-powered-lava.png" : "16-gravity-descent.png");
      ++phase;
      break;
    }
    case 4:
      if (!motion_.empty()) return;
      need(hero_.distance(dock(18))<.01f && Map().remaining_ap()==check_ap_,"motor landing");
      tap(Key::KEY_TAB);
      Click({872,467});
      need(flat_map_ && Hit(FlatPoint(7))==Map().config().nodes[7].key,"motor reverse flat map");
      Click(FlatPoint(7));
      need(Map().current()==7 && !motion_.empty(),"reverse motor did not depart");
      ++phase;
      break;
    case 5:
      if (!motion_.empty()) return;
      need(hero_.distance(dock(7))<.01f,"reverse motor landing");
      station(10);
      Capture("15-gravity-station.png");
      ++phase;
      break;
    case 6:
      Click({480,47});
      need(Map().current()==21 && !motion_.empty(),"gravity cart did not depart");
      ++phase;
      break;
    case 8:
      need(RidingCart(), "gravity ride missed hydraulic brake");
      if (motion_.front().line->Sample(10,age_,{},{}).brake < .85f) return;
      Capture("17-hydraulic-brake.png");
      ++phase;
      break;
    case 9: {
      if (!motion_.empty()) return;
      need(hero_.distance(dock(21))<.01f && Map().remaining_ap()==check_ap_ &&
           LocalAction().find("不可逆行")!=std::string::npos,"gravity landing or HUD");
      const auto hash=act::Fingerprint(run_);
      tap(Key::KEY_E);
      need(!Move(10) && hash==act::Fingerprint(run_),"illegal gravity reversal");
      station(7);
      tap(Key::KEY_M);
      desk_->Skip();
      need(desk_->PortalCount()==2 && desk_->CartCount()==2 &&
           desk_->IndependentMiniatures()==26,"incorrect V7 routes or models");
      ++phase;
      break;
    }
    case 10: {
      if (desk_->WeatherTime()<.45f) return;
      Capture("18-v7-wartable.png");
      ++phase;
      break;
    }
    case 11: {
      if (!desk_->QuickMove()) tap(Key::KEY_F);
      const auto p=desk_->Pin(Map().config().nodes[18].key);
      desk_->Hover(p);
      Click(p);
      need(Map().current()==18 && desk_->Hopping(),"F did not take powered rail");
      ++phase;
      break;
    }
    case 12:
      if (desk_->Hopping()) return;
      need(hero_.distance(dock(18))<.01f && Map().remaining_ap()==check_ap_,"F cart landing");
      desk_->Close();
      at(25,"19-dragon-altar.png");
      need(rig_.Pose().distance==39,"boss framing");
      ++phase;
      break;
    case 13:
      std::ofstream(checks_/"verification.txt",std::ios::app)
          << "PASS scenic journey, 2 crossings, 3 rail rides, no reverse gravity, F hop, V7 table\n";
      result_=0;
      Director::getInstance()->end();
      break;
  }
}

// Return to the same on-disk chapter after exercising both other GL scenes.
// All three switches use the same Press path as manual exploration.
inline void ChunkChapterScene::CheckShortcuts() {
  if (++unified_frames_>110) throw std::runtime_error("Shortcut timed out");
  if (Locked() || unified_frames_<3) return;
  if (!Map().scenic_roam() || Map().current()!=0 || !world_->UsesRealAssets() ||
      hero_.distance(At(0))>.01f || rig_.Pose().yaw!=0 || glGetError()!=GL_NO_ERROR)
    throw std::runtime_error("Invalid scene after chapter shortcut");
  if (profile_.Town() && arrival_time_>=0) {
    std::ofstream(checks_/"verification.txt",std::ios::app)
        <<"PASS F2 -> F3 -> F1, three tables, spawn, camera, scene disposal and GL state\n";
    result_=0;
    Director::getInstance()->end();
    return;
  }
  if (arrival_time_>=0 || close_age_>=0) return;
  if (unified_phase_==0) {
    Press(Key::KEY_M);
    Release(Key::KEY_M);
    if (!desk_->Visible() || desk_->Cold()!=(profile_.kind==ChapterKind::kGlacierCanyon) ||
        desk_->Forge()!=profile_.Forge() || desk_->IndependentMiniatures()!=Map().config().nodes.size())
      throw std::runtime_error("Wrong chapter table or missing miniature");
    desk_->Skip();
    ++unified_phase_;
    return;
  }
  if (unified_phase_==1) {
    if (!profile_.Town() && desk_->WeatherTime()<.22f) return;
    const auto name="wartable-"+std::to_string(int(profile_.kind))+".png";
    Capture(name.c_str());
    ++unified_phase_;
    return;
  }
  if (unified_phase_==2) {
    Press(Key::KEY_M);
    Release(Key::KEY_M);
    ++unified_phase_;
    return;
  }
  const Key key=profile_.Town() ? Key::KEY_F2 : profile_.Forge() ? Key::KEY_F1 : Key::KEY_F3;
  Press(key);
  Release(key);
  if (!changing_) throw std::runtime_error("Chapter shortcut ignored");
}

// A separate run executes the same inputs directly against act. The scene
// must match after real movement, user-interface commands and boss rewards.
inline void ChunkChapterScene::CheckJourney() {
  if (++unified_frames_>4200) throw std::runtime_error("Journey timeout");
  if (departing_ || Locked() || !motion_.empty() || portal_.Active() || pending_portal_) return;
  if (!campaign_reference_) {
    campaign_reference_=std::make_unique<act::Run>(run_);
    const auto shortcut=profile_.Town() ? Key::KEY_F3 : Key::KEY_F1;
    Press(shortcut);
    Release(shortcut);
    if (changing_) throw std::runtime_error("Scenic shortcut enabled in campaign");
    if (profile_.kind!=ChapterKind::kRiverTown && run_.battles==0)
      throw std::runtime_error("Lost party at chapter transfer");
  }
  auto& expected=*campaign_reference_;
  if (act::Fingerprint(run_)!=act::Fingerprint(expected) || run_.screen==S::Lost)
    throw std::runtime_error("Campaign mismatch ch"+std::to_string(int(profile_.kind))+
        " command "+std::to_string(campaign_steps_)+" node "+std::to_string(Map().current()+1));
  if (run_.stage!=1) {
    if (!profile_.Forge() || !saw_boss_) throw std::runtime_error("Incomplete chapter");
    std::ofstream(checks_/"verification.txt",std::ios::app)<<"PASS third boss, battles="<<run_.battles
        <<" deck="<<run_.player.deck.size()<<" gold="<<run_.player.gold<<"\n";
    result_=0;
    Director::getInstance()->end();
    return;
  }
  if (run_.screen==S::Fight && run_.encounter->rank==act::Rank::Boss && !saw_boss_) {
    if (!battle_->HandReady()) return;
    saw_boss_=true;
    const auto name="boss-"+std::to_string(int(profile_.kind))+".png";
    Capture(name.c_str());
    return;
  }
  const auto action=act::Recommend(expected);
  if (!act::Execute(expected,action)) throw std::runtime_error("Invalid campaign action");
  ++campaign_steps_;
  if (action.type==act::Input::Interact) {
    Press(Key::KEY_E);
    Release(Key::KEY_E);
  } else {
    CampaignCommand(action);
  }
  if (run_.stage>1 && (!saw_boss_ || act::Fingerprint(run_)!=act::Fingerprint(expected)))
    throw std::runtime_error("Chapter settlement mismatch");
}
}  // namespace market
