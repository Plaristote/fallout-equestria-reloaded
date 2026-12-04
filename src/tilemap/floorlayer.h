#ifndef FLOORLAYER_H
#define FLOORLAYER_H

#include "tilelayer.h"

class TileMap;

class FloorLayer : public TileLayer
{
  Q_OBJECT
public:
  explicit FloorLayer(QObject *parent = nullptr);

  void load(const QJsonObject& object, const TileMap* parent, unsigned char floor);

  TileMap* getTileMap() const { return tilemap; }
  bool isUnderground() const { return underground; }
  int getElevation() const { return -offset.y(); }

  void renderToImage(QImage& image, QPoint origin) override;

private:
  QPoint getWorldShift() const;

  bool          underground;
  unsigned char floor;
  TileMap*      tilemap;
  Tile          dummyTile;
};

#endif // FLOORLAYER_H
