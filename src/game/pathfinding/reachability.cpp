#include "reachability.h"
#include "zonegrid.h"
#include "dooraccesscache.h"
#include "tilemap/tilezone.h"

unsigned int Reachability::currentRevision = 1;

// Same rules as CaseContent::isBlocked, except that characters are not obstacles
static bool isObstructed(const LevelGrid::CaseContent& gridCase)
{
  // Occupied without an occupant means the tilemap put a block there
  if (gridCase.obstacle || (gridCase.occupied && !gridCase.occupant))
    return true;
  for (const auto* zone : gridCase.zones)
  {
    if (zone->getAccessBlocked())
      return true;
  }
  return false;
}

// Spills a region id from origin to all the naturally connected tiles
static void fillRegion(LevelGrid::CaseContent* origin, int region)
{
  QVector<LevelGrid::CaseContent*> pending{origin};

  origin->region = region;
  while (!pending.isEmpty())
  {
    auto* gridCase = pending.takeLast();

    for (auto* connection : gridCase->connections)
    {
      auto* next = connection->getTargetFor(gridCase);

      if (!connection->doorway && next->region < 0 && !isObstructed(*next))
      {
        next->region = region;
        pending.push_back(next);
      }
    }
  }
}

struct FillState
{
  QVector<LevelGrid::CaseContent*> cases;
  int regionCount = 0;
};

static FillState fillRegions(ZoneGrid& grid)
{
  FillState state;

  for (LevelGrid* level : std::as_const(grid.levels))
  {
    level->eachCase([&state](int, int, LevelGrid::CaseContent& gridCase)
    {
      gridCase.region = -1;
      state.cases.push_back(&gridCase);
    });
  }
  for (auto* gridCase : std::as_const(state.cases))
  {
    if (gridCase->region < 0 && !isObstructed(*gridCase))
      fillRegion(gridCase, state.regionCount++);
  }
  return state;
}

static Reachability::DoorLinks findRegionLinks(FillState& fillState)
{
  Reachability::DoorLinks links;

  links.resize(fillState.regionCount);
  for (auto* gridCase : std::as_const(fillState.cases))
  {
    if (gridCase->region >= 0) [[likely]]
    {
      for (auto* connection : gridCase->connections)
      {
        const int toRegion = connection->doorway ? connection->getTargetFor(gridCase)->region : -1;

        if (toRegion >= 0 && toRegion != gridCase->region)
          links[gridCase->region].push_back({toRegion, connection->doorway});
      }
    }
  }
  return links;
}

void Reachability::build(ZoneGrid& grid)
{
  FillState fillState = fillRegions(grid);

  links         = findRegionLinks(fillState);
  builtRevision = currentRevision;
}

// Walks the region graph from `from`, until every wanted region has been found
QVector<bool> Reachability::visitRegions(int from, QVector<int> wanted, CharacterMovement* character) const
{
  QVector<bool> visited(links.size(), false);
  QVector<int>  pending{from};

  visited[from] = true;
  wanted.removeAll(from);
  while (!pending.isEmpty() && !wanted.isEmpty())
  {
    const int region = pending.takeLast();

    for (const DoorLink& link : links.at(region))
    {
      if (!visited.at(link.region) && DoorAccessCache::canGoThrough(link.door, reinterpret_cast<Character*>(character)))
      {
        visited[link.region] = true;
        wanted.removeAll(link.region);
        pending.push_back(link.region);
      }
    }
  }
  return visited;
}

QVector<Point> Reachability::filter(ZoneGrid& grid, Point from, const QVector<Point>& targets, CharacterMovement* character)
{
  const auto* origin = grid.getGridCase(from);
  QVector<Point> open, result;
  QVector<int>   openRegions, wanted;

  if (builtRevision != currentRevision) [[unlikely]]
    build(grid);
  // A path can never end on a blocked case, whoever is blocking it
  for (const Point& target : targets)
  {
    const auto* gridCase = grid.getGridCase(target);

    if (gridCase && !gridCase->isBlocked())
    {
      open.push_back(target);
      openRegions.push_back(gridCase->region);
      if (gridCase->region >= 0 && !wanted.contains(gridCase->region))
        wanted.push_back(gridCase->region);
    }
  }
  // Result can only be relevant if origin is accessible, otherwise let A* solve it
  if (origin && origin->region >= 0) [[likely]]
  {
    const QVector<bool> visited = visitRegions(origin->region, wanted, character);

    for (int i = 0 ; i < open.size() ; ++i)
    {
      const int region = openRegions.at(i);

      if (region < 0 || visited.at(region))
        result.push_back(open.at(i));
    }
  }
  else
    result = open;
  return result;
}
