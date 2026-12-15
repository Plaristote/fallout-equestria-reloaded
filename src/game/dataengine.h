#ifndef DATAENGINE_H
#define DATAENGINE_H

#include <QObject>
#include "cmap/statmodel.h"

class QJsonDocument;

class DataEngine : public QObject
{
  Q_OBJECT
public:
  explicit DataEngine(QObject *parent = nullptr);

  void enableGameEditorMode(bool value) { isGameEditor = value; }

  Q_INVOKABLE void loadFromFile(const QString& path);
  Q_INVOKABLE void saveToFile(const QString &path);

  const QJsonObject& getVariables() { return variables; }
  void               setVariables(const QJsonObject&);

  void         setCurrentLevel(const QString&);
  QString      getCurrentLevel() const;
  void         exitLevel();
  bool         isLevelActive(const QString&) const;
  Q_INVOKABLE bool hasLevelBeenVisited(const QString&) const;
  Q_INVOKABLE QJsonObject getLevelData(const QString&);
  void         setLevelData(const QString&, const QJsonObject&);
  Q_INVOKABLE bool forgetLevel(const QString&);

  QJsonObject  getTimeData() const;
  void         setTimeData(const QJsonObject&);

  QJsonObject  getPlayerParty() const;
  void         setPlayerParty(const QJsonObject&);

  QJsonObject getUniqueCharacterStorage() const;
  void        setUniqueCharacterStorage(const QJsonObject&);

  QJsonObject  getWorldDiplomacy() const;
  void         setWorldDiplomacy(const QJsonObject&);
  Q_INVOKABLE void registerFaction(const QString&);

  Q_INVOKABLE QStringList getFactionList() const;
  Q_INVOKABLE QStringList getEnemyListForFaction(const QString& faction) const;
  Q_INVOKABLE void setFactionAsEnemy(const QString& faction, const QString& enemyFaction, bool set = true);
  Q_INVOKABLE void setFactionReputationEnabled(const QString& faction, bool set);
  Q_INVOKABLE bool hasFactionReputationEnabled(const QString& faction) const;
  Q_INVOKABLE void showReputation(const QString& faction);
  Q_INVOKABLE bool hasReputation(const QString& faction) const;
  Q_INVOKABLE void addReputation(const QString& faction, int reputation);
  Q_INVOKABLE int  getReputation(const QString& faction) const;

  QJsonObject  getQuests() const;
  void         setQuests(const QJsonObject&);

  QJsonObject  getWorldmap() const;
  void         setWorldmap(const QJsonObject&);

  StatModel* makeStatModel(const QString& characterId, const QString& source = "");
  void       saveStatModel(const QString& characterId, StatModel*);

  void fromJson(const QString&);
  QString toJson() const;

  QJsonDocument asDocument() { return QJsonDocument(data); }

signals:
  void diplomacyUpdated();
  void reputationChanged(const QString& faction);

private:
  QJsonObject dataFromFile(const QString&) const;
  QJsonObject initialData() const;

  QJsonObject data;
  QJsonObject levels, characters, time, diplomacy, quests, worldmap, variables;
  bool isGameEditor = false;
};

#endif // DATAENGINE_H
