#ifndef  PATHFINDINGACCESSCACHE_H
# define PATHFINDINGACCESSCACHE_H

# include <QHash>
# include "../character.h"

template<typename TARGET>
class PathfindingAccessCache
{
  typedef QPair<const TARGET*, const Character*> Key;
  typedef QHash<Key, bool>                       Hash;
public:
  PathfindingAccessCache() : previous(current) { current = this; }
  ~PathfindingAccessCache() { current = previous; }
  PathfindingAccessCache(const PathfindingAccessCache&) = delete;
  PathfindingAccessCache& operator=(const PathfindingAccessCache&) = delete;

  static bool canGoThrough(TARGET* target, Character* character)
  {
    bool answer;

    if (current) [[likely]]
    {
      const Key  key = qMakePair(target, static_cast<const Character*>(character));
      const auto it  = current->answers.constFind(key);

      if (it == current->answers.constEnd())
      {
        answer = target->canGoThrough(character);
        current->answers.insert(key, answer);
      }
      else
        answer = it.value();
    }
    else
      answer = target->canGoThrough(character);
    return answer;
  }

private:
  Hash                                  answers;
  PathfindingAccessCache*               previous;
  static inline PathfindingAccessCache* current = nullptr;
};

#endif // PATHFINDINGACCESSCACHE_H
