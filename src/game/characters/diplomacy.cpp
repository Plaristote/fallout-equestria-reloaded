#include "diplomacy.h"
#include "game.h"
#include <algorithm>
#include <QJsonArray>
#include <QJsonObject>

CharacterDiplomacy::CharacterDiplomacy(QObject *parent) : ParentType(parent)
{
  connect(this, &CharacterStatistics::statisticsChanged, this, &CharacterDiplomacy::initializeFaction);
}

void CharacterDiplomacy::load(const QJsonObject& data)
{
  enemyFactions.clear();
  for (const QJsonValue& value : data["enemyFactions"].toArray())
    enemyFactions << value.toString();
  grudges.clear();
  for (const QJsonValue& value : data["grudges"].toArray())
  {
    const QJsonObject grudge = value.toObject();

    grudges.push_back({grudge["key"].toString(), grudge["faction"].toString()});
  }
  ParentType::load(data);
}

void CharacterDiplomacy::save(QJsonObject& data) const
{
  QJsonArray grudgeArray;

  data["enemyFactions"] = QJsonArray::fromStringList(enemyFactions);
  for (const Grudge& grudge : grudges)
  {
    QJsonObject entry;

    entry["key"]     = grudge.key;
    entry["faction"] = grudge.faction;
    grudgeArray.push_back(entry);
  }
  data["grudges"] = grudgeArray;
  ParentType::save(data);
}

void CharacterDiplomacy::initializeFaction()
{
  auto* characterSheet = getStatistics();
  auto* diplomacy = Game::get()->getDiplomacy();

  disconnect(factionListener);
  if (characterSheet && diplomacy)
  {
    factionListener = connect(characterSheet, &StatModel::factionChanged, this, &CharacterDiplomacy::initializeFaction);
    faction = diplomacy->getFaction(characterSheet->getFaction());
  }
  else
    faction = nullptr;
  emit diplomacyUpdated();
}

bool CharacterDiplomacy::isAlly(const CharacterDiplomacy* other) const
{
  return other && faction && faction->flag == other->getFactionFlag();
}

bool CharacterDiplomacy::isFactionEnemy(const CharacterDiplomacy* other) const
{
  if (faction)
  {
    const FactionFlag otherFlag = other->getFactionFlag();

    // Characters without a faction keep their own list of enemy factions, so ask them
    return otherFlag == 0 ? other->isFactionEnemy(this) : (faction->enemyMask & otherFlag) != 0;
  }
  return !enemyFactions.isEmpty() && enemyFactions.contains(other->getFactionName());
}

bool CharacterDiplomacy::isEnemy(const CharacterDiplomacy* other) const
{
  if (other && other != this)
    return isFactionEnemy(other) || hasGrudgeAgainst(other) || other->hasGrudgeAgainst(this);
  return false;
}

void CharacterDiplomacy::setAsEnemy(const QString& factionName)
{
  auto* diplomacy = Game::get()->getDiplomacy();
  auto* faction = diplomacy->getFaction(factionName);

  if (faction)
  {
    if (getFactionFlag() > 0)
      diplomacy->setAsEnemy(true, getFactionFlag(), faction->flag);
    else if (!enemyFactions.contains(factionName))
      enemyFactions << factionName;
    emit diplomacyUpdated();
  }
}

void CharacterDiplomacy::setAsEnemy(CharacterDiplomacy* other)
{
  // Only the faction relation matters here: a grudge must not prevent scripts from declaring a faction-wide hostility
  if (other && other != this && !isFactionEnemy(other))
  {
    auto* diplomacy = Game::get()->getDiplomacy();
    auto* faction   = diplomacy->getFaction(other->getFactionFlag());

    if (other->getFactionName() != "") {
      if (getFactionFlag() > 0)
        diplomacy->setAsEnemy(true, getFactionFlag(), other->getFactionFlag());
      else if (!enemyFactions.contains(other->getFactionName()))
        enemyFactions << other->getFactionName();
    }
    else if (faction)
      other->setAsEnemy(this);
    emit diplomacyUpdated();
  }
}

void CharacterDiplomacy::setAsFriendly(const QString& factionName)
{
  auto* diplomacy = Game::get()->getDiplomacy();
  auto* faction = diplomacy->getFaction(factionName);

  if (faction)
  {
    if (getFactionFlag() > 0)
      diplomacy->setAsEnemy(false, getFactionFlag(), faction->flag);
    else
      enemyFactions.removeAll(factionName);
    emit diplomacyUpdated();
  }
}

void CharacterDiplomacy::setAsFriendly(CharacterDiplomacy* other)
{
  if (other && other != this && isEnemy(other))
  {
    // Ending a fight also ends the personal grudges, whichever side held them
    clearGrudge(other);
    other->clearGrudge(this);
    if (isFactionEnemy(other))
    {
      auto* diplomacy = Game::get()->getDiplomacy();
      auto* faction   = diplomacy->getFaction(other->getFactionFlag());

      if (other->getFactionName() != "") {
        if (getFactionFlag() > 0)
          diplomacy->setAsEnemy(false, getFactionFlag(), other->getFactionFlag());
        else
          enemyFactions.removeAll(other->getFactionName());
      }
      else if (faction)
        other->setAsFriendly(this);
    }
    emit diplomacyUpdated();
  }
}

QString CharacterDiplomacy::getGrudgeKey() const
{
  // Unique characters (the player, companions, named NPCs) are identified by name wherever they are,
  // others by their path in the level, since several levels may have a "guard".
  return getIsUnique() ? getObjectName() : getPath();
}

void CharacterDiplomacy::addGrudge(const CharacterDiplomacy* target)
{
  if (target && target != this && !hasGrudgeAgainst(target))
  {
    grudges.push_back({target->getGrudgeKey(), target->getFactionName()});
    emit diplomacyUpdated();
  }
}

bool CharacterDiplomacy::hasGrudgeAgainst(const CharacterDiplomacy* other) const
{
  if (other && other != this && !grudges.isEmpty())
  {
    const QString key = other->getGrudgeKey();
    const QString otherFaction = other->getFactionName();

    for (const Grudge& grudge : grudges)
    {
      if (grudge.key == key || (!otherFaction.isEmpty() && grudge.faction == otherFaction))
        return true;
    }
  }
  return false;
}

void CharacterDiplomacy::clearGrudge(const CharacterDiplomacy* target)
{
  if (target)
  {
    const QString key    = target->getGrudgeKey();
    const auto    before = grudges.size();

    grudges.erase(std::remove_if(grudges.begin(), grudges.end(), [&key](const Grudge& grudge) { return grudge.key == key; }), grudges.end());
    if (grudges.size() != before)
      emit diplomacyUpdated();
  }
}

void CharacterDiplomacy::clearGrudges()
{
  if (!grudges.isEmpty())
  {
    grudges.clear();
    emit diplomacyUpdated();
  }
}

int CharacterDiplomacy::getReputation() const
{
  return Game::get()->getDataEngine()->getReputation(getFactionName());
}

void CharacterDiplomacy::addReputation(int value) const
{
  Game::get()->getDataEngine()->addReputation(getFactionName(), value);
}
