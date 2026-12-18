#ifndef  SPATIALINDEX_H
# define SPATIALINDEX_H

# include <algorithm>
# include <cmath>
# include <cstdint>
# include <unordered_map>
# include <vector>
# include <QPoint>
# include <QVector>
# include "../dynamicobject.h"

class SpatialIndex
{
  struct Entry
  {
    QPoint         position;
    unsigned char  floor;
    bool           isCharacter;
  };

  struct Slot
  {
    DynamicObject* object;
    const Entry*   entry; // from EntryMap, safe because unordered_map nodes are stable until erased
  };

  typedef std::vector<Slot>                         Bucket;
  typedef std::unordered_map<std::int64_t, Bucket>  BucketMap;
  typedef std::unordered_map<DynamicObject*, Entry> EntryMap;
public:
  typedef std::function<void (DynamicObject*)>      Callback;
  static constexpr int   BucketShift = 3; // 8x8
  static constexpr float MaxIndexedRadius = 4096.f;

  void insert(DynamicObject* object);
  void update(DynamicObject* object);
  void remove(DynamicObject* object);
  void clear();

  bool contains(const DynamicObject* object) const { return entries.find(const_cast<DynamicObject*>(object)) != entries.end(); }
  int  size() const { return static_cast<int>(entries.size()); }

  void forEachInRange(QPoint center, float radius, unsigned char floor, bool charactersOnly, Callback&& callback) const;
  QVector<DynamicObject*> getObjectsInRange(QPoint center, float radius, unsigned char floor, bool charactersOnly = false) const;

private:

  static std::int64_t makeKey(int bx, int by)
  {
    return (static_cast<std::int64_t>(bx) << 32) | static_cast<std::uint32_t>(by);
  }

  static std::int64_t bucketKey(QPoint position)
  {
    return makeKey(position.x() >> BucketShift, position.y() >> BucketShift);
  }

  void addToBucket(DynamicObject* object, const Entry* entry)
  {
    buckets[bucketKey(entry->position)].push_back({object, entry});
  }

  void removeFromBucket(DynamicObject* object, QPoint position);

  void visitAllBuckets(QPoint center, float radius, unsigned char floor, bool charactersOnly, Callback& callback) const
  {
    for (const auto& bucket : buckets)
      visitBucket(bucket.second, center, radius, floor, charactersOnly, callback);
  }

  void visitBucket(const Bucket& bucket, QPoint center, float radius, unsigned char floor, bool charactersOnly, Callback& callback) const;

  BucketMap      buckets;
  EntryMap       entries;
};

#endif // SPATIALINDEX_H
