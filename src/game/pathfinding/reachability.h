#ifndef  REACHABILITY_H
# define REACHABILITY_H

# include <QVector>
# include "levelgrid.h"

class ZoneGrid;
class Doorway;
class CharacterMovement;

// Precomputes whether a character can walk from A to B to avoid needless A* runs
class Reachability
{
public:
  struct DoorLink
  {
    int      region;
    Doorway* door;
  };

  typedef QVector<DoorLink>        RegionDoorLinks;
  typedef QVector<RegionDoorLinks> DoorLinks;

  // Must be called whenever obstacles, blocked zones, door placement or case connections change.
  static void invalidate() { ++currentRevision; }

  // Returns the targets which may be reached from `from`, in their original order
  QVector<Point> filter(ZoneGrid&, Point from, const QVector<Point>& targets, CharacterMovement*);

private:
  void          build(ZoneGrid&);
  QVector<bool> visitRegions(int from, QVector<int> wanted, CharacterMovement*) const;

  DoorLinks           links;
  unsigned int        builtRevision = 0;
  static unsigned int currentRevision;
};

#endif // REACHABILITY_H
