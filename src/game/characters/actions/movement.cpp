#include "movement.h"
#include "game/leveltask.h"
#include "game/pathfinding/pushing.h"

inline bool MovementAction::findPath() const
{
  ZoneGrid& grid = LevelTask::get()->getPathfinder();

  return grid.findPath(character->getPoint(), target, character->rcurrentPath(), character)
      && canMakeNextMovement();
}

bool MovementAction::trigger()
{
  if (character->getPoint() == target)
    state = Done;
  else if (findPath())
    state = InProgress;
  else
    state = Interrupted;
  firstRound = true;
  pushFailed = false;
  return state == Done || state == InProgress;
}

void MovementAction::update()
{
  if (!character->isSpriteMoving())
  {
    if (firstRound)
      firstRound = false;
    else
      onMovementFinished();
    triggerNextMovement();
  }
}

int MovementAction::pathApCost(const QList<Point>& path) const
{
  int ap = 0;
  auto lastFloor = static_cast<unsigned char>(character->getCurrentFloor());

  for (const Point& point : path)
  {
    auto* grid     = LevelTask::get()->getFloorGrid(point.z);
    auto* gridCase = grid ? grid->getGridCase(point) : nullptr;

    if (gridCase && Pushing::isOccupiedByOther(*gridCase, character))
      ap += Pushing::ApCost;
    ap += (point.z == lastFloor ? 1 : 3);
    lastFloor = point.z;
  }
  return ap;
}

int MovementAction::getApCost() const
{
  return pathApCost(character->getCurrentPath());
}

bool MovementAction::canMakeNextMovement() const
{
  if (character->getCurrentPath().length() > 0)
  {
    auto*  level = LevelTask::get();

    if (level->isInCombat(character))
    {
      Point  nextPosition = character->rcurrentPath().front();
      auto*  grid         = level->getFloorGrid(character->getCurrentFloor());
      auto*  currentCase  = grid->getGridCase(character->getPoint());
      int    ap = 1;

      auto*  nextCase     = grid->getGridCase(nextPosition);

      if (currentCase->position.z != nextPosition.z)
        ap = 3;
      if (nextCase && Pushing::isOccupiedByOther(*nextCase, character))
        ap += Pushing::ApCost;
      return character->getActionPoints() >= ap;
    }
    return true;
  }
  return false;
}

void MovementAction::triggerNextMovement()
{
  if (character->getCurrentPath().length() > 0)
  {
    Point  nextPosition = character->rcurrentPath().front();
    auto*  level        = LevelTask::get();
    auto*  grid         = level->getFloorGrid(character->getCurrentFloor());
    auto*  currentCase  = grid->getGridCase(character->getPoint());
    auto*  nextCase     = grid->getGridCase(nextPosition);
    auto*  connection   = currentCase ? currentCase->connectionWith(nextCase) : nullptr;
    int    ap           = 1;

    const bool isFree = nextCase && (!nextCase->occupied || nextCase->occupant == character);

    if (connection && nextCase && (isFree || Pushing::canPush(character, *nextCase, currentCase->position)))
    {
      if (currentCase->position.z != nextPosition.z)
        ap = 3;
      if (isFree
          ? connection->goThrough(character) && character->useActionPoints(ap, "movement")
          : pushThrough(*connection, *nextCase, ap))
        character->moveTo(nextPosition);
      else
        state = Interrupted;
      // pushing runs scripts, which may have reset the path
      if (!character->getCurrentPath().isEmpty())
        character->rcurrentPath().pop_front();
    }
    else
    {
      character->rcurrentPath().clear();
      state = Interrupted;
    }
  }
  else
    state = Done;
  if (state != InProgress)
    interrupt();
}

bool MovementAction::pushThrough(LevelGrid::CaseConnection& connection, LevelGrid::CaseContent& nextCase, int moveApCost)
{
  auto* level  = LevelTask::get();
  auto* target = static_cast<Character*>(nextCase.occupant);

  // Do not start pushing without enough action points to also take the case
  if (level->isInCombat(character) && character->getActionPoints() < Pushing::ApCost + qMax(moveApCost, connection.getCost()))
    return false;
  if (!connection.goThrough(character) || !character->useActionPoints(Pushing::ApCost, "push"))
    return false;
  pushFailed = true;
  if (level->isInCombat(character) && target->scriptCall("resistsPush", QJSValueList() << character->asJSValue()).toBool())
    return false;
  target->triggerInteraction(character, "push");
  if (nextCase.occupied)
    return false;
  pushFailed = false;
  return character->useActionPoints(moveApCost, "movement");
}

void MovementAction::interrupt()
{
  // A failed push may have sent the character to the ground
  if (!character->getAnimation().startsWith("fall"))
    character->onIdle();
  onMovementFinished();
}

void MovementAction::onMovementFinished()
{
  auto* level = LevelTask::get();
  auto* grid  = level->getFloorGrid(character->getCurrentFloor());

  if (grid)
    grid->triggerZone(character, character->getPosition());
}
