#pragma once
#include "../pathfinding/blastwave.h"
#include "../pathfinding/levelgrid.h"
#include "../objects/doorway.h"

struct LevelBlastWaveMedium : public BlastWave::Medium
{
  LevelGrid&             grid;
  QVector<Doorway*>      doors;
  QSet<DynamicObject*>   struck;

  LevelBlastWaveMedium(LevelGrid& grid) : grid(grid) {}

  LevelGrid::CaseContent* gridCase(BlastWave::Cell cell) const
  {
    return grid.getGridCase(cell.x, cell.y);
  }

  bool contains(BlastWave::Cell cell) const override
  {
    const QSize size = grid.getSize();

    return cell.x >= 0 && cell.y >= 0 && cell.x < size.width() && cell.y < size.height();
  }

  Doorway* doorBetween(BlastWave::Cell a, BlastWave::Cell b) const
  {
    for (Doorway* door : doors)
    {
      const QPoint position = door->getPosition();
      QPoint       facing = position;

      switch (door->getOrientation())
      {
      case OrientedSprite::UpperDir:  facing.ry() -= 1; break ;
      case OrientedSprite::BottomDir: facing.ry() += 1; break ;
      case OrientedSprite::LeftDir:   facing.rx() -= 1; break ;
      case OrientedSprite::RightDir:  facing.rx() += 1; break ;
      default: continue ;
      }
      if ((position == QPoint(a.x, a.y) && facing == QPoint(b.x, b.y)) ||
          (position == QPoint(b.x, b.y) && facing == QPoint(a.x, a.y)))
        return door;
    }
    return nullptr;
  }

  // The doorway writes its own cover on its case: it must not count as a case cover on top of the edge
  bool hasEdgeDoor(BlastWave::Cell cell) const
  {
    for (Doorway* door : doors)
    {
      if (door->getPosition() == QPoint(cell.x, cell.y))
        return true;
    }
    return false;
  }

  int caseCover(BlastWave::Cell cell) const override
  {
    const auto* content = gridCase(cell);
    int cover = 0;

    if (!content)
      return 0;
    if (!hasEdgeDoor(cell))
      cover = content->cover;
    if (content->occupant && !doors.contains(qobject_cast<Doorway*>(content->occupant)))
      cover = std::max(cover, content->occupant->getCoverValue());
    return cover;
  }

  // Horizontal walls are on the bottom edge of their case, vertical walls on the right edge
  int edgeCover(BlastWave::Cell a, BlastWave::Cell b) const override
  {
    const bool horizontalMove = a.y == b.y;
    const auto* content = gridCase(horizontalMove ? (a.x < b.x ? a : b) : (a.y < b.y ? a : b));
    const Doorway* door = doorBetween(a, b);
    int cover = 0;

    if (content)
    {
      if (horizontalMove && content->vwall)
        cover = content->vcover;
      else if (!horizontalMove && content->hwall)
        cover = content->hcover;
    }
    if (door)
      cover = std::max(cover, door->getCoverValue());
    return cover;
  }

  bool isSolid(BlastWave::Cell cell) const override
  {
    const auto* content = gridCase(cell);

    return content && content->block && content->cover >= 100 && !hasEdgeDoor(cell);
  }

  void onEdgeReached(BlastWave::Cell a, BlastWave::Cell b) override
  {
    Doorway* door = doorBetween(a, b);

    if (door)
      struck.insert(door);
  }
};
