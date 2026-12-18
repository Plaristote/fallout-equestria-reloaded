#include "spatialindex.h"

void SpatialIndex::insert(DynamicObject* object)
{
  if (entries.find(object) == entries.end())
  {
    EntryMap::const_iterator inserted = entries.emplace(object, Entry{
      object->getPosition(),
      static_cast<unsigned char>(object->getCurrentFloor()),
      object->isCharacter()
    }).first;

    addToBucket(object, &inserted->second);
  }
  else
    update(object);
}

void SpatialIndex::update(DynamicObject* object)
{
  auto it = entries.find(object);

  if (it != entries.end())
  {
    const QPoint position = object->getPosition();

    it->second.floor = static_cast<unsigned char>(object->getCurrentFloor());
    if (position != it->second.position)
    {
      if (bucketKey(position) != bucketKey(it->second.position))
      {
        removeFromBucket(object, it->second.position);
        it->second.position = position;
        addToBucket(object, &it->second);
      }
      else
        it->second.position = position;
    }
  }
}

void SpatialIndex::remove(DynamicObject* object)
{
  auto it = entries.find(object);

  if (it != entries.end())
  {
    removeFromBucket(object, it->second.position);
    entries.erase(it);
  }
}

void SpatialIndex::clear()
{
  buckets.clear();
  entries.clear();
}

void SpatialIndex::forEachInRange(QPoint center, float radius, unsigned char floor, bool charactersOnly, Callback&& callback) const
{
  bool scanAll     = radius > MaxIndexedRadius;
  int  reach       = scanAll ? 0 : static_cast<int>(std::ceil(radius));
  int  minBx       = (center.x() - reach) >> BucketShift, maxBx = (center.x() + reach) >> BucketShift;
  int  minBy       = (center.y() - reach) >> BucketShift, maxBy = (center.y() + reach) >> BucketShift;
  auto bucketCount = static_cast<std::size_t>(maxBx - minBx + 1) * static_cast<std::size_t>(maxBy - minBy + 1);

  if (!scanAll && bucketCount < buckets.size())
  {
    for (int bx = minBx ; bx <= maxBx ; ++bx)
    {
      for (int by = minBy ; by <= maxBy ; ++by)
      {
        auto it = buckets.find(makeKey(bx, by));

        if (it != buckets.end())
          visitBucket(it->second, center, radius, floor, charactersOnly, callback);
      }
    }
  }
  else
    visitAllBuckets(center, radius, floor, charactersOnly, callback);
}

QVector<DynamicObject*> SpatialIndex::getObjectsInRange(QPoint center, float radius, unsigned char floor, bool charactersOnly) const
{
  QVector<DynamicObject*> result;

  if (radius > 0.f && !entries.empty()) [[likely]]
  {
    //Callback callback = std::bind(&QVector<DynamicObject*>::push_back, &result, std::placeholders::_1);
    Callback callback = [&result](DynamicObject* object) { result.push_back(object); };

    forEachInRange(center, radius, floor, charactersOnly, std::move(callback));
  }
  return result;
}

void SpatialIndex::visitBucket(const Bucket& bucket, QPoint center, float radius, unsigned char floor, bool charactersOnly, Callback& callback) const
{
  for (const Slot& slot : bucket)
  {
    const Entry& entry = *slot.entry;
    const float  distance = static_cast<float>(std::max(std::abs(entry.position.x() - center.x()), std::abs(entry.position.y() - center.y())));

    if (distance < radius && (floor == NULL_FLOOR || entry.floor == floor) && (!charactersOnly || entry.isCharacter))
      callback(slot.object);
  }
}

void SpatialIndex::removeFromBucket(DynamicObject* object, QPoint position)
{
  auto it = buckets.find(bucketKey(position));

  if (it != buckets.end())
  {
    Bucket& bucket = it->second;
    auto    found  = std::find_if(bucket.begin(), bucket.end(), [object](const Slot& slot) { return slot.object == object; });

    if (found != bucket.end())
    {
      *found = bucket.back();
      bucket.pop_back();
    }
    if (bucket.empty())
      buckets.erase(it);
  }
}
