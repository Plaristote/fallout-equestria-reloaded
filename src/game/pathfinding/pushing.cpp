#include "pushing.h"
#include "game/leveltask.h"
#include "game/characters/actionqueue.h"
#include "tilemap/tilezone.h"

QVector<LevelGrid::CaseContent*> Pushing::escapeCases(const LevelGrid::CaseContent& target, Point from)
{
  QVector<LevelGrid::CaseContent*> results;

  for (auto* connection : target.connections)
  {
    // Don't shove people through doors ? Maybe its a good idea
    if (!connection->doorway)
    {
      auto* next = connection->getTargetFor(&target);

      if (next->position.z == target.position.z && next->position != from && !next->isBlocked())
        results.push_back(next);
    }
  }
  return results;
}

bool Pushing::canPush(CharacterMovement* actor, const LevelGrid::CaseContent& target, Point from)
{
  Character* occupant = qobject_cast<Character*>(target.occupant);

  if (occupant && actor && isOccupiedByOther(target, actor))
  {
    for (const auto* zone : target.zones)
    {
      if (zone->getAccessBlocked())
        return false;
    }
    return !escapeCases(target, from).isEmpty()
        && Cache::canGoThrough(occupant, static_cast<Character*>(actor));
  }
  return false;
}
