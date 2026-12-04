#include "tilemap.h"
#include <QPainter>

static QRect wallRect(const TileMap& tilemap, const Tile* tile, int x, int y)
{
  const QPoint raise(0, tile->getRect().height() - tilemap.getTileSize().height());

  return QRect(tilemap.getPointFor(x, y) - raise, tile->getRect().size());
}

template<typename Callback>
static void eachWallTile(TileMap& tilemap, Callback callback)
{
  const QSize mapSize = tilemap.getSize();
  TileLayer* vwalls = tilemap.getLayer("walls-v");
  TileLayer* hwalls = tilemap.getLayer("walls-h");
  TileLayer* blocks = tilemap.getLayer("blocks");

  for (int x = 0 ; x < mapSize.width() ; ++x)
  {
    for (int y = 0 ; y < mapSize.height() ; ++y)
    {
      Tile* block = blocks ? blocks->getTile(x, y) : nullptr;
      Tile* vwall = vwalls ? vwalls->getTile(x, y) : nullptr;
      Tile* hwall = hwalls ? hwalls->getTile(x, y) : nullptr;

      for (Tile* tile : QVector<Tile*>{block, vwall, hwall})
      {
        if (tile)
          callback(tile, wallRect(tilemap, tile, x, y));
      }
    }
  }
}

static void renderTilemapWalls(TileMap& tilemap, QImage& image, QPoint origin)
{
  QPainter painter;

  painter.begin(&image);
  eachWallTile(tilemap, [&painter, origin](Tile* tile, QRect rect)
  {
    painter.drawImage(rect.translated(-origin), tile->getTexture(), tile->getRect());
  });
  painter.end();
}

static QList<TileLayer*> ownRoofs(const QList<TileLayer*>& roofs)
{
  QList<TileLayer*> result;

  for (TileLayer* roof : roofs)
  {
    if (!qobject_cast<FloorLayer*>(roof))
      result << roof;
  }
  return result;
}

QRect TileMap::getContentRect()
{
  QRect result;
  QList<TileLayer*> tileLayers = ownRoofs(roofs);

  if (TileLayer* ground = getLayer("ground"))
    tileLayers << ground;
  for (TileLayer* layer : std::as_const(tileLayers))
  {
    for (int x = 0 ; x < layer->getSize().width() ; ++x)
    {
      for (int y = 0 ; y < layer->getSize().height() ; ++y)
      {
        if (Tile* tile = layer->getTile(x, y))
          result |= tile->getRenderRect();
      }
    }
  }
  eachWallTile(*this, [&result](Tile*, QRect rect) { result |= rect; });
  return result;
}

void TileMap::renderToImage(QImage& image, QPoint origin)
{
  TileLayer* ground = getLayer("ground");

  if (ground)
    ground->renderToImage(image, origin);
  renderTilemapWalls(*this, image, origin);
  for (TileLayer* roof : ownRoofs(roofs))
    roof->renderToImage(image, origin);
}
