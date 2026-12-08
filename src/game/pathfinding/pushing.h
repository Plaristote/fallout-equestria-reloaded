#ifndef  PUSHING_H
# define PUSHING_H

# include <QHash>
# include <QVector>
# include "levelgrid.h"
# include "accesscache.h"

class Character;

namespace Pushing
{
  constexpr int ApCost = 3;

  inline bool isOccupiedByOther(const LevelGrid::CaseContent& gridCase, const CharacterMovement* actor)
  {
    return gridCase.occupant && !gridCase.obstacle
        && static_cast<const void*>(gridCase.occupant) != static_cast<const void*>(actor);
  }

  QVector<LevelGrid::CaseContent*> escapeCases(const LevelGrid::CaseContent& target, Point from);

  bool canPush(CharacterMovement* actor, const LevelGrid::CaseContent& target, Point from);

  typedef PathfindingAccessCache<const Character> Cache;
}

#endif // PUSHING_H
