#include <atomic>
#include <chrono>
#include <fstream>
#include <iostream>
#include <limits>
#include <queue>
#include <set>
#include <sstream>
#include <stdexcept>
#include <thread>

#include "chapter/valley.h"
#include "core/mesh_batch.h"
#include "view/chapter_save.h"
#include "third_party/rapidjson/document.h"

namespace {
namespace fs = std::filesystem;
namespace ex = exploration;
using namespace act;
using arena::ChapterSave;
using Status = ChapterSave::LoadResult;

void Check(bool valid, const char* message) {
  if (!valid) throw std::runtime_error(message);
}

void MeshRanges() {
  deck::MeshBatch b;
  constexpr auto max = std::numeric_limits<std::uint64_t>::max();
  Check(!deck::MeshBatch::Range(22, 0xfffffff0u, 1, 3, b), "32-bit wrapped offset");
  Check(!deck::MeshBatch::Range(64, max - 15, 1, 3, b), "64-bit wrapped offset");
  Check(!deck::MeshBatch::Range(64, 1, 1, max, b), "wrapped index count");
  Check(!deck::MeshBatch::Range(64, 0, 0, 3, b) && !deck::MeshBatch::Range(64, 0, 1, 2, b) &&
            !deck::MeshBatch::Range(64, 0, 65536, 3, b),
        "invalid mesh shape");
  std::vector<unsigned char> data(1 + 65535 * 32 + 6);
  data[data.size() - 2] = 254;
  data.back() = 255;
  Check(deck::MeshBatch::Validate(data.data(), data.size(), 1, 65535, 3, b) && b.indices == 3 &&
            b.vertices == 65535 && b.offset == 1,
        "largest U16 vertex batch");
  Check(!deck::MeshBatch::Validate(data.data(), data.size() - 1, 1, 65535, 3, b), "truncation");
  data[data.size() - 2] = 255;
  Check(!deck::MeshBatch::Validate(data.data(), data.size(), 1, 65535, 3, b), "invalid index");
  rapidjson::Document doc;
  doc.Parse(R"({"texture":"town/stone","origin":[0,1,2],"center":[1,2,3],
             "tag":"","repeat":false,"vertices":1,"indices":3,"offset":0})");
  Check(deck::MeshBatch::Textured(doc) && deck::MeshBatch::Read(doc, data.data(), 38, b),
        "valid JSON mesh metadata");
  doc["offset"].SetUint64(0xfffffff0ULL);
  Check(!deck::MeshBatch::Read(doc, data.data(), 22, b), "x86 JSON wrap");
  doc["offset"].SetInt(-1);
  Check(!deck::MeshBatch::Read(doc, data.data(), 38, b), "negative offset");
  doc["texture"].SetString("../texture");
  Check(!deck::MeshBatch::Textured(doc), "invalid material");
  doc["texture"].SetString("stone");
  doc["center"][1].SetDouble(1.e100);
  Check(!deck::MeshBatch::Textured(doc), "unrepresentable float");
  const float nan = std::numeric_limits<float>::quiet_NaN();
  std::memcpy(data.data(), &nan, sizeof(nan));
  Check(!deck::MeshBatch::Validate(data.data(), data.size(), 0, 1, 3, b), "nonfinite vertex");
  std::cout << "Mesh range and index checks on " << 8 * sizeof(size_t) << "-bit size_t\n";
}

bool BeforeBoss(const ex::ExplorationEngine& map) {
  const auto forge = map.shared_config();
  std::vector<bool> reached(forge->nodes.size());
  std::queue<int> wave;
  reached[forge->start] = true;
  wave.push(forge->start);
  while (!wave.empty()) {
    const int from = wave.front();
    wave.pop();
    if (from == forge->boss) continue;
    for (int to = 0; to < int(reached.size()); ++to) {
      const int edge = forge->FindEdge(from, to);
      if (!reached[to] && edge >= 0 && !map.blocked()[edge]) {
        reached[to] = true;
        wave.push(to);
      }
    }
  }
  for (size_t n = 0; n < reached.size(); ++n)
    if (reached[n] == map.blocked_nodes()[n]) return false;
  return true;
}

