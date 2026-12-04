#include "floorlayer.h"
#include "tilemap.h"
#include "properties.h"
#include <QJsonArray>

FloorLayer::FloorLayer(QObject *parent) : TileLayer(parent)
{

}

void FloorLayer::load(const QJsonObject& object, const TileMap* parent, unsigned char floor)
{
  QVector<TileLayer*> allLayers;
  QVariantMap properties = loadTiledProperties(object, parent->getTiledVersion());

  name = "floor_" + object["name"].toString();
  offset.setX(object["offsetx"].toInt() - parent->tileSize.width() / 2);
  offset.setY(object["offsety"].toInt() - parent->tileSize.height() / 2 + 15);
  underground = properties.contains("underground") && properties["underground"].toBool();
  tilemap              = new TileMap(this);
  tilemap->tilesets    = parent->tilesets;
  tilemap->textureList = parent->textureList;
  tilemap->tileSize    = parent->tileSize;
  tilemap->mapSize     = parent->mapSize;
  tilemap->floor       = floor;
  tilemap->loadLayers(object["layers"].toArray());
  allLayers.append(tilemap->getLayers());
  allLayers.append(tilemap->getRoofs().toVector());
  initialize(tilemap->mapSize);
  dirtyRenderRect = dirtyRenderSize = false;
  renderRect = tilemap->getContentRect().translated(getWorldShift());
  renderSize = renderRect.size();
  for (QJsonValue property : object["properties"].toArray())
  {
    QString propertyName = property["name"].toString();
    QJsonValue value = property["value"];

    if (propertyName == "zone")
      zoneName = value.toString();
  }
  for (int x = 0 ; x < tilemap->getSize().width() ; ++x)
  {
    for (int y = 0 ; y < tilemap->getSize().height() ; ++y)
    {
      for (TileLayer* layer : allLayers)
      {
        if (layer->getTile(x, y) != nullptr && !layer->getName().startsWith("wall"))
        {
          tiles[y * size.width() + x] = &dummyTile;
          break ;
        }
      }
    }
  }
}

QPoint FloorLayer::getWorldShift() const
{
  const QSize  tileSize = tilemap->getTileSize();
  const QPoint floorsOffset(tileSize.width() / 2 + 2, tileSize.height() * 2 + 2);
  const int    wallHeight = tileSize.height() * 2;

  return offset + floorsOffset - QPoint(0, wallHeight);
}

void FloorLayer::renderToImage(QImage& image, QPoint origin)
{
  tilemap->renderToImage(image, origin - getWorldShift());
}
