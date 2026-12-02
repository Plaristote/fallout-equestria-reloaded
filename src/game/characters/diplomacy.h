#ifndef  CHARACTERDIPLOMACY_H
# define CHARACTERDIPLOMACY_H

# include <QObject>
# include <QList>
# include <QStringList>
# include "../diplomacy.hpp"
# include "statistics.h"

/*
 * Hostility between two characters comes from two independent sources:
 *
 * - factions: a faction-wide relation stored in the world (WorldDiplomacy). Flipping it affects every member
 *   of both factions, and it is persisted in the save. Scripts use it through setAsEnemy() / setAsFriendly().
 * - grudges: a personal hostility held by one character against another character (and the faction that character
 *   belongs to, so that the target's party is included). Scripts use it through addGrudge() / clearGrudge().
 */
class CharacterDiplomacy : public CharacterStatistics
{
  Q_OBJECT
  typedef CharacterStatistics ParentType;
public:
  typedef WorldDiplomacy::FactionFlag FactionFlag;

  explicit CharacterDiplomacy(QObject *parent = nullptr);

  Q_INVOKABLE QString getFactionName() const { return faction ? faction->name : QString(); }
  FactionFlag getFactionFlag() const { return faction ? faction->flag : 0; }
  Q_INVOKABLE bool isAlly(const CharacterDiplomacy*) const;
  Q_INVOKABLE bool isEnemy(const CharacterDiplomacy*) const;
  Q_INVOKABLE void setAsEnemy(const QString&);
  Q_INVOKABLE void setAsEnemy(CharacterDiplomacy*);
  Q_INVOKABLE void setAsFriendly(const QString&);
  Q_INVOKABLE void setAsFriendly(CharacterDiplomacy*);
  Q_INVOKABLE int getReputation() const;
  Q_INVOKABLE void addReputation(int) const;

  Q_INVOKABLE void addGrudge(const CharacterDiplomacy*);
  Q_INVOKABLE bool hasGrudgeAgainst(const CharacterDiplomacy*) const;
  Q_INVOKABLE void clearGrudge(const CharacterDiplomacy*);
  Q_INVOKABLE void clearGrudges();

  void load(const QJsonObject&) override;
  void save(QJsonObject&) const override;

signals:
  void diplomacyUpdated();

private slots:
  void initializeFaction() override;

protected:
  WorldDiplomacy::Faction* faction = nullptr;
  QStringList              enemyFactions; // used by characters that don't belong to a faction
  QMetaObject::Connection  factionListener;

private:
  struct Grudge
  {
    QString key;
    QString faction;
  };

  QString getGrudgeKey() const;
  bool    isFactionEnemy(const CharacterDiplomacy*) const;

  QList<Grudge> grudges;
};

#endif // CHARACTERDIPLOMACY_H
