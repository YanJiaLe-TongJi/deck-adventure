#pragma once
#include "chapter/model.h"
#include "view/ui_geometry.h"

namespace arena {
enum class Illustration {
  Grove,
  Docks,
  Hive,
  Glory,
  Merchant,
  Camp,
  Shrine,
  Chest,
  Reward,
  Ancient,
  Victory,
  Defeat,
  Slash,
  Guard,
  Flame,
  Venom
};
void Landscape(cocos2d::DrawNode*&, Illustration, int x, int y, int w, int h);
void HeroArt(cocos2d::DrawNode*&, int cx, int baseline, int w, int h);
void CardPicture(cocos2d::DrawNode*&, int index, int x, int y, int w, int h);
void ItemPicture(cocos2d::DrawNode*&, int index, int x, int y, int size);
void EventScene(cocos2d::DrawNode*&, const act::Event&, int x, int y, int w, int h);
void AncientScene(cocos2d::DrawNode*&, int stage, int ancient, int x, int y, int w, int h);
unsigned RarityInk(act::Rarity);
}  // namespace arena
