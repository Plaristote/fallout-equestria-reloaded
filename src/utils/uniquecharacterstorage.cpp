#include "uniquecharacterstorage.h"
#include "game.h"
#include <QJsonObject>
#include <QJsonArray>

static const QString detachedStorageName = "__no_level__";

static bool isSameUniqueCharacter(const Character* a, const Character* b)
{
  return a == b || (a->getObjectName() == b->getObjectName() && a->getCharacterSheet() == b->getCharacterSheet());
}

UniqueCharacterStorage::UniqueCharacterStorage(QObject *parent)
  : QObject{parent}
{
  qDebug()<<"UniqueCharacterStorage: Seting up storage for unique characters.";
}

int UniqueCharacterStorage::saveUniqueCharactersFromLevel(LevelTask* level)
{
  if(level == nullptr)
  {
    qDebug()<<"UniqueCharacterStorage: Level pointer is null.";
    return -1;
  }
  qDebug()<<"UniqueCharacterStorage: Saving unique characters from"<<level->getName()<<".";

  const QString& storageName = level->isPersistent() ? level->getName() : detachedStorageName;
  QList<StorageSlot*>& storage = requireLevelStorage(storageName);
  int numberOfCharactersSaved = 0;

  QVector<DynamicObject*> dynamicObjects = level->allDynamicObjects();
  for(int i = 0; i<dynamicObjects.count(); i++)
  {
    DynamicObject* dynamicObject = dynamicObjects.at(i);
    bool isCharacter = dynamicObject->isCharacter();
    if(!isCharacter)
      continue;

    Character* character = (Character*)dynamicObject;
    bool isUnique = character->getIsUnique();

    if(isUnique && saveCharacterIntoStorage(level, character, storage))
      numberOfCharactersSaved++;
  }

  return numberOfCharactersSaved;
}

bool UniqueCharacterStorage::saveCharacterIntoStorage(LevelTask* level, Character* character, QList<StorageSlot*>& storage)
{
  bool isDetached = level && level->detachObject(character);

  if(isDetached)
    appendCharacterToStorage(character, storage);
  return isDetached;
}

bool UniqueCharacterStorage::saveCharacterIntoStorage(CharacterParty* party, Character* character, QList<StorageSlot*>& storage)
{
  if (party->containsCharacter(character))
  {
    party->removeCharacter(character);
    appendCharacterToStorage(character, storage);
    return true;
  }
  return false;
}

void UniqueCharacterStorage::appendCharacterToStorage(Character* character, QList<StorageSlot*>& storage)
{
  character->setParent(this);
  TimeManager* tm = Game::get()->getTimeManager();
  long time = tm->getTimestamp();
  character->getFieldOfView()->reset();

  StorageSlot* slot = new StorageSlot(this,character,time);
  removeSlotsFor(character);
  storage.append(slot);
}

void UniqueCharacterStorage::removeSlotsFor(const Character* character)
{
  for (auto it = levelToStorage.begin() ; it != levelToStorage.end() ; ++it)
  {
    it.value().removeIf([character](StorageSlot* slot)
    {
      const bool matches = isSameUniqueCharacter(slot->getCharacter(), character);

      if (matches)
        slot->deleteLater();
      return matches;
    });
  }
}

#ifdef GAME_EDITOR
void UniqueCharacterStorage::forgetLevel(const QString& levelName)
{
  const QList<StorageSlot*> slotList = levelToStorage.take(levelName);

  for (StorageSlot* slot : slotList)
  {
    if (slot->getCharacter())
      slot->getCharacter()->deleteLater();
    slot->deleteLater();
  }
}
#endif

QList<StorageSlot*>& UniqueCharacterStorage::requireLevelStorage(const QString& levelName)
{
  auto iterator = levelToStorage.find(levelName);

  if (iterator == levelToStorage.end())
    iterator = levelToStorage.insert(levelName, {});
  return *iterator;
}

void UniqueCharacterStorage::saveCharacterFromCurrentLevel(Character* character)
{
  LevelTask* level = LevelTask::get();

  if (level && character)
  {
    saveCharacterIntoStorage(
      level,
      character,
      requireLevelStorage(level->getName())
    );
  }
}