// Exercise every ticket in the original weighted draw without exposing a test
// hook or duplicating the zone enumeration in the engine. Filtering this
// sequence with an independent flood fill must yield the new draw exactly.
void AllBlockades() {
  const auto seeds_for = [](int total) {
    std::vector<int> seeds(total, -1);
    int left = total;
    for (int seed = 0; seed < 100000 && left > 0; ++seed) {
      Random rng{std::uint64_t(seed) ^ 0x626c6f636b616465ULL};
      int& value = seeds[rng.Below(total)];
      if (value < 0) {
        value = seed;
        --left;
      }
    }
    Check(left == 0, "missing RNG draw in coverage");
    return seeds;
  };
  const auto forge = ex::LegacyForgeChapterMap();
  auto legacy = std::make_shared<ex::ChapterMapConfig>(*forge);
  legacy->legacy_portal_blockades = true;
  std::set<std::vector<int>> before, excluded;
  std::vector<std::vector<int>> filtered;
  for (auto seed : seeds_for(795)) {
    ex::ExplorationEngine map(legacy, seed);
    before.insert(map.selected_zones());
    if (BeforeBoss(map))
      filtered.push_back(map.selected_zones());
    else
      excluded.insert(map.selected_zones());
  }
  Check(before.size() == 319 && excluded.size() == 21, "legacy blockade audit mismatch");
  const auto seeds = seeds_for(int(filtered.size()));
  for (size_t i = 0; i < seeds.size(); ++i) {
    ex::ExplorationEngine map(forge, seeds[i]);
    Check(map.selected_zones() == filtered[i] && BeforeBoss(map), "unexpected draw order or gap");
  }
  std::vector<int> blocked;
  for (int seed = 1; seed <= 200; ++seed)
    if (!BeforeBoss(ex::ExplorationEngine(legacy, seed))) blocked.push_back(seed);
  Check(blocked == std::vector<int>{7, 9, 133, 158, 161, 162, 163, 175, 191, 195},
        "legacy seeds failed to reproduce");
  std::set<std::vector<int>> v6;
  for (int seed : seeds_for(675)) {
    ex::ExplorationEngine map(ex::ThirdChapterMap(),seed);
    Check(BeforeBoss(map) && !map.blocked_nodes()[25], "minecart blockade behind boss");
    v6.insert(map.selected_zones());
  }
  Check(v6.size()==267,"V6 weighted draw coverage");
  std::cout << "PASS 319 original combinations / 795 tickets, removed 21, 298 retained / "
            << seeds.size()
            << " tickets in original order, pre-boss gaps=0, affected seeds 10 -> 0\n";
}

