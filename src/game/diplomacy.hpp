#ifndef  DIPLOMACY_HPP
# define DIPLOMACY_HPP

# include <QObject>
# include <QString>
# include <list>
# include "dataengine.h"

class WorldDiplomacy : public QObject
{
  Q_OBJECT
public:
  typedef unsigned long long FactionFlag;

  // Factions are identified by a single bit, so a world supports at most MaxFactions of them
  static constexpr unsigned int MaxFactions = sizeof(FactionFlag) * 8;

  struct Faction
  {
    QString     name;
    FactionFlag flag;
    FactionFlag enemyMask;

    bool operator==(const QString& name) const
    { return (this->name == name); }

    bool operator==(FactionFlag flag) const
    { return (this->flag == flag); }
  };

  typedef std::list<Faction> Factions;

  WorldDiplomacy(DataEngine&);

  Q_INVOKABLE void addFaction(const QString& name);
  Faction*         getFaction(const QString& name);
  Faction*         getFaction(FactionFlag flag);

  Q_INVOKABLE bool areEnemies(const QString& name1, const QString& name2) const;
  Q_INVOKABLE void setAsEnemy(bool set, const QString& name1, const QString& name2);
  void             setAsEnemy(bool set, FactionFlag flag1, FactionFlag flag2);

  void     initialize(void);

signals:
  void     update(const QStringList& factions, bool enemy);

private:
  void     setAsEnemy(bool set, Faction& first, Faction& second);

  DataEngine&  _data_engine;
  Factions     _factions;
  FactionFlag  _next_flag;
};

#endif


