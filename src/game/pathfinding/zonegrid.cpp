#include "zonegrid.h"
#include "pushing.h"
#include <QSet>
#include "candidatesolution.h"
#include "tilemap/tilemap.h"

ZoneGrid::ZoneGrid()
{

}

LevelGrid::CaseContent* ZoneGrid::getGridCase(Point position)
{
  for (LevelGrid* level : levels)
  {
    if (level->getTilemap()->getFloor() == position.z)
      return level->getGridCase(position.x, position.y);
  }
  return nullptr;
}

PathZone* ZoneGrid::getPathZone(Point position)
{
  for (PathZone& zone : zones)
  {
    if (zone.contains(position))
      return &zone;
  }
  return nullptr;
}

PathZone* ZoneGrid::getPathZoneById(unsigned int id)
{
  auto it = std::find(zones.begin(), zones.end(), id);

  return it == zones.end() ? nullptr : &(*it);
}

void ZoneGrid::connectCases(Point a, Point b)
{
  auto* caseA = getGridCase(a);
  auto* zoneA = getPathZone(a);
  auto* caseB = getGridCase(b);
  auto* zoneB = getPathZone(b);

  if (caseA && caseB && zoneA && zoneB && caseA->connectionWith(caseB) == nullptr)
  {
    caseA->connectWith(caseB);
    Reachability::invalidate();
    if (zoneA != zoneB)
    {
      zoneA->addExitTowards(zoneB, {caseA, caseB});
      zoneB->addExitTowards(zoneA, {caseB, caseA});
    }
  }
}

void ZoneGrid::disconnectCases(Point a, Point b)
{
  auto* caseA = getGridCase(a);
  auto* zoneA = getPathZone(a);
  auto* caseB = getGridCase(b);
  auto* zoneB = getPathZone(b);

  if (caseA && caseB && caseA->connectionWith(caseB) != nullptr)
  {
    caseA->disconnectFrom(caseB);
    Reachability::invalidate();
    if (zoneA != zoneB)
    {
      zoneA->removeExitTowards(zoneB, {caseA, caseB});
      zoneB->removeExitTowards(zoneA, {caseB, caseA});
    }
  }
}

bool ZoneGrid::findPath(Point from, Point to, QList<Point>& path, CharacterMovement* character)
{
  return findPath(from, QVector<Point>{to}, path, character);
}

QVector<int> ZoneGrid::actionPointCosts(Point from, const QList<Point>& path, const CharacterMovement* actor)
{
  QVector<int>      costs;
  QSet<const void*> openedDoors;
  const auto*       current = getGridCase(from);
  int               total = 0;

  costs.reserve(path.size());
  for (const Point& point : path)
  {
    const auto* next       = getGridCase(point);
    const auto* connection = current && next ? current->connectionWith(next) : nullptr;

    if (connection)
    {
      total += connection->getMovementCost();
      if (connection->getDoorCost() > 0 && !openedDoors.contains(connection->doorway))
      {
        total += connection->getDoorCost();
        openedDoors.insert(connection->doorway);
      }
    }
    else
      total += 1;
    if (next && Pushing::isOccupiedByOther(*next, actor))
      total += Pushing::ApCost;
    costs.push_back(total);
    current = next;
  }
  return costs;
}

int ZoneGrid::actionPointCost(Point from, const QList<Point>& path, const CharacterMovement* actor)
{
  const auto costs = actionPointCosts(from, path, actor);

  return costs.isEmpty() ? 0 : costs.last();
}