void Rules() {
  Random rng{42};
  for (int bad : {-1, 0, kRows + 1, std::numeric_limits<int>::max()}) {
    bool rejected = false;
    try {
      GenerateMap(rng, bad);
    } catch (const std::invalid_argument&) {
      rejected = true;
    }
    Check(rejected && rng.state == 42, "bad row count consumed RNG or accepted");
  }
  GenerateMap(rng, 1);
  GenerateMap(rng, kRows);
  const auto first = ex::FirstChapterMap();
  const auto glacier = ex::SecondChapterMap();
  const auto forge = ex::ThirdChapterMap();
  Check(ex::ExplorationEngine(first, 3).rules_key() == 0x53fa8d7f2d6a08f5ULL &&
            ex::ExplorationEngine(ex::LegacyFirstChapterMap(), 3).rules_key() ==
                0xb580beb387e7443cULL &&
            ex::ExplorationEngine(ex::TownChapterMap(), 3).rules_key() == 0xaa085bf9a221d903ULL &&
            ex::ExplorationEngine(ex::PreviousCanyonChapterMap(), 3).rules_key() ==
                0xc342c0f246eb6bd6ULL &&
            ex::ExplorationEngine(ex::PreviousForgeChapterMap(), 3).rules_key() ==
                7341069232379763149ULL &&
            ex::ExplorationEngine(ex::FixedCanyonChapterMap(), 3).rules_key() ==
                698976302620719461ULL &&
            ex::ExplorationEngine(ex::FixedForgeChapterMap(), 3).rules_key() ==
                3620323841531508467ULL &&
            ex::ExplorationEngine(glacier, 3).rules_key() == 17564247931748523888ULL &&
            ex::ExplorationEngine(forge, 3).rules_key() == 8127673237560043254ULL &&
            ex::ExplorationEngine(PreviousStreetMap(), 3).rules_key() == 0x329f7d5d2840f203ULL,
        "legacy rules key changed");
  auto no_chase = std::make_shared<ex::ChapterMapConfig>();
  no_chase->nodes = {first->nodes[0], first->nodes[1], first->nodes[first->boss]};
  no_chase->start = no_chase->blocked_count = 0;
  no_chase->boss = 2;
  no_chase->edges = {{0, 1}, {1, 2}};
  no_chase->edges[1].directed = true;
  Check(no_chase->edges[1].IsRoad() && !no_chase->edges[1].IsCable(),
        "one-way road is not a cable");
  bool rejected = false;
  try {
    ex::ExplorationEngine impossible(no_chase, 1);
  } catch (const std::invalid_argument&) {
    rejected = true;
  }
  Check(rejected, "one-way trap cannot provide a pursuit route");
  auto fight = BeginFight(Start(42).player, ValleyEncounter("ash_raider"), 3);
  fight.hand = {{Card::Strike, false, true}, {Card::Strike}};
  fight.energy = 1;
  fight.bound_played = true;
  fight.foes.front().hp = 1;
  const auto suggestion = Suggest(fight);
  Check(suggestion.kind == Action::Play && suggestion.index == 1 && Apply(fight, suggestion) &&
            fight.outcome == Outcome::Won,
        "bound first copy hid legal lethal card");

  auto verify = [](const Run& r, int style) {
    const auto advice = Recommend(r, style);
    auto copy = r;
    Check(Execute(copy, advice), "advisor recommended invalid action");
  };
  verify(StartValley(15, 0, forge), 1);
  // The zone filter changes seed 15's new draw. Also replay the original
  // failing selection so the advisor guard is tested independently of P1-05.
  auto original = std::make_shared<ex::ChapterMapConfig>(*ex::LegacyForgeChapterMap());
  original->legacy_portal_blockades = true;
  const auto reported = StartValley(15, 0, original);
  Check(reported.exploration->blocked_nodes()[1] &&
            reported.exploration->ShortestPath(reported.exploration->current(), 1).empty(),
        "seed 15 regression fixture did not block minecart yard");
  verify(reported, 1);
  for (int seed = 0; seed <= 200; ++seed) {
    auto run = StartValley(seed, 0, forge);
    const auto& map = *run.exploration;
    Check(BeforeBoss(map), "open node behind forge boss");
    auto valley = StartValley(seed);
    auto town = StartTown(seed);
    auto ice = StartValley(seed, 0, glacier);
    for (int strategy = 0; strategy < 8; ++strategy)
      for (const auto* r : {&valley, &town, &ice, &run}) verify(*r, strategy);
  }
  std::cout << "Legacy keys unchanged, advisor seeds 0..200 x 4 maps x 8 strategies, "
               "forge pre-boss gaps=0\n";
}

