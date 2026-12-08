#ifndef  DOORACCESSCACHE_H
# define DOORACCESSCACHE_H

# include <QHash>
# include "../objects/doorway.h"

class DoorAccessCache
{
  typedef QPair<const Doorway*, const Character*> Key;
  typedef QHash<Key, bool>                        Hash;
public:
  DoorAccessCache() : previous(current) { current = this; }
  ~DoorAccessCache() { current = previous; }
  DoorAccessCache(const DoorAccessCache&) = delete;
  DoorAccessCache& operator=(const DoorAccessCache&) = delete;

  static bool canGoThrough(const Doorway* doorway, Character* character);

private:
  Hash                    answers;
  DoorAccessCache*        previous;
  static DoorAccessCache* current;
};

#endif // DOORACCESSCACHE_H
