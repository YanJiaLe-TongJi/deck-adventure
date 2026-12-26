#include <windows.h>
#include <shellapi.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <utility>

#include "bridge.h"
#include "lan_encounter.h"
#include "coop/lan/scene/stage.h"
#include "roster.h"
#include "coop/lan/chain/ribbon.h"
#include "glfw3.h"
#include "capture.h"

namespace lan {
namespace fs = std::filesystem;
using namespace cocos2d;
using market::BattleStage;
using Key = EventKeyboard::KeyCode;
struct Options {
  fs::path smoke;
  int status = 0;
};


static void Leave(GLFWwindow* window) {
  glfwSetWindowShouldClose(window, GLFW_FALSE);
  try {
    Write(R"({"op":"leave"})");
  } catch (...) {
    glfwSetWindowShouldClose(window, GLFW_TRUE);
  }
}

class Encounter final : public Scene {
 public:
  explicit Encounter(Options& options) : options_(options) {}
  bool init() override {
    if (!Scene::init()) return false;
    stage_ = std::make_unique<Stage>(this,options_.smoke);
    battle_ = std::make_unique<BattleStage>(this);
    battle_->SetPotionParty({
        [this](act::Potion kind) {
          std::vector<market::combat_ui::PotionParty::Ally> result;
          const auto& belt = run_.fight.potions;
          for (size_t i = 0; i < belt.size() && i < room.recipients.size(); ++i) {
            if (belt[i] != kind) continue;
            for (int id : room.recipients[i])
              result.push_back({id, "P" + std::to_string(id + 1) + " " + room.people[id].name});
            break;
          }
          return result;
        },
        [](act::Run&, const market::combat_ui::PotionUse& use) {
          return room.Send({act::Action::Drink, use.slot, -1}, use.target.id);
        }});
    roster_ = std::make_unique<Roster>(this);
    ribbon_ = std::make_unique<Ribbon>(this);
    auto* touch = EventListenerTouchOneByOne::create();
    touch->onTouchBegan = [this](Touch* t, Event*) { return Begin(t->getLocation()); };
    touch->onTouchMoved = [this](Touch* t, Event*) {
      if (pressed_) battle_->Hover(t->getLocation());
    };
    touch->onTouchEnded = [this](Touch* t, Event*) { Release(t->getLocation()); };
    touch->onTouchCancelled = [this](Touch*, Event*) { Cancel(); };
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](EventMouse* e) {
      battle_->Hover({e->getCursorX(), e->getCursorY()});
    };
    mouse->onMouseScroll = [this](EventMouse* e) { battle_->Scroll(e->getScrollY()); };
    mouse->onMouseDown = [this](EventMouse* e) {
      if (e->getMouseButton() == EventMouse::MouseButton::BUTTON_RIGHT) Cancel();
    };
    auto* key = EventListenerKeyboard::create();
    key->onKeyPressed = [this](Key k, Event*) {
      if (k == Key::KEY_F8) { stage_->VolumeKey(); return; }
      if (!frame_ || room.waiting) return;
      if (k == Key::KEY_ESCAPE) {
        if (pressed_ || battle_->Inspecting() || battle_->HasSelection()) Cancel();
        else Write(R"({"op":"leave"})");
      } else if (room.Available()) {
        if (k >= Key::KEY_1 && k <= Key::KEY_9) battle_->Number(run_, int(k) - int(Key::KEY_1));
        if (k == Key::KEY_0) battle_->Number(run_, 9);
        if (k == Key::KEY_SPACE && room.battle && !battle_->Inspecting() && !Defer(BattleStage::kEnd))
          battle_->Command(run_, BattleStage::kEnd);
      }
    };
    for (EventListener* listener : std::array<EventListener*, 3>{touch, mouse, key})
      getEventDispatcher()->addEventListenerWithSceneGraphPriority(listener, this);
    if (!options_.smoke.empty()) {
      combo_ = fs::exists(options_.smoke / "combo");
      recorder_.Enable(this, options_.smoke);
    }
    scheduleUpdate();
    return true;
  }

