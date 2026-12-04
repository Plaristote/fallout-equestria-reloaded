#include "blastwave.h"

using namespace std;
using namespace BlastWave;

Result Propagation::run(Cell origin, int radius)
{
  Result result{origin, {}};

  if (medium.contains(origin)) [[likely]]
  {
    if (medium.isSolid(origin))
    {
      result.cases.push_back(origin);
      return result;
    }
    for (int x = origin.x - radius ; x <= origin.x + radius ; ++x)
    {
      for (int y = origin.y - radius ; y <= origin.y + radius ; ++y)
      {
        Cell target{x, y};

        if (medium.contains(target) && walk(origin, target) == target)
          result.cases.push_back(target);
      }
    }
  }
  return result;
}

Cell Propagation::trace(Cell from, Cell to)
{
  Cell lastOpen = from;

  walk(from, to, &lastOpen);
  return lastOpen;
}

Cell Propagation::walk(Cell from, Cell to, Cell* lastOpen)
{
  const int nx = std::abs(to.x - from.x), ny = std::abs(to.y - from.y);
  const int sx = to.x > from.x ? 1 : -1,  sy = to.y > from.y ? 1 : -1;
  int       ix = 0, iy = 0;
  Cell      current = from;

  while (current != to)
  {
    // Negative: the line leaves the case through a vertical edge. Zero: through its corner.
    const int side = (1 + 2 * ix) * ny - (1 + 2 * iy) * nx;
    const Cell horizontal{current.x + sx, current.y};
    const Cell vertical{current.x, current.y + sy};
    const Cell diagonal{current.x + sx, current.y + sy};

    if (current != from && !passesCase(current))
      break ;
    if (side == 0)
    {
      // Both ways around the corner are evaluated: each of them may hit something
      const bool a = passesAround(current, horizontal, diagonal);
      const bool b = passesAround(current, vertical, diagonal);

      if (!a && !b)
        break ;
      current = diagonal;
      ++ix; ++iy;
    }
    else
    {
      const Cell next = side < 0 ? horizontal : vertical;

      if (!passesEdge(current, next) || !medium.contains(next))
        break ;
      current = next;
      side < 0 ? ++ix : ++iy;
    }
    if (lastOpen && !medium.isSolid(current))
      *lastOpen = current;
  }
  return current;
}

bool Propagation::passes(const Vector& obstacle, int cover)
{
  if (cover <= 0)
    return true;
  if (cover >= 100)
    return false;
  auto it = outcomes.find(obstacle);

  if (it == outcomes.end())
  {
    bool getsThrough = !roll || roll(cover);
    it = outcomes.emplace(obstacle, getsThrough).first;
  }
  return it->second;
}
