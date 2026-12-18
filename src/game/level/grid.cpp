#include "grid.h"
#include "game/characters/actionqueue.h"
#include "tilemap/tilemap.h"
#include "game.h"
#include "game/dices.hpp"
#include "game/objects/elevator.h"
#include <cmath>

LevelGrid* getFloorGrid(unsigned char floor)
{
  auto* level = LevelTask::get();

  return level ? level->getFloorGrid(floor) : nullptr;
}

GridComponent::GridComponent(QObject *parent) : ParentType(parent)
{
  grid = new LevelGrid(this);
}

void GridComponent::load(const QJsonObject& data)
{
  auto* tilemap = new TileMap(this);

  if (tilemap->load(data["name"].toString()))
  {
    grid->initializeGrid(tilemap);
    floors.push_back(grid);
    for (FloorLayer* layer : tilemap->getFloors())
    {
      LevelGrid* floorGrid = new LevelGrid(this);

      floorGrid->initializeGrid(layer->getTileMap());
      if (!floorGrid->getTilemap()->getLayer("ground"))
        throw std::runtime_error("Missing ground layer in tilemap");
      floors.push_back(floorGrid);
    }
    connectRoofs();
    setCurrentFloor(data["currentFloor"].toInt(0));
    if (currentFloor == 0)
      emit floorChanged();
    pathfinding.prepareZoneGrid(floors);
    ParentType::load(data);
  }
  else
    throw std::runtime_error("Could not load tilemap");
}

void GridComponent::save(QJsonObject& data) const
{
  data["currentFloor"] = static_cast<int>(currentFloor);
  ParentType::save(data);
}

void GridComponent::setCurrentFloor(unsigned int value)
{
  if (value != static_cast<unsigned int>(currentFloor))
  {
    if (value >= getFloorCount())
      value = getFloorCount() - 1;
    currentFloor = static_cast<unsigned char>(value);
    emit floorChanged();
  }
}

void GridComponent::connectRoofs()
{
  QSet<TileLayer*> connected;

  for (LevelGrid* floorGrid : std::as_const(floors))
  {
    for (TileLayer* layer : floorGrid->getTilemap()->getRoofs())
    {
      if (!connected.contains(layer))
      {
        connect(layer, &TileLayer::visibleChanged, this, [this, layer]() { onRoofVisibilityChanged(layer); });
        connected.insert(layer);
      }
    }
  }
}

void GridComponent::onRoofVisibilityChanged(TileLayer* layer)
{
  TileMask* mask = getTileMap()->getMaskLayerFor(layer);

  for (DynamicObject* object : std::as_const(objects))
  {
    QPoint position = object->getPosition();

    if (object->getCurrentFloor() == currentFloor && mask->isInside(position.x(), position.y()))
      object->setVisible(!isHiddenByRoof(object));
  }
}

void GridComponent::registerDynamicObject(DynamicObject* object)
{
  spatialIndex.insert(object);
  connect(object, &DynamicObject::positionChanged, this, &GridComponent::onObjectMoved, Qt::UniqueConnection);
  connect(object, &DynamicObject::floorChanged, this, &GridComponent::onObjectMoved, Qt::UniqueConnection);
  if (object->isCharacter())
  {
    Character* character = reinterpret_cast<Character*>(object);

    characterObservers.insert(character, {
      connect(character, &Character::died, this, [this, character]() { onCharacterDied(character); })
    });
  }
  else if (object->getObjectType() == "Elevator")
  {
    Elevator* elevator = reinterpret_cast<Elevator*>(object);

    connect(this, &GridComponent::floorChanged, elevator, &Elevator::onLevelFloorChanged);
    elevator->connectCases();
  }
  objectObservers.insert(object, {
    connect(object, &DynamicObject::blocksPathChanged, this, std::bind(&GridComponent::onPathBlockedChanged, this, object))
  });
  ParentType::registerDynamicObject(object);
}

void GridComponent::onObjectMoved()
{
  auto* object = qobject_cast<DynamicObject*>(sender());

  if (object)
    spatialIndex.update(object);
}

QVector<DynamicObject*> GridComponent::getDynamicObjectsInRange(QPoint center, float radius, unsigned char floor) const
{
  unsigned char objectFloor = floor != NULL_FLOOR ? floor : currentFloor;

  return spatialIndex.getObjectsInRange(center, radius, objectFloor);
}