  void update(float dt) override {
    if (closing_) return;
    try {
      for (int i = 0; i < 16; ++i) {
        auto packet = input_.Next();
        if (!packet) break;
        if (!Receive(std::move(packet))) return Close();
      }
      if (input_.closed) return Close();
      if (!frame_) return;
      dt = std::min(dt, .10f);
      if (notice_left_ > 0 && (notice_left_ -= dt) <= 0) Team();
      battle_->Advance(dt);
      if (!options_.smoke.empty()) stage_->SetClock(recorder_.Seconds());
      stage_->Draw(run_, Game(), *battle_, dt);
      ribbon_->Advance(dt, room.battle && !battle_->Inspecting());
      roster_->Show((room.battle || notice_left_ > 0) && !battle_->Inspecting());
      if (!ready_) {
        ready_ = true;
        Write(R"({"op":"ready"})");
      }
      if (!options_.smoke.empty()) Smoke(dt);
    } catch (const std::exception& error) {
      options_.status = 2;
      if (!options_.smoke.empty()) std::ofstream(options_.smoke / "error.txt") << error.what();
      Close();
    }
  }

  void Blur() {
    if (pressed_ || cover_ >= 0) Cancel();
  }

 private:
  void Close() {
    closing_ = true;
    Director::getInstance()->end();
  }
  const Json& Game() const { return (*frame_)["snapshot"]["game"]; }

