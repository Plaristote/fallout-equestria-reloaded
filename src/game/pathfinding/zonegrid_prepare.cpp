#include "zonegrid.h"
#include <cmath>
#include <QDebug>
#include "tilemap/tilemap.h"
#define ZONE_GRANULARITY 10

static void detectZoneBoundaries(PathZone& zone)
{
  QPoint topLeft, bottomRight;
  auto it = zone.positions.begin();

  topLeft = bottomRight = *it;
  while (++it != zone.positions.end())
  {
    if (it->x() < topLeft.x())
      topLeft.setX(it->x());
    if (it->y() < topLeft.y())
      topLeft.setY(it->y());
    if (it->x() > bottomRight.x())
      bottomRight.setX(it->x());
    if (it->y() > bottomRight.y())
      bottomRight.setY(it->y());
  }
  zone.rect = QRect(topLeft, bottomRight);
}

static QVector<PathZone> makePathZonesFrom(QVector<LevelGrid::CaseContent*> missingCases)
{
  PathZone zone;
  QVector<PathZone> zoneList;
  QVector<LevelGrid::CaseContent*> aggregatedCases;

  if (missingCases.size() > 0)
  {
    // - start by registering the initial case
    // - aggregatedCases will then be progressively filled with explorable nodes
    zone.positions.push_back(missingCases.first()->position);
    zone.floor = missingCases.first()->position.z;
    aggregatedCases.push_back(*missingCases.begin());
    missingCases.pop_front();
    for (int caseIt = 0 ; caseIt < aggregatedCases.size() ; ++caseIt)
    {
      auto* currentCase = aggregatedCases[caseIt];

      // - loop over all the cases connected to the currentCase
      // - check if each candidate was part of the collected cases in step1
      // - if they are, add it to the explorable list, and remove it from the list o cases to check
      for (auto* caseConnection : currentCase->connections)
      {
        auto* candidateCase = caseConnection->getTargetFor(currentCase);
        auto it = std::find(missingCases.begin(), missingCases.end(), candidateCase);

        if (it != missingCases.end())
        {
          zone.positions.push_back(candidateCase->position);
          aggregatedCases.push_back(candidateCase);
          missingCases.erase(it);
        }
      }
    }

    // - loop over all the aggregated cases again
    // - find connections to cases that are not aggregated
    // - register these cases as connections to other zones
    for (auto* currentCase : aggregatedCases)
    {
      for (auto* caseConnection : currentCase->connections)
      {
        auto* candidateCase = caseConnection->getTargetFor(currentCase);
        auto it = std::find(aggregatedCases.begin(), aggregatedCases.end(), candidateCase);

        if (it == aggregatedCases.end())
          zone.exits.push_back({currentCase, candidateCase});
      }
    }
    detectZoneBoundaries(zone);
    if (zone.positions.size() > 1 || zone.exits.size() > 0)
      zoneList << zone;
    zoneList << makePathZonesFrom(missingCases);
  }
  return zoneList;
}

static QPoint findUpperLeftPoint(const QVector<LevelGrid::CaseContent*>& cases)
{
  QPoint result = cases.first()->position;

  for (const LevelGrid::CaseContent* gridCase : cases)
  {
    result.setX(std::min(result.x(), gridCase->position.x));
    result.setY(std::min(result.y(), gridCase->position.y));
  }
  return result;
}

static QVector<PathZone> subdivideCases(const QVector<LevelGrid::CaseContent*>& cases, QPoint origin, int granularity)
{
  QMap<QPair<int, int>, QVector<LevelGrid::CaseContent*>> squares;
  QVector<PathZone> zones;

  for (auto* gridCase : cases)
  {
    const int x = (gridCase->position.x - origin.x()) / granularity;
    const int y = (gridCase->position.y - origin.y()) / granularity;

    squares[qMakePair(x, y)].push_back(gridCase);
  }
  for (const auto& square : std::as_const(squares))
    zones << makePathZonesFrom(square);
  return zones;
}

static QVector<LevelGrid::CaseContent*> takeCasesFrom(QVector<LevelGrid::CaseContent*>& cases, const TileZone& area)
{
  const auto& positions = area.getPositions();
  QVector<LevelGrid::CaseContent*> taken, left;

  for (auto* gridCase : std::as_const(cases))
  {
    if (positions.contains(gridCase->position))
      taken.push_back(gridCase);
    else
      left.push_back(gridCase);
  }
  cases = left;
  return taken;
}

static void prepareZoneGridForFloor(ZoneGrid& zoneGrid, LevelGrid* grid)
{
  QVector<LevelGrid::CaseContent*> remaining;

  for (int x = 0 ; x < grid->getSize().width() ; ++x)
  {
    for (int y = 0 ; y < grid->getSize().height() ; ++y)
    {
      auto* gridCase = grid->getGridCase(x, y);

      if (gridCase && gridCase->connections.size())
        remaining.push_back(gridCase);
    }
  }
  for (const TileZone* area : grid->getTilemap()->getPathfindindingZones())
  {
    const auto cases = takeCasesFrom(remaining, *area);
    const int  granularity = area->getGranularity();

    if (cases.isEmpty())
      continue ;
    // Granularity:
    // - < 0 -> keeps the area in one piece
    // - 0   -> uses default granularity
    // - > 0 -> subdivide the area in zones of granularity*granularity
    if (granularity < 0)
      zoneGrid.zones << makePathZonesFrom(cases);
    else
      zoneGrid.zones << subdivideCases(cases, findUpperLeftPoint(cases), granularity > 0 ? granularity : ZONE_GRANULARITY);
  }
  zoneGrid.zones << subdivideCases(remaining, QPoint(0, 0), ZONE_GRANULARITY);
}

static void connectPathZones(PathZone& zone, QVector<PathZone>& zones)
{
  for (const PathZone::Connection& exit : zone.exits)
  {
    for (PathZone& candidate : zones)
    {
      if (candidate.contains(exit.second->position))
      {
        auto it = zone.connections.find(&candidate);

        if (it == zone.connections.end())
          zone.connections.insert(&candidate, {exit});
        else
          it->push_back(exit);
      }
    }
  }
}

void ZoneGrid::prepareZoneGrid(QVector<LevelGrid*> grids)
{
  unsigned int n = 1;

  levels = grids;
  Reachability::invalidate();
  for (LevelGrid* grid : grids)
    prepareZoneGridForFloor(*this, grid);
  for (PathZone& zone : zones)
  {
    zone.id = n++;
    connectPathZones(zone, zones);
  }
}