// Opening and first step captured from the unmodified release libraries, seed 42.
void Legacy() {
  for (const auto* fixture : {"2 42 0 866121071186467056\n1 1 -1 7603456377544816470",
                              "3 42 1 3 5346476349992606590\n1 1 -1 17374975216885854408",
                              "4 42 0 0 12974609713406105521\n0 5 -1 5357134980590166366",
                              "4 42 0 0 15537729631412077713\n0 5 -1 12099293622642919838",
                              "4 42 0 0 2198465615832043621\n0 8 -1 11895037597307117027",
                              "5 42 0 0 6284885141151349256\n0 5 -1 12990989950537374201",
                              "4 42 0 0 5026473028741201509\n0 1 -1 826684722338244816",
                              "4 42 0 0 3296320594493883253\n0 1 -1 13901476758657664096",
                              // Actual v6 saves from before regional encounters were installed.
                              "6 15 0 3 glacier_canyon_citadel campaign ironclad 1 14070020332663303126 "
                              "631472810700822645\n0 7 -1 16577841199003548803",
                              "6 15 0 3 dwarven_forge_depths campaign ironclad 1 7341069232379763149 "
                              "9435236941096877799\n0 3 -1 17667239480707408942",
                              // Fixed events predate the landmark pools and combat rebalance.
                              "6 15 0 3 glacier_canyon_citadel campaign ironclad 1 698976302620719461 "
                              "4149308141986112328\n0 7 -1 17507898417934589406",
                              "6 15 0 3 dwarven_forge_depths campaign ironclad 1 3620323841531508467 "
                              "9451092967864515902\n0 3 -1 8876872199223107553"}) {
    std::istringstream in(std::string("CAMPAIGN ") + fixture + "\nSAVE 1\n");
    Run r;
    std::string error;
    Check(Restore(in, r, error), "legacy recording mismatch");
  }
}

std::string Bytes(const fs::path& path) {
  std::ifstream file(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(file), {});
}
void Slots(const fs::path& dir) {
  const auto main = dir / "campaign-v2.save";
  const auto backup = dir / "campaign-v2.save.checkpoint";
  auto old = StartValley(42);
  auto game = StartValley(15, 0, ex::ThirdChapterMap());
  ChapterSave save(1, dir);
  Check(save.Load(old) == Status::kMissing && !save.NeedsConfirmation(), "missing slot");
  for (const auto& broken : {std::string{}, std::string{"CAMPAIGN 99\n"},
                             RunHeader(old) + "SAVE 4\n", RunHeader(old) + "SAVE "}) {
    std::ofstream(main, std::ios::binary) << broken;
    std::ofstream(backup, std::ios::binary) << "manual";
    Check(save.Load(old) == Status::kCorruptOrIncompatible && old.seed == 42 &&
              save.NeedsConfirmation() && !save.Begin(game) && !save.Store(),
          "corrupt slot was reusable");
    auto invalid = game;
    invalid.player.hp--;
    Check(!save.Begin(invalid, true) && Bytes(main) == broken && Bytes(backup) == "manual",
          "failed replay verification replaced a file");
  }
  fs::remove(main);
  Check(save.Load(old) == Status::kCorruptOrIncompatible && !save.Begin(game), "orphan backup");
  fs::create_directory(main);
  Check(!save.Begin(game, true) && fs::is_directory(main) && Bytes(backup) == "manual",
        "failed commit removed checkpoint");
  fs::remove(main);
  Check(save.Begin(game, true) && !fs::exists(backup) && save.Load(old) == Status::kOk &&
            Fingerprint(old) == Fingerprint(game),
        "confirmed replacement");
  const auto previous = Bytes(main);
  Check(!save.Record({Input::Route, -1}, game) && Bytes(main) == previous,
        "invalid candidate replaced slot");
  const auto legal = Recommend(game, 1);
  Check(!save.Record(legal, game) && Bytes(main) == previous, "bad fingerprint poisoned log");
  Check(Execute(game, legal) && save.Record(legal, game) && save.Load(old) == Status::kOk &&
            Fingerprint(old) == Fingerprint(game),
        "valid action after rejected candidate was lost");
  Check(save.Abandon(), "abandon");
  auto campaign = StartValley(42);
  Check(save.Begin(campaign), "campaign start");
  for (int i = 0; i < 100 && campaign.screen != Screen::Fight; ++i) {
    const auto action = Recommend(campaign);
    Check(Execute(campaign, action) && save.Record(action, campaign), "record battle approach");
  }
  const auto combat_key = Fingerprint(campaign);
  Check(campaign.screen == Screen::Fight && save.SaveCheckpoint(), "checkpoint in battle");
  const auto turn = campaign.fight.turn;
  const Input action{Input::EndTurn};
  Check(Execute(campaign, action) && save.Record(action, campaign) && campaign.fight.turn > turn &&
            Fingerprint(campaign) != combat_key,
        "advance battle to next turn");
  const auto checkpoint = Bytes(backup);
  Check(save.LoadCheckpoint(campaign) && Fingerprint(campaign) == combat_key &&
            Bytes(main) == checkpoint && save.HasCheckpoint(),
        "retained checkpoint and restored battle");
  Check(save.Abandon(), "remove combat fixture");
  std::atomic<int> successes{0};
  auto race = [&](int seed) {
    ChapterSave local(1, dir);
    if (local.Begin(StartValley(seed))) ++successes;
  };
  std::thread a(race, 1), b(race, 2);
  a.join();
  b.join();
  Check(successes == 1 && save.Load(old) == Status::kOk, "concurrent unconfirmed opens");
  for (const auto& file : fs::directory_iterator(dir))
    Check(file.path().extension() != ".tmp", "stale candidate");
}

