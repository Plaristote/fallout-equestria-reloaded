#ifndef  LEVEL_METRICS_H
# define LEVEL_METRICS_H

# include <QString>
# include <QElapsedTimer>
# include <unordered_map>

class DynamicObject;

struct PerformanceReport
{
  QString html();
  void    track(const DynamicObject* object);
  void    add(const DynamicObject* object, qint64 elapsed);
  void    reset();
  void    removeObject(const DynamicObject* object);

  std::unordered_map<const DynamicObject*, qint64> times;
};

// Accumulates the time spent between its construction and destruction on an object.
// The object is looked up again on destruction, because it may have been removed
// from the report (or destroyed) while it was being updated.
struct ObjectPerformanceClock
{
  ObjectPerformanceClock(PerformanceReport& report, const DynamicObject* object) : report(report), object(object)
  {
    timer.start();
  }

  ~ObjectPerformanceClock()
  {
    report.add(object, timer.elapsed());
  }

  QElapsedTimer            timer;
  PerformanceReport&       report;
  const DynamicObject*     object;
};

#endif