  static Rect Slot(int id) { return Roster::Slot(id); }
  void Team() { roster_->Draw(notice_left_ > 0 ? notice_ : ""); }
  bool Defer(int cmd) {
    if (room.pending && (cmd == BattleStage::kEnd || cmd == BattleStage::kUsePotion ||
        (cmd >= BattleStage::kPotion && cmd < BattleStage::kChoice))) {
      notice_ = "队列结算后可用药或结束回合";
      notice_left_ = 1.8f;
      Team();
      return true;
    }
    return false;
  }
  bool Begin(Vec2 p) {
    if (!frame_ || room.waiting || closing_) return false;
    pressed_ = 0;
    if (roster_->Visible())
      for (int id = 0; id < int(room.people.size()); ++id)
        if (room.CanCover(id) && Slot(id).containsPoint(p)) {
          cover_ = id;
          return true;
        }
    const int hit = battle_->Hit(p);
    if (Defer(hit)) return false;
    if (!room.Available() && !battle_->Inspecting() &&
        hit != BattleStage::kInspectDraw && hit != BattleStage::kInspectDiscard) return false;
    pressed_ = hit;
    battle_->BeginPointer(pressed_, p);
    return pressed_ != 0;
  }
  void Release(Vec2 p) {
    if (cover_ >= 0) {
      const int id = std::exchange(cover_, -1);
      if (Slot(id).containsPoint(p)) room.Cover(id);
      return;
    }
    if (!pressed_ || room.waiting) return;
    const auto command = battle_->ReleasePointer(run_, p, std::exchange(pressed_, 0));
    if (command) battle_->Command(run_, command);
  }
  void Cancel() {
    cover_ = -1;
    pressed_ = 0;
    battle_->CancelTarget();
  }
  bool Receive(Message packet) {
    using namespace projection;
    const auto type = Text(*packet, "type", 16);
    if (type == "stop") return false;
    if (type == "notice") {
      notice_ = Text(*packet, "error");
      notice_left_ = 6;
      Team();
      return true;
    }
    const bool ack = type == "ack";
    Require(ack || type == "state");
    // A late push must not consume the snapshot for a local hand transition.
    if (room.waiting && !ack) {
      buffered_ = std::move(packet);
      return true;
    }
    const bool ok = !ack || Flag(*packet, "ok");
    if (ack && !ok) {
      notice_ = packet->HasMember("error") ? Text(*packet, "error") : "操作未确认，请重试";
      notice_left_ = 3;
    }
    const auto sent = ok && ack ? room.sent : std::optional<act::Action>{};
    if (ack) {
      room.waiting = false;
      room.sent.reset();
    }
    const auto& snapshot = At(*packet, "snapshot");
    const auto& game = At(snapshot, "game");
    const auto phase = Text(game, "phase", 16);
    if (phase != "battle" && !(phase == "choice" && Text(game, "screen") == "战利品" &&
                               List(game, "choices", 4).Size() != 0)) return false;
    const int revision = Number(game, "revision");
    if (revision < revision_) return true;
    if (!ack && frame_ && snapshot.HasMember("revision") && (*frame_)["snapshot"].HasMember("revision")
        && Number(snapshot, "revision") <= Number((*frame_)["snapshot"], "revision")) return true;
    act::Run next;
    if (!ReadRun(game, next) || next.stage != 1) throw std::runtime_error("Invalid native fight");
    auto prior = room.ticket;
    room.Decode(snapshot, game, next);
    frame_ = std::move(packet);
    const bool initial = revision_ == -1;
    revision_ = revision;
    ribbon_->Sync(game);
    // Admission only reserves the card. The owner's receipt drives both the
    // acting traveller and the original hand -> discard flight on its client.
    std::optional<act::Action> confirmed;
    if (game.HasMember("resolved") && game["resolved"].IsObject()) {
      const auto& result = game["resolved"];
      const int id = Number(result, "id", 1);
      if (!initial && id > last_resolved_) {
        const int actor = Number(result, "seat", 0, int(room.people.size()) - 1);
        const int slot = Number(result, "index", -1, 9);
        if (Flag(result, "ok")) {
          const act::Action play{act::Action::Play, slot, Number(result, "target", -1, 31)};
          const int kind = Number(result, "kind", 0, int(act::Card::Count)-1);
          stage_->Action(static_cast<act::Card>(kind),actor,next.fight,game);
          if (actor == room.seat && room.ticket == prior + 1 &&
              slot >= 0 && slot < int(run_.fight.hand.size())) {
            const auto& card = run_.fight.hand[slot];
            if (int(card.kind) == Number(result, "kind") && card.plus == Flag(result, "upgraded"))
              confirmed = play;
          }
        } else if (actor == room.seat) {
          notice_ = Text(result, "reason");
          notice_left_ = 3;
        }
      }
      last_resolved_ = std::max(last_resolved_, id);
    }
    if (sent && sent->kind == act::Action::Drink && room.ticket == prior + 1)
      confirmed = sent;
    if (initial) {
      run_ = std::move(next);
      battle_->Show(true);
    } else if (run_.screen == act::Screen::Fight) {
      // A peer's ordinary attack leaves every local hand node and gesture alive.
      // The first End only marks this seat ready. Sweep on the shared turn edge.
      const bool next_turn = next.fight.turn != run_.fight.turn;
      const bool finished = next.screen != act::Screen::Fight;
      const bool own_play = confirmed.has_value();
      const bool received = room.ticket != prior && !own_play;
      if (received && !next_turn && !finished &&
          (run_.fight.hand.size() > next.fight.hand.size() ||
           !std::equal(run_.fight.hand.begin(), run_.fight.hand.end(), next.fight.hand.begin(),
                       [](act::Copy a, act::Copy b) {
                         return a.kind == b.kind && a.plus == b.plus;
                       }))) {
        // A lost acknowledgement may have removed a card, or the owner may
        // have played it while we were away. Never index the replacement
        // hand using an old gesture. Consume the owner's exact hand afresh.
        Cancel();
        battle_->Reset();
        run_ = std::move(next);
      } else if (next_turn || finished || own_play || received) {
        const auto action = own_play ? *confirmed : next_turn || finished ?
            act::Action{act::Action::End} : act::Action{act::Action::Drink, -1, -1};
        if (own_play && action.kind == act::Action::Play && !finished && !next_turn) {
          pressed_ = battle_->CommitQueued(run_, action, std::move(next));
        } else {
          Cancel();
          battle_->CommitRemote(run_, action, std::move(next));
        }
      } else {
        run_ = std::move(next);
        if (!room.Available() || !ok) Cancel();
        battle_->RefreshRemote();
      }
    } else {
      run_ = std::move(next);
      if (ack && !ok) battle_->RefreshRemote();
    }
    Team();
    return !(ack && buffered_) || Receive(std::move(buffered_));
  }

