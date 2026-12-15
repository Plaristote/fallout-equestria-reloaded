#include "grid.h"
#include "blastwave.h"
#include "tilemap/tilemap.h"
#include "game.h"
#include <QRandomGenerator>
#include <QSet>

static bool rollCover(int cover)
{
  return QRandomGenerator::global()->bounded(100) >= cover;
}

static bool isOrientedDoor(const DynamicObject& candidate, unsigned char floor)
{
  if (candidate.getCurrentFloor() == floor)
  {
    const Doorway* door = qobject_cast<const Doorway*>(&candidate);

    if (door && !door->hasControlZone())
      return true;
  }
  return false;
}

static bool isReached(const DynamicObject& candidate, unsigned char floor, const QSet<QPoint>& reached)
{
  return !candidate.isPhased() && candidate.getCurrentFloor() == floor && reached.contains(candidate.getPosition());
}

static QJSValue toJavaScript(const BlastWave::Result blast, QSet<DynamicObject*>& hit)
{
  QJSEngine& scriptEngine = Game::get()->getScriptEngine();
  QJSValue   result       = scriptEngine.newObject();
  QJSValue   origin       = scriptEngine.newObject();
  QJSValue   positions    = scriptEngine.newArray();
  QJSValue   objects      = scriptEngine.newArray();

  for (const BlastWave::Cell& cell : blast.cases)
  {
    QJSValue position = scriptEngine.newObject();

    position.setProperty("x", cell.x);
    position.setProperty("y", cell.y);
    positions.setProperty(positions.property("length").toUInt(), position);
  }
  for (DynamicObject* object : std::as_const(hit))
    objects.setProperty(objects.property("length").toUInt(), object->asJSValue());
  origin.setProperty("x", blast.origin.x);
  origin.setProperty("y", blast.origin.y);
  result.setProperty("origin", origin);
  result.setProperty("positions", positions);
  result.setProperty("objects", objects);
  return result;
}

void GridComponent::collectEdgeDoors(unsigned char doorFloor, QVector<Doorway*>& doors) const
{
  for (auto* door : findDynamicObjects(std::bind(isOrientedDoor, std::placeholders::_1, doorFloor)))
    doors.push_back(qobject_cast<Doorway*>(door));
}

QPoint GridComponent::getThrowLanding(int fromX, int fromY, int toX, int toY, unsigned int floor_) const
{
  unsigned char throwFloor = floor_ < getFloorCount() ? static_cast<unsigned char>(floor_) : currentFloor;
  LevelBlastWaveMedium medium(*getFloorGrid(throwFloor));

  collectEdgeDoors(throwFloor, medium.doors);
  // Projectiles are lobbed over partial covers: only full covers stop them
  const BlastWave::Cell landing = BlastWave::Propagation(medium, [](int) { return true; }).trace({fromX, fromY}, {toX, toY});

  return QPoint(landing.x, landing.y);
}

QJSValue GridComponent::getBlastArea(int x, int y, int radius, unsigned int floor_)
{
  QJSEngine&             scriptEngine = Game::get()->getScriptEngine();
  unsigned char          blastFloor   = floor_ < getFloorCount() ? static_cast<unsigned char>(floor_) : currentFloor;
  LevelGrid*             blastGrid    = getFloorGrid(blastFloor);
  LevelBlastWaveMedium   medium(*blastGrid);
  BlastWave::Propagation propagation(medium, std::bind(rollCover, std::placeholders::_1));
  BlastWave::Result      result;
  QSet<QPoint>           reached;

  collectEdgeDoors(blastFloor, medium.doors);
  result = propagation.run({x, y}, radius);
  for (const BlastWave::Cell& cell : result.cases)
  {
    reached.insert(QPoint(cell.x, cell.y));
    // TODO Objects with TileZone are hit through any case of their zone. Could use a flag to define the nature of the zone.
    for (TileZone* zone : grid->getZonesAt(QPoint(cell.x, cell.y)))
    {
      if (zone->getAccessBlocked() && zone->getOwner())
        medium.struck.insert(zone->getOwner());
    }
  }
  medium.struck.unite(
    findDynamicObjectSet(std::bind(isReached, std::placeholders::_1, blastFloor, std::ref(reached)))
  );
  return toJavaScript(result, medium.struck);
}
