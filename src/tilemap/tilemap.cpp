#include "tilemap.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QFile>
#include <QDebug>

static const QString tilemapsPath = "./assets/tilemaps/";

const QMap<QString, TileMap::LayerFolderLoader> TileMap::loaders = {
  {"zones",       &TileMap::loadZoneFolder},
  {"roofs",       &TileMap::loadRoofFolder},
  {"walls",       &TileMap::loadWallFolder},
  {"floors",      &TileMap::loadFloorFolder},
  {"lights",      &TileMap::loadLightFolder},
  {"pathfinding", &TileMap::loadPathfinding}
};

TileMap::TileMap(QObject *parent) : QObject(parent)
{
}

void TileMap::addTileZone(TileZone* zone)
{
  if (zones.indexOf(zone) < 0)
  {
    zones << zone;
    emit zonesChanged();
  }
}

void TileMap::removeTileZone(TileZone* zone)
{
  if (zones.indexOf(zone) >= 0)
  {
    zones.removeAll(zone);
    emit zonesChanged();
  }
}

void TileMap::addLightLayer(TileLayer* zone)
{
  if (lights.indexOf(zone) < 0)
  {
    lights << zone;
    emit lightsChanged();
  }
}

void TileMap::removeLightLayer(TileLayer* zone)
{
  if (lights.indexOf(zone) >= 0)
  {
    lights.removeAll(zone);
    emit lightsChanged();
  }
}

bool TileMap::load(const QString& name)
{
  QFile sourceFile(tilemapsPath + name + ".json");

  if (sourceFile.open(QIODevice::ReadOnly))
  {
    QJsonDocument document = QJsonDocument::fromJson(sourceFile.readAll());

    tiledVersion = document["version"].toString();
    tileSize.setWidth(document["tilewidth"].toInt(0));
    tileSize.setHeight(document["tileheight"].toInt(0));
    mapSize.setWidth(document["width"].toInt(0));
    mapSize.setHeight(document["height"].toInt(0));
    loadTilesets(document["tilesets"].toArray());
    loadLayers(document["layers"].toArray());
    return true;
  }
  else
    qDebug() << "TileMap: failed to open tilemap" << (tilemapsPath + name + ".json");
  return false;
}

void TileMap::loadTilesets(const QJsonArray& tilesetsData)
{
  bool hasLightLayer = false;

  for (const QJsonValue& value : tilesetsData)
  {
    QJsonObject tilesetData = value.toObject();
    auto sourcePath = tilesetData["source"].toString();
    auto firstGid   = tilesetData["firstgid"].toInt(1);
    auto source     = tilemapsPath + sourcePath;
    auto* tileset   = new Tileset(this);

    if (tileset->load(source, firstGid))
      textureList << tileset->getSource();
    if (tilesets.count() > 0)
      tilesets.last()->overrideLastGid(firstGid - 1);
    tilesets.push_back(tileset);
    if (tileset->getName() == "lights")
      hasLightLayer = true;
  }
  if (!hasLightLayer)
    loadLightTileset();
}

int TileMap::getLastGid() const
{
  return tilesets.empty() ? 0 : tilesets.last()->getLastGid();
}

void TileMap::loadLightTileset()
{
  auto firstGid = getLastGid() + 1;
  auto source = tilemapsPath + "../tilesets/lights.json";
  auto* tileset = new Tileset(this);

  tilesets.push_back(tileset);
  if (tileset->load(source, firstGid))
    textureList << tileset->getSource();
}

void TileMap::loadLayers(const QJsonArray& layersData)
{
  for (const QJsonValue& value : layersData)
  {
    QJsonObject layerData = value.toObject();
    auto layerType = layerData["type"].toString();
    auto layerName = layerData["name"].toString();

    if (layerType == "tilelayer")
    {
      auto* layer = new TileLayer(this);

      layer->load(layerData, tilesets);
      layers.push_back(layer);
    }
    else
    {
      auto loader = loaders.find(layerName);

      if (loader != loaders.end())
        (this->**loader)(layerData);
    }
  }
  // Must be run after the walls folder and blocks layer have been loaded
  wallGroups = WallGroup::factory(*this);
}

void TileMap::loadLightFolder(const QJsonObject& layerData)
{
  const QJsonArray layersData = layerData["layers"].toArray();

  for (const QJsonValue& value : layersData)
  {
    QJsonObject layerData = value.toObject();
    auto* layer = new TileLayer(this);

    layer->load(layerData, tilesets);
    layer->setVisible(layerData["visible"].toBool(false));
    lights.push_back(layer);
  }
}

void TileMap::loadRoofFolder(const QJsonObject& layerData)
{
  const QJsonArray layersData = layerData["layers"].toArray();

  for (const QJsonValue& value : layersData)
  {
    QJsonObject roofLayerData = value.toObject();
    auto* roofLayer = new TileLayer(this);

    roofLayerData["offsetx"] = layerData["offsetx"].toInt() + roofLayerData["offsetx"].toInt();
    roofLayerData["offsety"] = layerData["offsety"].toInt() + roofLayerData["offsety"].toInt();
    roofLayer->load(roofLayerData, tilesets);
    roofs.push_back(roofLayer);
  }
}

void TileMap::loadZoneFolder(const QJsonObject& layerData)
{
  const QJsonArray layersData = layerData["layers"].toArray();

  for (const QJsonValue& value : layersData)
  {
    QJsonObject zoneData = value.toObject();
    auto* zone = new TileZone(this);

    zone->setFloor(floor);
    zone->load(zoneData, mapSize, tiledVersion);
    zones.push_back(zone);
  }
}