void LongRun(const fs::path& dir) {
  auto r = StartValley(42, 0, ex::SecondChapterMap(), ex::TravelMode::kScenicRoam);
  Check(!r.boss && Fingerprint(r) && RunHeader(r).find(" scenic ") != std::string::npos,
        "scenic header");
  const auto start = r.exploration->current();
  const auto to = r.exploration->GetLegalMoves().front();
  std::ostringstream log;
  log << RunHeader(r);
  for (int step = 1; step <= 2601; ++step) {
    const Input move{Input::Route, step % 2 ? to : start};
    Check(Execute(r, move), "scenic walk");
    log << "0 " << move.index << " -1 " << Fingerprint(r) << "\n";
    if (step >= 2599) {
      std::ofstream(dir / "campaign-v2.save", std::ios::binary)
          << log.str() << "SAVE " << step << "\n";
      Run restored;
      ChapterSave slot(1, dir);
      Check(slot.Load(restored) == Status::kOk && Fingerprint(restored) == Fingerprint(r) &&
                !restored.boss && restored.path.size() == size_t(step),
            "long run would not restore");
    }
  }
  ChapterSave resumed(1, dir);
  Run restored;
  Check(resumed.Load(restored) == Status::kOk, "load long campaign for continuation");
  const Input back{Input::Route, start};
  Check(Execute(restored, back) && resumed.Record(back, restored) &&
            resumed.Load(r) == Status::kOk && r.path.size() == 2602 &&
            Fingerprint(r) == Fingerprint(restored),
        "continued long session did not round-trip");
  auto scenic = StartValley(42, 0, ex::ThirdChapterMap(), ex::TravelMode::kScenicRoam);
  auto path = scenic.exploration->ShortestPath(scenic.exploration->current(),
                                               scenic.exploration->config().boss);
  for (size_t i = 1; i < path.size(); ++i) Check(Travel(scenic, path[i]), "scenic path");
  Check(Recommend(scenic).type == Input::AtDestination, "zero hop mishandled");
}