  Options& options_;
  Input input_;
  Message frame_, buffered_;
  act::Run run_;
  std::unique_ptr<Stage> stage_;
  std::unique_ptr<BattleStage> battle_;
  std::unique_ptr<Roster> roster_;
  std::unique_ptr<Ribbon> ribbon_;
  int last_resolved_ = 0;
  std::string notice_;
  int revision_ = -1, pressed_ = 0, cover_ = -1;
  float notice_left_ = 0;
  bool ready_ = false, closing_ = false;


  // Hidden QA uses the same BattleStage hit tests, drag gesture, callbacks and
  // GL framebuffer as real input. It still waits for the authoritative room.
  CaptureFrames recorder_;
  bool combo_ = false, capturing_ = false;
  int step_ = 0, first_turn_ = 0;
  float elapsed_ = 0, full_for_ = 0;
  void AimStrike() {
    const auto& h = run_.fight.hand;
    int slot = 0;
    while (slot < int(h.size()) && (h[slot].kind != act::Card::Strike || room.Reserved(slot))) ++slot;
    if (slot == int(h.size())) throw std::runtime_error("No remaining strike");
    const auto pose = market::hand::Fan(slot, int(h.size()));
    if (!Begin({pose.x, pose.y}) || pressed_ != BattleStage::kCard + slot)
      throw std::runtime_error("Missed strike");
    battle_->Hover(battle_->EnemyCenter(0));
  }
  void SendStrike() {
    if (!battle_->AimingAt(0)) throw std::runtime_error("Enemy not aimed");
    Release(battle_->EnemyCenter(0));
    if (!room.waiting) throw std::runtime_error("Strike not dispatched");
  }
  void Capture(const char* name) {
    capturing_ = true;
    utils::captureScreen([this](bool success, const std::string&) {
      if (!success) {
        options_.status = 3;
        Close();
      }
      capturing_ = false;
    }, (options_.smoke / name).u8string());
  }
  void Smoke(float dt) {
    if (capturing_) return;
    elapsed_ += dt;
    if (!room.battle) {
      if (step_ != 20 && elapsed_ > .65f) {
        Capture("05-reward.png");
        step_ = 20;
      }
      return;
    }
    const auto& f = run_.fight;
    if (step_ == 0 && battle_->HandReady()) {
      Capture("01-hand.png");
      first_turn_ = f.turn;
      elapsed_ = 0;
      step_ = 1;
    } else if (step_ == 1 && !f.hand.empty()) {
      AimStrike();
      step_ = 2;
    } else if (step_ == 2 && elapsed_ > .22f) {
      if (!battle_->AimingAt(0)) throw std::runtime_error("Enemy not aimed");
      Capture("02-aim.png");
      step_ = 3;
    } else if (step_ == 3) {
      // Test only. All four GL windows must have finished dealing before the
      // driver releases P1's first card. Ordering here is a test input.
      if (combo_ && (!fs::exists(options_.smoke / "go") || room.pending < room.seat * 2)) return;
      SendStrike();
      step_ = combo_ ? 10 : 4;
      elapsed_ = 0;
    } else if (step_ == 10 && !room.waiting && elapsed_ >= .09f) {
      AimStrike();
      step_ = 11;
      elapsed_ = 0;
    } else if (step_ == 11 && elapsed_ >= .08f) {
      SendStrike();
      step_ = 12;
    } else if (step_ == 12 && !room.waiting && room.pending == 8) {
      full_for_ += dt;
      if (full_for_ < .31f) return;
      Capture("03-queue.png");
      step_ = fs::exists(options_.smoke / "hold") ? 14 : 4;
    } else if (step_ == 14) {
      AimStrike();
      step_ = 15;
    } else if (step_ == 15 && last_resolved_ > 0) {
      if (!pressed_ || !battle_->AimingAt(0)) throw std::runtime_error("Second gesture lost");
      Capture("03-held.png");
      Cancel();
      step_ = 4;
    } else if (step_ == 4 && !room.waiting && last_resolved_ > 0) {
      step_ = 5;
      elapsed_ = 0;
    } else if (step_ == 5 && elapsed_ >= .17f) {
      Capture("03-play.png");
      step_ = 6;
    } else if (step_ == 6 && !room.pending && !f.foes.empty() &&
               f.foes.front().hp <= f.foes.front().max_hp - (combo_ ? 12 : 6) * int(room.people.size())) {
      step_ = 13;
      elapsed_ = 0;
    } else if (step_ == 13 && elapsed_ >= .6f) {
      Capture("03-all.png");
      step_ = 9;
    } else if (step_ == 9) {
      Vec2 point(829, 61);
      if (!Begin(point)) throw std::runtime_error("End turn not enabled");
      Release(point);
      step_ = 7;
    } else if (step_ == 7 && f.turn > first_turn_) {
      step_ = 16;
      elapsed_ = 0;
    } else if (step_ == 16 && elapsed_ >= .15f) {
      Capture("04-enemy.png");
      step_ = 17;
    } else if (step_ == 17 && elapsed_ >= .35f) {
      Capture("04-response.png");
      step_ = 18;
    } else if (step_ == 18 && elapsed_ >= .8f && battle_->HandReady()) {
      Capture("04-round.png");
      step_ = 8;
    }
  }
};