int UniqueCharacterStorage::loadUniqueCharactersToLevel(LevelTask* level)
{
  if(level == nullptr)
  {
    qDebug()<<"UniqueCharacterStorage: Level pointer is null.";
    return -1;
  }
  qDebug()<<"UniqueCharacterStorage: Load unique characters to"<<level->getName()<<".";

  QString levelName = level->getName();
  QList<StorageSlot*> storage = levelToStorage.take(levelName);
  int numberOfCharactersLoaded = storage.count();

  for(int i=0; i<storage.count();i++)
  {
    loadCharacterIntoLevel(level, storage.at(i));
  }

  for (auto slot: storage)
  {
    slot->deleteLater();
  }
  storage.clear();

  return numberOfCharactersLoaded;
}

void UniqueCharacterStorage::detachCharacter(Character* character)
{
  if (character)
  {
    LevelTask* level = LevelTask::get();
    QList<StorageSlot*>& storage = requireLevelStorage(detachedStorageName);
    bool success;

    success = saveCharacterIntoStorage(level, character, storage)
      || saveCharacterIntoStorage(Game::get()->getPlayerParty(), character, storage)
      || swapCharacterToStorage(character, storage);
    if (!success)
      qDebug()<<"UniqueCharacterStorage: Could not detach dynamic object"<<character->getObjectName()<<"from level"<<(level ? level->getName() : QString());
  }
}

void UniqueCharacterStorage::sendTo(Character* character, const QString& level, int x, int y, int z)
{
  if (character)
  {
    QList<StorageSlot*>& storage = requireLevelStorage(level);
    long time = Game::get()->getTimeManager()->getTimestamp();

    detachCharacter(character);
    character->setPosition(QPoint(x, y));
    character->setCurrentFloor(z ? z : 0);
    swapCharacterToStorage(character, storage);
  }
}

bool UniqueCharacterStorage::swapCharacterToStorage(Character* character, QList<StorageSlot*>& storage)
{
  for (auto it = levelToStorage.begin() ; it != levelToStorage.end() ; ++it)
  {
    QList<StorageSlot*>& levelStorage = it.value();

    for (auto* slot : levelStorage)
    {
      if (slot->getCharacter() == character)
      {
        levelStorage.removeAll(slot);
        removeSlotsFor(character);
        storage.push_back(new StorageSlot(this, character, slot->storedTimestampAtStorage));
        slot->deleteLater();
        return true;
      }
    }
  }
  return false;
}

bool UniqueCharacterStorage::holds(const Character* character) const
{
  for (const QList<StorageSlot*>& storage : levelToStorage)
  {
    for (const StorageSlot* slot : storage)
    {
      if (slot->getCharacter() == character)
        return true;
    }
  }
  return false;
}

Character* UniqueCharacterStorage::getCharacter(const QString& characterSheet)
{
  StorageSlot* slot = getCharacterSlot(characterSheet);

  return slot ? slot->storedCharacter : nullptr;
}

StorageSlot* UniqueCharacterStorage::getCharacterSlot(const QString& characterSheet, bool take)
{
  for (auto it = levelToStorage.begin() ; it != levelToStorage.end() ; ++it)
  {
    QList<StorageSlot*>& storage = *it;

    for(int j = 0; j<storage.count() ; j++)
    {
      StorageSlot* slot = storage.at(j);

      if(characterSheet == slot->storedCharacter->getCharacterSheet())
      {
        if (take)
          storage.removeAll(slot);
        return slot;
      }
    }
  }

  return nullptr;
}

bool UniqueCharacterStorage::loadCharacterToCurrentLevel(const QString& characterSheet, int x, int y, int z)
{
  qDebug()<<"UniqueCharacterStorage: Looking for character:"<<characterSheet;
  bool character_loaded = false;

  // find the character first
  StorageSlot* characterSlot = takeCharacterSlot(characterSheet);
  // if found
  if(characterSlot)
  {
    LevelTask* level = LevelTask::get();
    Point position;
    position.x = x;
    position.y = y;
    position.z = z == NULL_FLOOR ? level->getCurrentFloor() : z;

    loadCharacterIntoLevel(level, characterSlot, position);
    characterSlot->deleteLater();
    character_loaded = true;
    qDebug()<<"UniqueCharacterStorage: character loaded.";
  }else{
    qDebug()<<"UniqueCharacterStorage: character not found.";
  }

  return character_loaded;
}

