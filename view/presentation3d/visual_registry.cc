#include "view/presentation3d/visual_registry.h"

#include <unordered_map>

#include "3d/CCAnimate3D.h"
#include "3d/CCAnimation3D.h"
#include "base/ccMacros.h"
#include "json/document.h"
#include "platform/CCFileUtils.h"

namespace arena::p3d {
namespace {
using Json = rapidjson::Value;
template <class T>
using Table = std::unordered_map<std::string, T>;

const Json* Field(const Json& object, const char* key) {
  if (!object.IsObject()) return nullptr;
  const auto it = object.FindMember(key);
  return it != object.MemberEnd() ? &it->value : nullptr;
}

std::string String(const Json& object, const char* key) {
  const auto* field = Field(object, key);
  return field && field->IsString() ? field->GetString() : "";
}

float Number(const Json& object, const char* key, float fallback) {
  const auto* field = Field(object, key);
  return field && field->IsNumber() ? field->GetFloat() : fallback;
}

template <class Read>
void ReadTable(const Json& document, const char* key, Read read) {
  const auto* table = Field(document, key);
  if (!table || !table->IsObject()) return;
  for (auto it = table->MemberBegin(); it != table->MemberEnd(); ++it) {
    read(it->name.GetString(), it->value);
  }
}

struct Registry {
  Table<ActorVisual> actors;
  Table<ClipVisual> clips;
  Table<Table<ClipVisual>> model_clips;
  Table<ActionVisual> cards;
  Table<ActionVisual> intents;
  Table<EffectVisual> statuses;
  Table<EffectVisual> relics;
  Table<std::string> props;

  Registry() {
    const auto json = cocos2d::FileUtils::getInstance()->getStringFromFile("3d/registry.json");
    rapidjson::Document doc;
    doc.Parse(json.c_str());
    if (doc.HasParseError() || !doc.IsObject()) {
      CCLOG("Could not read 3d/registry.json; using default visual bindings.");
      return;
    }
    auto read_clip = [](const char* action, const Json& value, float default_impact) {
      std::string take = String(value, "take");
      const auto* start = Field(value, "startFrame");
      const auto* end = Field(value, "endFrame");
      return ClipVisual{take.empty() ? action : take,
                        Number(value, "impact", default_impact),
                        String(value, "file"),
                        start && start->IsInt() ? start->GetInt() : 0,
                        end && end->IsInt() ? end->GetInt() : 0,
                        Number(value, "fps", 30.f)};
    };
    ReadTable(doc, "clips", [&](const char* key, const Json& value) {
      clips.emplace(key, read_clip(key, value, .5f));
    });
    ReadTable(doc, "actors", [&](const char* key, const Json& value) {
      const auto model = String(value, "model");
      if (model.empty()) return;
      actors.emplace(key, ActorVisual{model, Number(value, "height", 2.f)});
      ReadTable(value, "clips", [&](const char* action, const Json& override_clip) {
        const auto base = clips.find(action);
        const float impact = base != clips.end() ? base->second.impact : .5f;
        model_clips[model].emplace(action, read_clip(action, override_clip, impact));
      });
    });
    ReadTable(doc, "actorAliases", [&](const char* key, const Json& target) {
      if (!target.IsString()) return;
      const auto it = actors.find(target.GetString());
      if (it != actors.end()) actors.emplace(key, it->second);
    });
    ReadTable(doc, "props", [&](const char* key, const Json& value) {
      if (value.IsString()) props.emplace(key, value.GetString());
    });
    auto read_actions = [&](const char* section, Table<ActionVisual>& table) {
      ReadTable(doc, section, [&](const char* key, const Json& value) {
        auto action = String(value, "action");
        if (action.empty()) return;
        const ActionVisual visual{action, String(value, "vfx")};
        table.emplace(key, visual);
        const auto* aliases = Field(value, "aliases");
        if (aliases && aliases->IsArray()) {
          for (const auto& id : aliases->GetArray()) {
            if (id.IsString()) table.emplace(id.GetString(), visual);
          }
        }
      });
    };
    read_actions("cards", cards);
    read_actions("intents", intents);
    auto read_effects = [&](const char* section, Table<EffectVisual>& table) {
      ReadTable(doc, section, [&](const char* key, const Json& value) {
        const auto* color = Field(value, "color");
        table.emplace(key, EffectVisual{String(value, "icon"), String(value, "vfx"),
                                        color && color->IsUint() ? color->GetUint() : 0xe6ac55u});
      });
    };
    read_effects("statuses", statuses);
    read_effects("relics", relics);
  }
};

const Registry& Data() {
  static const Registry registry;
  return registry;
}

template <class T>
const T& Find(const Table<T>& table, const std::string& id, const T& fallback) {
  const auto it = table.find(id);
  return it != table.end() ? it->second : fallback;
}
}  // namespace

const ActorVisual& Actor(const std::string& id) {
  static const ActorVisual fallback{"3d/actors/training_enemy.c3t", 1.9f};
  return Find(Data().actors, id, fallback);
}

const ClipVisual& Clip(const std::string& action) {
  static const ClipVisual fallback{"Idle", .5f, ""};
  return Find(Data().clips, action, fallback);
}

const ClipVisual& ActorClip(const std::string& actor, const std::string& action) {
  const auto& model_clips = Data().model_clips;
  const auto it = model_clips.find(Actor(actor).model);
  return it != model_clips.end() ? Find(it->second, action, Clip(action)) : Clip(action);
}

cocos2d::Animate3D* MakeAnimation(const std::string& actor, const std::string& action) {
  const auto& binding = ActorClip(actor, action);
  const auto& file = binding.file.empty() ? Actor(actor).model : binding.file;
  if (!cocos2d::FileUtils::getInstance()->isFileExist(file)) return nullptr;
  auto* animation = cocos2d::Animation3D::create(file, binding.take);
  if (!animation || animation->getDuration() <= .001f) return nullptr;
  cocos2d::Animate3D* take = nullptr;
  if (binding.end_frame == 0) {
    take = cocos2d::Animate3D::create(animation);
  } else {
    if (binding.fps <= 0 || binding.start_frame < 0 || binding.end_frame <= binding.start_frame ||
        binding.end_frame > animation->getDuration() * binding.fps + .01f)
      return nullptr;
    take = cocos2d::Animate3D::createWithFrames(animation, binding.start_frame, binding.end_frame,
                                                binding.fps);
  }
  if (take) take->setQuality(cocos2d::Animate3DQuality::QUALITY_HIGH);
  return take;
}

const ActionVisual& CardAction(const std::string& id) {
  static const ActionVisual fallback{"SkillCast", "Spark"};
  return Find(Data().cards, id, fallback);
}

const ActionVisual& IntentAction(const std::string& id) {
  static const ActionVisual fallback{"SkillCast", "Spark"};
  return Find(Data().intents, id, fallback);
}

const EffectVisual& StatusVisual(const std::string& id) {
  static const EffectVisual fallback{"status", "Spark", 0xe6ac55};
  return Find(Data().statuses, id, fallback);
}

const EffectVisual& RelicVisual(const std::string& id) {
  static const EffectVisual fallback{"relic", "Aura", 0xe6ac55};
  return Find(Data().relics, id, fallback);
}

std::string Prop(const std::string& id) {
  static const std::string fallback = "3d/props/rock.c3t";
  return Find(Data().props, id, fallback);
}
}  // namespace arena::p3d
