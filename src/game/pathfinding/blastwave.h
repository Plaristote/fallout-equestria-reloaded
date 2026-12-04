#ifndef  BLASTWAVE_H
# define BLASTWAVE_H

# include <algorithm>
# include <array>
# include <cstdlib>
# include <functional>
# include <map>
# include <vector>

// Propagation of an effect (explosion, melee swing...) from a case to its surroundings, stopped by cover.
//
// The wave travels in a straight line from the origin to each case within the radius. It meets two kinds of cover:
// - edge covers (walls, doors), between two orthogonally adjacent cases
// - case covers (blocks, objects, characters), which shield what lies behind the case, not the case itself
// A cover of n% stops the wave n% of the time. Each obstacle is rolled once per wave, so that all the lines
// going through the same obstacle share the same outcome.
//
// Kept free of Qt and of the level classes: the level is described by a Medium.
namespace BlastWave
{
  struct Cell
  {
    int x, y;
    bool operator==(const Cell& other) const { return x == other.x && y == other.y; }
    bool operator!=(const Cell& other) const { return !(*this == other); }
  };

  struct Medium
  {
    virtual ~Medium() = default;
    virtual bool contains(Cell) const = 0;
    virtual int  caseCover(Cell) const = 0;
    virtual int  edgeCover(Cell from, Cell to) const = 0;
    virtual bool isSolid(Cell) const = 0;
    virtual void onEdgeReached(Cell, Cell) {}
  };

  struct Result
  {
    Cell              origin;
    std::vector<Cell> cases;
  };

  typedef std::function<bool (int cover)> Roll; // true = wave gets through cover

  class Propagation
  {
    typedef std::array<int, 3> Vector;

  public:
    Propagation(Medium& medium, Roll roll) : medium(medium), roll(roll) {}

    Result run(Cell origin, int radius);
    Cell   trace(Cell from, Cell to);

  private:
    Cell walk(Cell from, Cell to, Cell* lastOpen = nullptr);
    bool passes(const Vector& obstacle, int cover);

    bool passesAround(Cell from, Cell through, Cell to)
    {
      return medium.contains(through)
          && passesEdge(from, through) && passesCase(through) && passesEdge(through, to);
    }

    bool passesCase(Cell cell)
    {
      return passes({cell.x, cell.y, 0}, medium.caseCover(cell));
    }

    bool passesEdge(Cell a, Cell b)
    {
      const int axis = a.y == b.y ? 1 : 2;

      medium.onEdgeReached(a, b);
      return passes({std::min(a.x, b.x), std::min(a.y, b.y), axis}, medium.edgeCover(a, b));
    }

    Medium&                medium;
    Roll                   roll;
    std::map<Vector, bool> outcomes;
  };
}

#endif // BLASTWAVE_H