QJsonArray mergeLayerData(const QJsonArray& a, const QJsonArray& b)
{
  QJsonArray result;

  if (a.size() > 0 && b.size() > 0)
  {
    for (int i = 0 ; i < a.size() ; ++i)
    {
      int valueA = a[i].toInt();
      int valueB = b[i].toInt();

      result.push_back(valueA > 0 ? valueA : valueB);
    }
    return result;
  }
  return a.size() == 0 ? b : a;
}

void TileMap::loadWallFolder(const QJsonObject& layerData)
{
  const QJsonArray layersData = layerData["layers"].toArray();
  auto* wallsV = new TileLayer(this);
  auto* wallsH = new TileLayer(this);
  QStringList vDirections{"north", "south"};
  QStringList hDirections{"east", "west"};
  QJsonObject vLayer{{"name","walls-v"}};
  QJsonObject hLayer{{"name","walls-h"}};

  for (const QJsonValue& value : layersData)
  {
    QString name = value["name"].toString();
    QJsonObject* wallLayer;

    if (vDirections.contains(name, Qt::CaseInsensitive))
      wallLayer = &vLayer;
    else if (hDirections.contains(name, Qt::CaseInsensitive))
      wallLayer = &hLayer;
    else
    {
      qDebug() << "/!\\ Invalid wall layer" << name;
      continue ;
    }
    wallLayer->insert("width",  value["width"].toInt());
    wallLayer->insert("height", value["height"].toInt());
    wallLayer->insert("data",   mergeLayerData(value["data"].toArray(), wallLayer->value("data").toArray()));
  }
  wallsV->load(vLayer, tilesets);
  wallsH->load(hLayer, tilesets);
  layers.push_back(wallsV);
  layers.push_back(wallsH);
}

void TileMap::loadFloorFolder(const QJsonObject& layerData)
{
  const QJsonArray layersData = layerData["layers"].toArray();
  unsigned char floorCount = 0;

  for (const QJsonValue& value : layersData)
  {
    FloorLayer* floor = new FloorLayer(this);

    floor->load(value.toObject(), this, ++floorCount);
    floors.push_back(floor);
  }
  for (int i = 0 ; i < floors.size() ; ++i)
  {
    if (floors[i]->isUnderground())
      continue ;
    roofs.push_back(floors[i]);
    for (int j = i + 1 ; j < floors.size() ; ++j)
    {
      if (!floors[j]->isUnderground() && floors[j]->getElevation() > floors[i]->getElevation())
        floors[i]->getTileMap()->roofs.push_back(floors[j]);
    }
  }
}

void TileMap::loadPathfinding(const QJsonObject& layerData)
{
  const QJsonArray layersData = layerData["layers"].toArray();

  for (const QJsonValue& value : layersData)
  {
    TileZone* layer = new TileZone(this);

    layer->load(value.toObject(), mapSize, tiledVersion);
    pathfindindingZones.push_back(layer);
  }
}

Tileset* TileMap::getTileset(const QString &name) const
{
  for (Tileset* tileset : tilesets)
  {
    if (tileset->getName() == name)
      return tileset;
  }
  return nullptr;
}


TileLayer* TileMap::getLayer(const QString &name)
{
  for (TileLayer* layer : std::as_const(layers))
  {
    if (layer->getName() == name)
      return layer;
  }
  return nullptr;
}

TileLayer* TileMap::getRoofLayer(const QString &name)
{
  for (TileLayer* layer : std::as_const(roofs))
  {
    if (layer->getName() == name)
      return layer;
  }
  return nullptr;
}

TileLayer* TileMap::getLightLayer(const QString &name)
{
  for (TileLayer* layer : std::as_const(lights))
  {
    if (layer->getName() == name)
      return layer;
  }
  return nullptr;
}

static TileZone* getZone(const QList<TileZone*>& list, const QString& name)
{
  for (TileZone* zone : list)
  {
    if (zone->getName() == name)
      return zone;
  }
  return nullptr;

}

TileZone* TileMap::getZone(const QString& name)
{
  return ::getZone(zones, name);
}

TileMap* TileMap::getFloor(const QString& name)
{
  for (FloorLayer* floor : std::as_const(floors))
  {
    if (floor->getName() == name)
      return floor->getTileMap();
  }
  return nullptr;
}

QPoint TileMap::getPointFor(int x, int y) const
{
  return QPoint(
    x * tileSize.width()  / 2 - y * tileSize.width()  / 2,
    y * tileSize.height() / 2 + x * tileSize.height() / 2
  );
}

TileLayer* TileMap::getVisibleLightFor(int x, int y) const
{
  for (TileLayer* light : getLights())
  {
    if (light && light->isVisible() && light->getTile(x, y))
      return light;
  }
  return nullptr;
}

TileMask* TileMap::getMaskLayerFor(TileLayer* layer) const
{
  if (!layer->getZoneName().isEmpty())
  {
    TileMask* mask = ::getZone(pathfindindingZones, layer->getZoneName());

    if (!mask)
      mask = ::getZone(zones, layer->getZoneName());
    if (mask)
      return mask;
  }
  return layer;
}

void TileMap::renderToFile(const QString &filename)
{
  const QRect contentRect = getContentRect();
  QImage      image(contentRect.size(), QImage::Format_ARGB32);

  image.fill(Qt::transparent);
  renderToImage(image, contentRect.topLeft());
  image.save(filename, "png", 9);
}
