#include "globals.h"
#include "taskrunner.h"
#include "game.h"
#include <QJsonArray>
#include <QDebug>
#include <cmath>
#define MAX_TASK_OF_TYPE_ALLOWED 25

bool shouldSaveTasks();

struct TaskUpdateLock
{
  TaskUpdateLock(TaskRunner& runner) : runner(runner)
  { runner.updating = true; }
  ~TaskUpdateLock() { runner.updating = false; }
  TaskRunner& runner;
};

TaskRunner::TaskRunner(QObject *parent) : QObject(parent)
{

}

inline void TaskRunner::runTasks(qint64 delta)
{
  TaskUpdateLock updateLock(*this);

  for (auto it = tasks.begin() ; it != tasks.end() ;)
  {
    auto elapsedTime = delta;

    if (it->timeLeft <= elapsedTime)
    {
      int totalIterations = 1;

      elapsedTime -= it->timeLeft;
      totalIterations += static_cast<int>(elapsedTime / it->interval);
      it->timeLeft = it->interval - elapsedTime % it->interval;
      if (!it->infinite && totalIterations >= it->iterationCount)
      {
        totalIterations = it->iterationCount;
        it->iterationCount = 0;
      }
      else if (!it->infinite)
        it->iterationCount -= totalIterations;
      if (!runTask(*it, totalIterations))
        it->iterationCount = 0;
    }
    else
      it->timeLeft -= elapsedTime;
    if (it->iterationCount == 0)
      it = tasks.erase(it);
    else
      it++;
  }
}

void TaskRunner::update(qint64 delta)
{
  runTasks(delta);
  for (auto callback : pendingOperations)
    callback();
  pendingOperations.clear();
  for (const Task& task : pendingAdditions)
    tasks << task;
  pendingAdditions.clear();
}

bool TaskRunner::runTask(Task& task, int iterations)
{
  if (script)
  {
    QJSValue retval;
    QJSValueList args;

    args << iterations;
    retval = script->call(task.name, args);
    return retval.isBool() ? retval.toBool() : true;
  }
  else
    qDebug() << "TaskRunner::runTask: script controller uninitialized";
  return false;
}

bool TaskRunner::hasTask(const QString &name) const
{
  for (auto it = tasks.begin() ; it != tasks.end() ; ++it)
  {
    if (it->name == name)
      return true;
  }
  return false;
}

qint64 TaskRunner::timeLeft(const QString &name) const
{
  for (auto it = tasks.begin() ; it != tasks.end() ; ++it)
  {
    if (it->name == name)
      return it->timeLeft;
  }
  return -1;
}

void TaskRunner::addTask(const QString &name, qint64 interval, int iterationCount)
{
  if (countTaskOfType(name) >= MAX_TASK_OF_TYPE_ALLOWED)
    qDebug() << "/!\\ Tried to overflow task runner with task" << name;
  else if (interval <= 0)
    qDebug() << "/!\\ Tried to add task" << name << "with interval=0";
  else
  {
    Task task;

    task.name = name;
    task.interval = interval;
    task.timeLeft = interval;
    if (iterationCount < 1)
    {
      task.infinite = true;
      task.iterationCount = 1;
    }
    else
      task.iterationCount = iterationCount;
    if (!updating)
      tasks << task;
    else
      pendingAdditions << task;
  }
}

void TaskRunner::addUniqueTask(const QString &name, qint64 interval, int iterationCount)
{
  if (!hasTask(name))
    addTask(name, interval, iterationCount);
}

bool TaskRunner::removeTask(const QString &name)
{
  if (!updating)
  {
    for (auto it = tasks.begin() ; it != tasks.end() ;)
    {
      if (it->name == name)
        it = tasks.erase(it);
      else
        ++it;
    }
    return true;
  }
  else
    pendingOperations << [=]{ removeTask(name); };
  return false;
}

void TaskRunner::decreaseIterationsFor(const QString &name, int iterationCount)
{
  if (updating)
  {
    pendingOperations << [=]{ decreaseIterationsFor(name, iterationCount); };
    return ;
  }
  for (auto it = tasks.begin() ; it != tasks.end() ;)
  {
    if (it->name == name)
    {
      if (it->iterationCount > iterationCount)
      {
        it->iterationCount -= iterationCount;
        it->timeLeft = it->interval;
        break ;
      }
      else if (it->iterationCount == iterationCount)
      {
        tasks.erase(it);
        break ;
      }
      else
      {
        iterationCount -= it->iterationCount;
        it = tasks.erase(it);
      }
    }
    else
      ++it;
  }
}

int TaskRunner::countTaskOfType(const QString& name) const
{
  int counter = 0;
  for (const Task& task : tasks)
  {
    if (task.name == name)
      ++counter;
  }
  return counter;
}

void TaskRunner::load(const QJsonObject& data)
{
  for (auto jvalue : data["tasks"].toArray())
  {
    QJsonObject taskData(jvalue.toObject());
    Task task;

    task.name           = taskData["name"].toString();
    task.iterationCount = std::min<int>(taskData["count"].toInt(), MAX_TASK_OF_TYPE_ALLOWED);
    task.interval       = taskData["interval"].toInt();
    task.infinite       = taskData["infinite"].toBool();
    task.timeLeft       = taskData["timeLeft"].toInt();
    if (task.interval <= 0)
      qDebug() << "/!\\ Tried to load a task with null interval" << task.name;
    else if (countTaskOfType(task.name) >= MAX_TASK_OF_TYPE_ALLOWED)
      qDebug() << "/!\\ Tried to overflow the task runner with task" << task.name;
    else
      tasks << task;
  }
}

void TaskRunner::save(QJsonObject& data) const
{
  if (shouldSaveTasks())
  {
    QJsonArray array;

    for (const auto& task : tasks)
    {
      QJsonObject taskData;

      taskData["name"]     = task.name;
      taskData["count"]    = task.iterationCount;
      taskData["infinite"] = task.infinite;
      taskData["interval"] = task.interval;
      taskData["timeLeft"] = task.timeLeft;
      array << taskData;
    }
    data["tasks"] = array;
  }
}

QString TaskRunner::log() const
{
  QString output;
  QTextStream result(&output, QIODevice::WriteOnly);

  result << "TaskRunner (" << tasks.size() << " tasks)\n";
  for (const Task& task : tasks)
    result << "Task `" << task.name << "`: next trigger at " << task.timeLeft << ", interval=" << task.interval << ", count=" << task.iterationCount << '\n';
  return output;
}