// The writer saves on the first vault landing. A different process must be
// able to finish the same run from that point, including real combat, rewards
// and both subsequent acts, with no state injection or skipped encounters.
void VaultCampaign(const fs::path& dir, bool writing, bool legacy) {
  constexpr int depot = 4, vault = 25;
  ChapterSave at_vault(legacy ? 5 : 6, dir);
  const int seed = legacy ? 16 : 3;
  auto game = StartValley(seed, 0, legacy ? ex::LegacyForgeChapterMap() : ex::ThirdChapterMap());
  const auto path = game.exploration->ShortestPath(game.exploration->current(), depot);
  Check(!path.empty(), "approach to depot");
  std::ostringstream replay;
  replay << RunHeader(game);
  int steps = 0, jump = 0;
  size_t leg = 1;
  if (writing) Check(at_vault.Begin(game, true), "begin portal campaign");
  while (game.screen != Screen::Won && game.screen != Screen::Lost && steps < 1000) {
    auto action = Recommend(game);
    const auto ap = game.exploration->remaining_ap();
    const bool approach = !jump && game.screen == Screen::Map && InValley(game);
    const bool enter = approach && game.exploration->current() == depot;
    if (enter)
      action = {Input::Route, vault};
    else if (approach)
      action = {Input::Route, path.at(leg++)};
    Check(Execute(game, action), "real campaign action");
    ++steps;
    replay << int(action.type) << ' ' << action.index << ' ' << action.target << ' '
           << Fingerprint(game) << '\n';
    if (writing && !jump) Check(at_vault.Record(action, game), "commit portal approach");
    if (enter) {
      jump = steps;
      Check(game.exploration->current() == vault && game.exploration->remaining_ap() == ap - 1,
            "campaign vault did not cost one AP");
      if (!writing) {
        Run restored;
        Check(at_vault.Load(restored) == Status::kOk && restored.exploration &&
                  restored.exploration->current() == vault &&
                  Fingerprint(restored) == Fingerprint(game),
              "resume after teleport");
        game = std::move(restored);
      }
    }
  }
  Check(jump && game.stage == 3 && game.screen == Screen::Won, "expected a complete vault victory");
  replay << "WIN " << steps << '\n';
  const auto record = dir / (legacy ? "forge-winning.replay" : "forge-v6-winning.replay");
  if (writing) {
    std::ofstream file(record, std::ios::binary);
    file << replay.str();
    file.close();
    Check(bool(file), "write full replay");
  } else {
    Run result;
    string error;
    std::vector<Input> actions;
    std::ifstream file(record, std::ios::binary);
    Check(Bytes(record) == replay.str() && Replay(file, result, error, &actions) &&
              actions.size() == size_t(steps) && Fingerprint(result) == Fingerprint(game),
          "cross-process vault victory diverged");
    std::cout << "PASS forge seed " << seed << ", depot -> vault on action " << jump
              << ", resumed and replayed " << steps << " actions to victory, HP " << game.player.hp
              << '\n';
  }
}

void CrossProcess(const fs::path& dir, bool writing) {
  VaultCampaign(dir, writing, true);
  VaultCampaign(dir, writing, false);
  int n = 0;
  for (const auto& map : {ex::SecondChapterMap(), ex::ThirdChapterMap(), ex::TownV5ChapterMap()}) {
    if (n==4) n=6;  // Slots 5 and 6 hold the cross-process vault replays.
    for (auto mode : {ex::TravelMode::kCampaign, ex::TravelMode::kScenicRoam}) {
      ChapterSave save(++n, dir);
      auto run = StartValley(15, 3, map, mode);
      const auto header = RunHeader(run);
      Check(header.find("CAMPAIGN 6 ") == 0 && header.find(map->id) != std::string::npos, "map id");
      if (writing) Check(save.Begin(run, true), "create v6");
      for (int i = 0; i < 6; ++i) {
        auto action = Recommend(run, 1);
        if (mode == ex::TravelMode::kScenicRoam && action.type == Input::AtDestination)
          action = {Input::Route, run.exploration->GetLegalMoves().front()};
        Check(Execute(run, action), "progress v6");
        if (writing) Check(save.Record(action, run), "write v6");
      }
      if (!writing) {
        Run restored;
        Check(save.Load(restored) == Status::kOk && Fingerprint(restored) == Fingerprint(run) &&
                  restored.exploration->config().id == map->id &&
                  restored.exploration->scenic_roam() == (mode == ex::TravelMode::kScenicRoam),
              "cross-process restore");
        auto wrong = header;
        wrong.replace(wrong.find(map->id), map->id.size(), "unknown");
        std::istringstream bad(wrong + "SAVE 0\n");
        string error;
        Check(!Restore(bad, restored, error) && Fingerprint(restored) == Fingerprint(run),
              "unknown map changed active state");
      }
    }
  }
}
}  // namespace
int main(int argc, char** argv) {
  try {
    const auto dir = fs::current_path() / "campaign-regression";
    fs::create_directories(dir);
    const std::string task = argc > 1 ? argv[1] : "";
    if (task == "write" || task == "read") {
      CrossProcess(dir, task == "write");
    } else if (task == "blockades") {
      AllBlockades();
    } else if (task == "rules") {
      Rules();
    } else if (task == "mesh") {
      MeshRanges();
    } else {
      Legacy();
      auto scratch =
          dir / std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
      fs::create_directory(scratch);
      Slots(scratch);
      LongRun(scratch);
      fs::remove_all(scratch);
    }
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
