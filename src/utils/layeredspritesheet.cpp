#include "layeredspritesheet.h"
#include <QPainter>
#include <QSaveFile>

LayeredSpriteSheet::LayeredSpriteSheet(QSize size) : QImage(size, QImage::Format_ARGB32)
{
  fill(Qt::transparent);
}

void LayeredSpriteSheet::addLayer(const QImage& source)
{
  QPainter painter;

  painter.begin(this);
  painter.drawImage(0, 0, source);
  painter.end();
}

void LayeredSpriteSheet::addColorLayer(QColor color, const QImage& mask)
{
  if (!color.isValid() || color.alpha() == 0 || mask.isNull())
    return ;
  const QImage source = mask.convertToFormat(QImage::Format_ARGB32);
  const QRgb   tint   = color.rgba();
  const int    width  = std::min(this->width(),  source.width());
  const int    height = std::min(this->height(), source.height());
  QImage       colorLayer(size(), QImage::Format_ARGB32);

  colorLayer.fill(Qt::transparent);
  for (int y = 0 ; y < height ; ++y)
  {
    const QRgb* input  = reinterpret_cast<const QRgb*>(source.constScanLine(y));
    QRgb*       output = reinterpret_cast<QRgb*>(colorLayer.scanLine(y));

    for (int x = 0 ; x < width ; ++x)
    {
      bool notTransparent = qAlpha(input[x]) != 0;
      bool notBlack       = (input[x] & RGB_MASK) != 0;

      if (notTransparent && notBlack)
        output[x] = tint;
    }
  }
  addLayer(colorLayer);
}

bool LayeredSpriteSheet::save(const QString& path, const QString& format)
{
  QSaveFile file(path);

  if (file.open(QIODevice::WriteOnly))
  {
    return QImage::save(&file, format.toLatin1().constData())
        && file.commit();;
  }
  return false;
}
