#include "metrics.h"
#include "../dynamicobject.h"
#include <algorithm>
#include <vector>

QString PerformanceReport::html()
{
  QString out("<table width=\"390\">");
  std::vector<std::pair<const DynamicObject*, qint64>> sorted(times.begin(), times.end());

  std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
  for (const auto& entry : sorted)
  {
    double v = static_cast<double>(entry.second) / 1000;
    out += "<tr>";
    out += "<th style=\"text-align:left\" width=\"290\">" + entry.first->getPath() + "</th>";
    out += "<td style=\"text-align:right\" width=\"90\">" + QString::number(v, 'f', 3) + "s</td></tr>";
  }
  return out + "</table>";
}

void PerformanceReport::track(const DynamicObject* object)
{
  times.emplace(object, 0);
}

void PerformanceReport::add(const DynamicObject* object, qint64 elapsed)
{
  auto it = times.find(object);

  if (it != times.end())
    it->second += elapsed;
}

void PerformanceReport::removeObject(const DynamicObject* object)
{
  times.erase(object);
}

void PerformanceReport::reset()
{
  for (auto& entry : times)
    entry.second = 0;
}