QVector<Character*> GridComponent::getCharactersInRange(QPoint center, float radius, unsigned char floor) const
{
  unsigned char           objectFloor = floor != NULL_FLOOR ? floor : currentFloor;
  QVector<DynamicObject*> objects = spatialIndex.getObjectsInRange(center, radius, objectFloor, true);
  QVector<Character*>     characters;

  characters.reserve(objects.size());
  for (DynamicObject* object : objects)
    characters << reinterpret_cast<Character*>(object);
  return characters;
}

void GridComponent::unregisterDynamicObject(DynamicObject* object)
{
  spatialIndex.remove(object);
  disconnect(object, &DynamicObject::positionChanged, this, &GridComponent::onObjectMoved);
  disconnect(object, &DynamicObject::floorChanged, this, &GridComponent::onObjectMoved);
  if (object->isCharacter())
  {
    Character* character = reinterpret_cast<Character*>(object);

    character->rcurrentPath().clear();
    character->onIdle();
    for (auto observer : characterObservers.value(character))
      disconnect(observer);
    characterObservers.remove(character);
  }
  else if (object->getObjectType() == "Elevator")
  {
    Elevator* elevator = reinterpret_cast<Elevator*>(object);

    disconnect(this, &GridComponent::floorChanged, elevator, &Elevator::onLevelFloorChanged);
    elevator->disconnectCases();
  }
  for (auto observer : objectObservers.value(object))
    disconnect(observer);
  setBlockPathBeahviour(object, false);
  ParentType::unregisterDynamicObject(object);
}

void GridComponent::addCharacterObserver(Character* character, QMetaObject::Connection observer)
{
  characterObservers[character].push_back(observer);
}

DynamicObject* GridComponent::getOccupantAt(QPoint casePosition, unsigned char caseFloor)
{
  if (caseFloor >= floors.size())
    caseFloor = currentFloor;
  return getFloorGrid(caseFloor)->getOccupant(casePosition.x(), casePosition.y());
}

void GridComponent::onCharacterDied(Character*)
{
}

void GridComponent::onPathBlockedChanged(DynamicObject* object)
{
  setBlockPathBeahviour(object, object->isBlockingPath());
}

void GridComponent::setBlockPathBeahviour(DynamicObject* object, bool blockPath)
{
  Point point = object->getPoint();
  auto* grid = getFloorGrid(point.z);

  if (grid)
  {
    if (blockPath)
      grid->insertObject(object, point.x, point.y);
    else
      grid->removeObject(object);
  }
}

void GridComponent::setCharacterPosition(Character* character, int x, int y, unsigned char objectFloor)
{
  LevelGrid* grid;

  if (objectFloor == NULL_FLOOR)
    objectFloor = static_cast<unsigned char>(character->getCurrentFloor());
  grid = getFloorGrid(objectFloor);
  if (grid)
  {
    character->rcurrentPath().clear();
    setObjectPosition(character, x, y, objectFloor);
  }
}

TileZone* GridComponent::getDefaultEntryZone() const
{
  for (auto* zone : floors.at(0)->getTilemap()->getZones())
  {
    if (zone->getType() == "entry" && zone->getIsDefault())
      return zone;
  }
  return nullptr;
}

bool GridComponent::moveCharacterToZone(Character* character, const QString& zoneName, unsigned char objectFloor)
{
  const TileZone* zone;

  if (objectFloor >= getFloors().size())
    objectFloor = this->floor;
  zone = zoneName == ""
      ? getDefaultEntryZone()
      : getFloorGrid(objectFloor)->getTilemap()->getZone(zoneName);
  return moveCharacterToZone(character, zone);
}

Point GridComponent::getRandomUnoccupiedTileFromZone(const TileZone* zone) const
{
  if (zone)
  {
    auto candidates = zone->getPositions();
    LevelGrid* grid = getFloorGrid(static_cast<unsigned char>(zone->getFloor()));

    while (candidates.size() > 0 && grid)
    {
      const int randomValue = Dices::Throw(static_cast<unsigned int>(candidates.size() - 1));
      QPoint candidate = candidates.takeAt(randomValue) + zone->getOffset();

      if (!grid->isOccupied(candidate.x(), candidate.y()))
        return Point{candidate.x(), candidate.y(), static_cast<unsigned char>(zone->getFloor())};
    }
  }
  return Point{-1, -1, NULL_FLOOR};
}

