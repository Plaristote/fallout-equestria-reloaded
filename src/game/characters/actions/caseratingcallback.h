#pragma once
#include <QJSValue>
#include <map>
#include "game/scriptcontroller.h"
#include "utils/point.h"

class RateCallback
{
public:
  RateCallback(QJSValue callback) : callback(callback) {}
  RateCallback(const RateCallback&) = delete;
  RateCallback& operator=(const RateCallback&) = delete;

  int operator()(const Point position)
  {
    auto it = rateCache.find(position);

    if (it == rateCache.end())
      it = rateCache.emplace(position, rateCase(position)).first;
    return it->second;
  }

  operator bool() const
  {
    return callback.isCallable();
  }

private:
  int rateCase(const Point position)
  {
    QJSValueList arguments;

    arguments << position.x << position.y << static_cast<int>(position.z);
    return ScriptController::callFunction(callback, arguments).toInt();
  }

  QJSValue callback;
  std::map<Point, int> rateCache;
};