bool UniqueCharacterStorage::loadCharacterToZone(const QString& characterSheet, const TileZone* tileZone)
{
  LevelTask* level = LevelTask::get();
  Point position = level->getRandomUnoccupiedTileFromZone(tileZone);

  if (position.isInvalid())
  {
    QString tileZoneName = tileZone ? tileZone->getName() : "undefined";
    qDebug() << "UniqueCharacterStorage: cannot find space to insert" << characterSheet << "into zone" << tileZoneName;
    return false;
  }
  return loadCharacterToCurrentLevel(characterSheet, position.x, position.y, position.z);
}

void UniqueCharacterStorage::log()
{
  QList<QString> levels = levelToStorage.keys();
  qDebug()<<"UniqueCharacterStorage: Levels"<<levels.count()<<".";

  for(QString level : levels)
  {
    qDebug()<<"UniqueCharacterStorage: Level"<<level<<"with"<<levelToStorage[level].count()<<"characters";
    QList<StorageSlot*> characterSlots = levelToStorage[level];
    for (auto slot : characterSlots)
    {
      qDebug()<<"UniqueCharacterStorage:"<<slot->storedCharacter->getBaseName();
      qDebug()<<"UniqueCharacterStorage: Time stamp"<<slot->storedTimestampAtStorage;
    }
  }
}

bool UniqueCharacterStorage::loadCharacterIntoLevel(LevelTask *level, StorageSlot *characterSlot)
{
  Point position = characterSlot->storedCharacter->getPoint();
  return loadCharacterIntoLevel(level, characterSlot, position);
}

bool UniqueCharacterStorage::loadCharacterIntoLevel(LevelTask *level, StorageSlot *characterSlot, Point position)
{
  bool character_loaded = false;

  Character* character = characterSlot->storedCharacter;

  TimeManager* timeManager = Game::get()->getTimeManager();
  long currentTime = timeManager->getTimestamp();
  long timeAtStorage = characterSlot->storedTimestampAtStorage;
  qint64 elapsedTime = (currentTime - timeAtStorage) * 1000; // it needs milliseconds

  level->appendObject(character);
  level->setCharacterPosition(character, position.x, position.y, position.z);
  character->getTaskManager()->update(elapsedTime);

  return character_loaded;
}


void UniqueCharacterStorage::load(const QJsonObject& data)
{
  for (auto it = data.begin() ; it != data.end() ; ++it)
  {
    QList<StorageSlot*> slotList;

    for (auto slotJson : it.value().toArray())
    {
      StorageSlot* slot = new StorageSlot(this);

      slot->load(slotJson.toObject());
      slotList.push_back(slot);
    }
    levelToStorage[it.key()] = slotList;
  }
}

void UniqueCharacterStorage::save(QJsonObject& data)
{
  for (auto it = levelToStorage.begin() ; it != levelToStorage.end() ; ++it)
  {
    QJsonArray storageSlotsJson;

    for (StorageSlot* slot : it.value())
    {
      QJsonObject slotJson;

      slot->save(slotJson);
      storageSlotsJson.push_back(slotJson);
    }
    data[it.key()] = storageSlotsJson;
  }
}

StorageSlot::StorageSlot(QObject *parent, Character* character, long timestampAtStorage)
  : QObject{parent}
{
  storedCharacter = character;
  storedTimestampAtStorage = timestampAtStorage;
}

void StorageSlot::load(const QJsonObject& data)
{
  storedCharacter = new Character(parent());
  storedCharacter->load(data["character"].toObject());
  storedTimestampAtStorage = data["timestamp"].toVariant().toLongLong();
}

void StorageSlot::save(QJsonObject& data)
{
  QJsonObject characterJson;

  storedCharacter->save(characterJson);
  data["character"] = characterJson;
  data["timestamp"] = QJsonValue::fromVariant(QVariant::fromValue(storedTimestampAtStorage));
}
