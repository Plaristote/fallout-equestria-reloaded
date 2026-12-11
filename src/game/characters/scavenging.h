#pragma once
#include "../character.h"

struct CharacterScavengingFilter
{
  const Character& scavenger;
  float            radius = 5.f;
  bool             withContainers = false;
  bool             withStealing = true;

  CharacterScavengingFilter(const Character& scavenger) : scavenger(scavenger)
  {
  }

  bool operator()(const DynamicObject& candidate);

private:
  bool canSee(const DynamicObject&) const;
  bool isInSameGroup(const Character& candidate) const;
  bool canStealFrom(const Character& candidate) const;
  bool canTakeFrom(const StorageObject& candidate) const;
};

struct CharacterScavengingCandidate
{
  typedef QList<CharacterScavengingCandidate> List;

  DynamicObject* object;
  InventoryItem* item;
  Inventory*     inventory;
  const char*    kind;
  int            pathCost;

  bool operator<(const CharacterScavengingCandidate& other) const 
  {
    return pathCost < other.pathCost;
  }

  static CharacterScavengingCandidate from(DynamicObject* object);
  static QJSValue toJSValue(const List&, QObject* parent);
};