bool GridComponent::moveCharacterToZone(Character* character, const TileZone* zone)
{
  if (character && zone)
  {
    Point coordinates = getRandomUnoccupiedTileFromZone(zone);

    if (!coordinates.isInvalid())
    {
      setCharacterPosition(character, coordinates.x, coordinates.y, coordinates.z);
      return true;
    }
    qDebug() << "GridComponent::moveCharacterToZone: could not find teleport" << character->getPath() << ": no cases available in zone | candidate count:" << zone->getPositionCount();
  }
  else
    qDebug() << "GridComponent::moveCharacterToZone: invalid parameters" << character << zone;
  return false;
}

bool GridComponent::insertPartyIntoZone(CharacterParty* party, const QString& zoneName)
{
  if (party)
  {
    TileZone* zone;

    if (zoneName == "")
      zone = getTileZone([](const TileZone& candidate) { return candidate.getIsDefault(); });
    else
      zone = getTileZone([zoneName](const TileZone& candidate) { return candidate.getName() == zoneName; });
    qDebug() << "GridComponent::insertPartyIntoZone" << party << zoneName << zone;
    return zone && party->insertIntoZone(this, zone);
  }
  return false;
}

QPoint GridComponent::getTilePosition(QPoint tilePosition) const
{
  return getTileMap()->getPointFor(tilePosition.x(), tilePosition.y());
}

void GridComponent::setObjectPosition(DynamicObject* object, int x, int y, unsigned char objectFloor)
{
  if (objectFloor >= getFloors().size())
    objectFloor = static_cast<unsigned char>(object->getCurrentFloor());
  setGridObjectPosition(object, x, y, objectFloor);
  if (!object->isFloating())
    setRenderObjectPosition(object, x, y);
}

void GridComponent::setGridObjectPosition(DynamicObject* object, int x, int y, unsigned char objectFloor)
{
  LevelGrid* grid = getFloorGrid(objectFloor);
  LevelGrid* lastGrid;

  if (!grid)
  {
    qDebug() << getPath() << "::setGridObjectPosition: unvalid floor" << static_cast<int>(objectFloor);
    return ;
  }
  if (object->getCurrentFloor() == objectFloor)
    grid->moveObject(object, x, y);
  else
  {
    lastGrid = getFloorGrid(object->getCurrentFloor());
    if (lastGrid)
      lastGrid->removeObject(object);
    grid->insertObject(object, x, y);
  }
  grid->triggerZone(object, x, y);
}

void GridComponent::setRenderObjectPosition(DynamicObject* object, int x, int y)
{
  LevelGrid* grid = getFloorGrid(object->getCurrentFloor());

  if (grid)
  {
    QPoint renderPosition = getRenderPositionForTile(x, y, static_cast<unsigned char>(object->getCurrentFloor()));

    if (object->isCharacter())
      renderPosition.ry() -= grid->getTilemap()->getTileSize().height() / 4;
    object->setRenderPosition(renderPosition);
  }
}

QPoint GridComponent::getAdjustedOffsetFor(const DynamicObject* object) const
{
  if (object)
  {
    QSize  tileSize = getTileMap()->getTileSize();
    QPoint offset   = object->getSpritePosition();

    if (!object->isFloating())
    {
      const QRect rect        = object->getClippedRect();
      const auto  extraHeight = rect.height() - tileSize.height();

      return QPoint(
        offset.x() + (tileSize.width() / 2 - rect.width() / 2),
        offset.y() - extraHeight
      );
    }
    return offset;
  }
  return QPoint(0, 0);
}

TileLayer* GridComponent::getRoofFor(const DynamicObject* object) const
{
  QPoint position = object->getPosition();
  LevelGrid* grid = getFloorGrid(object->getCurrentFloor());

  if (grid)
  {
    TileMap* tilemap = grid->getTilemap();

    for (TileLayer* layer : tilemap->getRoofs())
    {
      TileMask* mask = tilemap->getMaskLayerFor(layer);

      if (mask->isInside(position.x(), position.y()))
        return layer;
    }
  }
  return nullptr;
}

bool GridComponent::isUndergroundFloor(unsigned char floor) const
{
  LevelGrid* root    = getFloorGrid(static_cast<unsigned char>(0));
  TileMap*   tilemap = root ? root->getTilemap() : nullptr;

  if (!tilemap || floor == 0 || floor > tilemap->getFloors().size())
    return false;
  return tilemap->getFloors().at(floor - 1)->isUnderground();
}

