#include "diplomacy.hpp"
#include <algorithm>
#include <QDebug>
#include <QJsonArray>

using namespace std;

static void jsonSetAsEnemy(QJsonObject& factions, bool set, const QString& first, const QString& second)
{
  QJsonObject data = factions[first].toObject();
  QJsonObject enemies = data["enemies"].toObject();

  enemies.insert(second, set);
  data["enemies"] = enemies;
  factions[first] = data;
}

WorldDiplomacy::WorldDiplomacy(DataEngine& de) : _data_engine(de)
{
  _next_flag = 1;
}

void WorldDiplomacy::initialize(void)
{
  QJsonObject factions = _data_engine.getWorldDiplomacy();

  _factions.clear();
  _next_flag = 1; // Faction flags are reassigned from scratch each time the world is (re)loaded
  for (auto it = factions.begin() ; it != factions.end() ; ++it)
    addFaction(it.key());
  for (auto faction = factions.begin() ; faction != factions.end() ; ++faction)
  {
    auto enemies = faction->toObject()["enemies"].toObject();

    for (auto enemy = enemies.begin() ; enemy != enemies.end() ; ++enemy)
      setAsEnemy(enemy.value().toBool(), enemy.key(), faction.key());
  }
}

void WorldDiplomacy::addFaction(const QString& name)
{
  Faction faction;

  if (_next_flag == 0)
  {
    qWarning() << "WorldDiplomacy::addFaction: cannot add faction" << name << "(limit of" << MaxFactions << "factions reached)";
    return ;
  }
  faction.flag      = _next_flag;
  faction.name      = name;
  faction.enemyMask = 0;
  _next_flag      <<= 1;
  _factions.push_back(faction);
  _data_engine.registerFaction(name);
}

WorldDiplomacy::Faction* WorldDiplomacy::getFaction(const QString& name)
{
  auto it = find(_factions.begin(), _factions.end(), name);

  if (it != _factions.end())
    return &(*it);
  return nullptr;
}

WorldDiplomacy::Faction* WorldDiplomacy::getFaction(FactionFlag flag)
{
  auto it = find(_factions.begin(), _factions.end(), flag);

  if (it != _factions.end())
    return &(*it);
  return nullptr;
}

bool WorldDiplomacy::areEnemies(const QString& name1, const QString& name2) const
{
  Factions::const_iterator it_first  = find(_factions.begin(), _factions.end(), name1);
  Factions::const_iterator it_second = find(_factions.begin(), _factions.end(), name2);

  if (it_first != _factions.end() && it_second != _factions.end())
    return (it_first->flag & it_second->enemyMask) > 0 ||
           (it_second->flag & it_first->enemyMask) > 0;
  return false;
}

void WorldDiplomacy::setAsEnemy(bool set, const QString& name1, const QString& name2)
{
  Factions::iterator it_first  = find(_factions.begin(), _factions.end(), name1);
  Factions::iterator it_second = find(_factions.begin(), _factions.end(), name2);

  if (it_first != _factions.end() && it_second != _factions.end())
    setAsEnemy(set, *it_first, *it_second);
}

void WorldDiplomacy::setAsEnemy(bool set, FactionFlag flag_1, FactionFlag flag_2)
{
  auto it_first  = find(_factions.begin(), _factions.end(), flag_1);
  auto it_second = find(_factions.begin(), _factions.end(), flag_2);

  if (it_first != _factions.end() && it_second != _factions.end())
    setAsEnemy(set, *it_first, *it_second);
}

void WorldDiplomacy::setAsEnemy(bool set, Faction& first, Faction& second)
{
  QJsonObject factions = _data_engine.getWorldDiplomacy();

  if (set)
  {
    first.enemyMask  |= second.flag;
    second.enemyMask |= first.flag;
  }
  else
  {
    if (first.enemyMask & second.flag)
      first.enemyMask -= second.flag;
    if (second.enemyMask & first.flag)
      second.enemyMask -= first.flag;
  }
  jsonSetAsEnemy(factions, set, first.name, second.name);
  jsonSetAsEnemy(factions, set, second.name, first.name);
  _data_engine.setWorldDiplomacy(factions);
  emit update({first.name, second.name}, set);
}
