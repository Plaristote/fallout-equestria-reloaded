#pragma once
#include <QRunnable>
#include <QSGTexture>
#include <memory>
#include "texturecache.h"
#include "daylightmask.h"

class GraphicsCleanupJob : public QRunnable
{
public:
  std::unique_ptr<TextureCache>         textureCache;
  std::unique_ptr<DaylightMaskRenderer> daylightMask;
  std::shared_ptr<QSGTexture>           dummyDarkMaskTexture;

  void run() override
  {
    daylightMask.reset();
    dummyDarkMaskTexture.reset();
    textureCache.reset();
  }
};
