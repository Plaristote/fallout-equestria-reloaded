#ifndef WEIGHT_H
#define WEIGHT_H

#include <cmath>

namespace Weight
{
  inline double round(double value) { return std::round(value * 1000.0) / 1000.0; }
  inline bool   fits(double load, double capacity) { return round(load) <= capacity; }
}

#endif
