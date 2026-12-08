#include "dooraccesscache.h"

DoorAccessCache* DoorAccessCache::current = nullptr;

bool DoorAccessCache::canGoThrough(const Doorway* doorway, Character* character)
{
  bool answer;

  if (current) [[likely]]
  {
    const Key  key = qMakePair(doorway, static_cast<const Character*>(character));
    const auto it  = current->answers.constFind(key);

    if (it == current->answers.constEnd())
    {
      answer = doorway->canGoThrough(character);
      current->answers.insert(key, answer);
    }
    else
      answer = it.value();
  }
  else
    answer = doorway->canGoThrough(character);
  return answer;
}
