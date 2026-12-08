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
  return LevelTask::get()->getPathfinder().actionPointCost(character->getPoint(), path, character);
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
      return character->getActionPoints() >= pathApCost({character->getCurrentPath().first()});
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

    const bool isFree = nextCase && (!nextCase->occupied || nextCase->occupant == character);

    if (connection && nextCase && (isFree || Pushing::canPush(character, *nextCase, currentCase->position)))
    {
      const int moveCost = connection->getMovementCost();
      const int stepCost = connection->getCost() + (isFree ? 0 : Pushing::ApCost);

      // Do not open a door or shove anyone without enough action points to complete the step
      if ((!level->isInCombat(character) || character->getActionPoints() >= stepCost)
          && (isFree
              ? connection->goThrough(character) && character->useActionPoints(moveCost, "movement")
              : pushThrough(*connection, *nextCase, moveCost)))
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