class Client final : public Application {
 public:
  explicit Client(Options& options) : options_(options) {}
  bool applicationDidFinishLaunching() override {
    if (!options_.smoke.empty()) {
      glfwInit();
      glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
      glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
    }
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    float width = std::max(640.f, std::min({1440.f, (work.right - work.left) * .92f,
                                            (work.bottom - work.top - 64) * 16.f / 9.f}));
    if (!options_.smoke.empty()) width = 1280;
    auto context = GLView::getGLContextAttrs();
    context.multisamplingCount = 4;
    GLView::setGLContextAttrs(context);
    auto create = [width] {
      return GLViewImpl::createWithRect("卡组构筑冒险 · 局域网战斗", {0, 0, width, width * 9 / 16},
                                        1, true);
    };
    auto* view = create();
    if (!view) {
      context.multisamplingCount = 0;
      GLView::setGLContextAttrs(context);
      view = create();
    }
    if (!view) return false;
    glfwSetWindowCloseCallback(view->getWindow(), Leave);
    auto* director = Director::getInstance();
    director->setOpenGLView(view);
    view->setDesignResolutionSize(market::kWidth, market::kHeight, ResolutionPolicy::SHOW_ALL);
    director->setAnimationInterval(1.f / 60);
    director->setProjection(Director::Projection::_2D);
    director->setDisplayStats(false);
    auto* encounter = new Encounter(options_);
    encounter->autorelease();
    if (!encounter->init()) return false;
    director->runWithScene(encounter);
    options_.status = 0;
    return true;
  }
  void applicationDidEnterBackground() override {
    if (auto* stage = dynamic_cast<Encounter*>(Director::getInstance()->getRunningScene()))
      stage->Blur();
  }
  void applicationWillEnterForeground() override {}

 private:
  Options& options_;
};
}  // namespace lan

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  SetProcessDPIAware();
  lan::Options options;
  options.status = 1;
  try {
    lan::commands.Open();
    int count = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &count);
    for (int i = 1; argv && i + 1 < count; i += 2) {
      const std::wstring name = argv[i];
      if (name == L"--smoke") options.smoke = std::filesystem::absolute(argv[i + 1]);
    }
    if (argv) LocalFree(argv);
    if (!options.smoke.empty()) std::filesystem::create_directories(options.smoke);
    lan::Client client(options);
    client.run();
    return options.status;
  } catch (const std::exception& error) {
    if (!options.smoke.empty()) std::ofstream(options.smoke / "error.txt") << error.what();
    return 2;
  }
}