bool GridComponent::isHiddenByRoof(const DynamicObject* object) const
{
  QPoint position = object->getPosition();
  LevelGrid* grid = getFloorGrid(object->getCurrentFloor());

  if (grid)
  {
    TileMap* tilemap = grid->getTilemap();

    for (TileLayer* layer : tilemap->getRoofs())
    {
      if (layer->isVisible() && tilemap->getMaskLayerFor(layer)->isInside(position.x(), position.y()))
        return true;
    }
  }
  return false;
}

QJSValue GridComponent::getDynamicObjectsAt(int x, int y, unsigned int floor_) const
{
  auto&         scriptEngine = Game::get()->getScriptEngine();
  unsigned char objectFloor = static_cast<int>(floor_) < floors.size() ? static_cast<unsigned char>(floor_) : currentFloor;
  QJSValue      result = scriptEngine.newArray();
  QJSValue      push = result.property("push");
  QPoint        position(x, y);
  const auto    objectList = findDynamicObjects(
    [position, objectFloor](DynamicObject& object) { return object.getPosition() == position && object.getCurrentFloor() == objectFloor; }
  );

  for (DynamicObject* object : objectList)
    push.callWithInstance(result, QJSValueList() << object->asJSValue());
  return result;
}

QVector<DynamicObject*> GridComponent::getDynamicObjectsAt(Point position) const
{
  return findDynamicObjects(
    [position](DynamicObject& object) { return object.getPoint() == position; }
  );
}

QPoint makeRenderPosition(QPoint offset, QPoint currentPosition, QSize tileSize);

QPoint GridComponent::getRenderPositionForTile(int x, int y, unsigned char z)
{
  auto* grid  = z != NULL_FLOOR ? getFloorGrid(z) : getGrid();

  if (grid)
  {
    auto* layer = grid  ? grid->getTilemap()->getLayer("ground") : nullptr;
    auto* tile  = layer ? layer->getTile(x, y) : nullptr;

    if (!tile)
      return makeRenderPosition(QPoint(), QPoint(x, y), grid->getTilemap()->getTileSize());
    return tile->getRenderPosition();
  }
  return QPoint();
}

float GridComponent::getDistance(QPoint pa, QPoint pb) const
{
  return std::sqrt(static_cast<float>(getSquaredDistance(pa, pb)));
}

QPoint GridComponent::getClosestPosition(const TileZone* zone, QPoint ref) const
{
  QPoint result(ref);

  if (zone)
  {
    int size = zone->getPositionCount();
    float bestMatch = 0.f;

    for (int i = 0 ; i < size ; ++i)
    {
      QPoint candidate = zone->getPositionAt(i);
      float candidateMatch = getDistance(candidate, ref);

      if (bestMatch == 0.f || candidateMatch < bestMatch)
      {
        result = candidate;
        bestMatch = candidateMatch;
      }
    }
  }
  return result;
}

int GridComponent::getVisionQuality(int ax, int ay, int bx, int by) const
{
  return getGrid()->getVisionQuality(ax, ay, bx, by);
}

QJSValue GridComponent::getCharactersBetween(int ax, int ay, int bx, int by, unsigned int floor) const
{
  QJSValue   result = Game::get()->getScriptEngine().newArray();
  QJSValue   push = result.property("push");
  LevelGrid* grid = floor == NULL_FLOOR ? getGrid() : getFloorGrid(floor);

  if (grid)
  {
    for (auto* object : grid->getCharactersBetween({ax, ay}, {bx, by}))
      push.callWithInstance(result, QJSValueList() << object->asJSValue());
  }
  return result;
}

TileZone* GridComponent::getTileZone(std::function<bool (const TileZone&)> compare) const
{
  for (LevelGrid* grid : floors)
  {
    for (TileZone* candidate : grid->getTilemap()->getZones())
    {
      if (compare(*candidate))
        return candidate;
    }
  }
  return nullptr;
}

TileZone* GridComponent::getTileZone(const QString& zoneName) const
{
  return getTileZone([zoneName](const TileZone& candidate) { return candidate.getName() == zoneName; });
}

bool GridComponent::isRenderedBefore(const DynamicObject* a, const DynamicObject* b)
{
  QPoint posA = a->getPosition();
  QPoint posB = b->getPosition();

  if (posA.x() == posB.x())
    return posA.y() > posB.y();
  return posA.x() > posB.x();
}
