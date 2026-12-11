#include "scavenging.h"
#include "actionqueue.h"
#include "game.h"
#include <algorithm>

CharacterScavengingCandidate CharacterScavengingCandidate::from(DynamicObject* object)
{
  CharacterScavengingCandidate candidate{
    object, nullptr, nullptr, "item", -1
  };
  StorageObject* storage = qobject_cast<StorageObject*>(object);

  candidate.item = qobject_cast<InventoryItem*>(object);
  if (storage)
    candidate.inventory = storage->getInventory();
  if (object->isCharacter())
    candidate.kind = "body";
  else if (candidate.inventory)
    candidate.kind = "container";
  return candidate;
}

QJSValue CharacterScavengingCandidate::toJSValue(const List& list, QObject* parent)
{
  QJSEngine& engine  = Game::get()->getScriptEngine();
  QJSValue   results = engine.newArray(list.size());
  int        index   = 0;

  for (const auto& candidate : list)
  {
    QJSValue entry = engine.newObject();

    entry.setProperty("kind",      candidate.kind);
    entry.setProperty("object",    engine.newQObject(candidate.object));
    entry.setProperty("item",      candidate.item ? engine.newQObject(candidate.item) : QJSValue(QJSValue::NullValue));
    entry.setProperty("inventory", candidate.inventory ? engine.newQObject(candidate.inventory) : QJSValue(QJSValue::NullValue));
    entry.setProperty("pathCost",  candidate.pathCost);
    results.setProperty(index++, entry);
  }
  return results;
}

bool CharacterScavengingFilter::operator()(const DynamicObject& candidate)
{
  if (&scavenger != &candidate && scavenger.getDistance(&candidate) <= radius && canSee(candidate))
  {
    if (candidate.isCharacter())
      return canStealFrom(reinterpret_cast<const Character&>(candidate));
    if (qobject_cast<const InventoryItem*>(&candidate))
      return true;
    if (withContainers && qobject_cast<const StorageObject*>(&candidate))
      return canTakeFrom(reinterpret_cast<const StorageObject&>(candidate));
  }
  return false;
}

bool CharacterScavengingFilter::canSee(const DynamicObject& candidate) const
{
  return !candidate.isHidden() && scavenger.hasLineOfSight(&candidate);
}

bool CharacterScavengingFilter::isInSameGroup(const Character& candidate) const
{
  auto* playerParty = Game::get()->getPlayerParty();

  return scavenger.isAlly(&candidate)
      || (playerParty->containsCharacter(&scavenger) && playerParty->containsCharacter(&candidate));
}

bool CharacterScavengingFilter::canStealFrom(const Character& candidate) const
{
  if (isInSameGroup(candidate))
    return false;
  return withStealing ? candidate.isUnconscious() : !candidate.isAlive();
}

bool CharacterScavengingFilter::canTakeFrom(const StorageObject& candidate) const
{
  {
    QJSValue property = candidate.scriptProperty("locked");
    if (!property.isUndefined())
      return !property.toBool();
  }
  {
    QVariant property = candidate.property("locked");
    if (property.isValid())
      return !property.toBool();
  }
  return true;
}
