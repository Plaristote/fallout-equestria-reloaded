#include "statistics.h"
#include "game.h"
#include "i18n.h"
#include <QDebug>

CharacterStatistics::CharacterStatistics(QObject *parent) : ParentType(parent)
{
  connect(this, &CharacterStatistics::characterSheetChanged, this, &CharacterStatistics::onCharacterSheetChanged);
  connect(this, &CharacterStatistics::characterSheetChanged, this, &CharacterStatistics::scheduleSpriteSheetUpdate);
  connect(this, &CharacterStatistics::statisticsChanged,     this, &CharacterStatistics::raceChanged);
  connect(inventory, &Inventory::equippedItemsChanged,       this, &CharacterStatistics::scheduleSpriteSheetUpdate);
}

QString CharacterStatistics::getDisplayName() const
{
  QJSValue name = scriptProperty("displayName");

  if (name.isString())
    return name.toString();
  else if (statistics)
  {
    const QString  key = "character-names." + characterSheet;
    const QString& localName = I18n::get()->t(key);

    return localName != key ? localName : statistics->getName();
  }
  return ParentType::getDisplayName();
}

void CharacterStatistics::load(const QJsonObject& data)
{
  QString objectName = data["objectName"].toString();

  characterSheet = data["charsheet"].toString(objectName);
  isUnique = data["uniq"].toBool();
  if (isUnique || data["stats"]["name"].toString().length() == 0)
  {
    setObjectName(objectName);
    onCharacterSheetChanged();
  }
  else
  {
    StatModel* charSheet = new StatModel(this);

    charSheet->fromJson(data["stats"].toObject());
    setStatistics(charSheet);
  }
  ParentType::load(data);
}

void CharacterStatistics::save(QJsonObject& data) const
{
  data["charsheet"] = characterSheet;
  data["uniq"] = isUnique;
  if (!(Game::get()->getIsGameEditor()))
  {
    if (isUnique)
      Game::get()->getDataEngine()->saveStatModel(getObjectName(), statistics);
    else
    {
      QJsonObject statData;

      statistics->toJson(statData);
      data.insert("stats", statData);
    }
  }
  ParentType::save(data);
}

void CharacterStatistics::setStatistics(StatModel* value)
{
  if (statistics)
  {
    disconnect(statistics, &StatModel::factionChanged, this, &CharacterStatistics::initializeFaction);
    disconnect(statistics, &StatModel::raceChanged,    this, &CharacterStatistics::raceChanged);
    statistics->deleteLater();
  }
  statistics = value;
  if (value)
  {
    connect(statistics, &StatModel::factionChanged, this, &CharacterStatistics::initializeFaction);
    connect(statistics, &StatModel::raceChanged,    this, &CharacterStatistics::raceChanged);
    initializeFaction();
    emit statisticsChanged();
  }
}

void CharacterStatistics::setCharacterSheet(const QString& name)
{
  characterSheet = name;
  emit characterSheetChanged();
}

void CharacterStatistics::onCharacterSheetChanged()
{
  StatModel* charSheet;
  QString    characterId;

  if (isUnique)
    characterId = getObjectName();
  charSheet = Game::get()->getDataEngine()->makeStatModel(characterId, characterSheet);
  charSheet->setParent(this);
  setStatistics(charSheet);
}

void CharacterStatistics::updateSpriteSheet()
{
  applySpriteSheet(true);
}

void CharacterStatistics::updateSpriteSheetFrom(QObject* source)
{
  appearanceSource = qobject_cast<CharacterStatistics*>(source);
  if (appearanceSource)
    applySpriteSheet(true);
}

void CharacterStatistics::scheduleSpriteSheetUpdate()
{
  if (!spriteSheetUpdateScheduled)
  {
    spriteSheetUpdateScheduled = true;
    QMetaObject::invokeMethod(this, std::bind(&CharacterStatistics::applySpriteSheet, this, false), Qt::QueuedConnection);
  }
}

void CharacterStatistics::applySpriteSheet(bool reposition)
{
  spriteSheetUpdateScheduled = false;
  if (statistics)
  {
    CharacterStatistics& equipmentSource = appearanceSource ? *appearanceSource : *this;
    const Race* raceController = statistics->getRaceController();
    auto* animationLibrary = AnimationLibrary::get();
    auto  orientationBackup = reposition ? getOrientation() : NoDir;
    QString sheetName;

    if (raceController)
    {
      if (hasVariable("spriteOverride")) // ex: skeleton
        sheetName = getVariable("spriteOverride").toString();
      else
      {
        CharacterSpriteDescriptor descriptor = raceController->getSpriteSheet(statistics);
        InventoryItem* armor = equipmentSource.getInventory()->getEquippedItem("armor");

        if (armor)
          descriptor.armor = armor->getAnimation();
        if (descriptor.layered)
        {
          const QJSValue layers = equipmentSource.scriptCall("getSpriteSheetLayers");

          if (layers.isString())
            descriptor.customLayers = layers.toString().split('+', Qt::SkipEmptyParts);
          animationLibrary->registerCharacterSpriteSheet(descriptor);
          sheetName = animationLibrary->getCharacterSpriteName(descriptor);
        }
        else
          sheetName = descriptor.base;
      }
      setSpriteSheet(sheetName, orientationBackup);
    }
  }
}

void CharacterStatistics::setSpriteSheet(const QString& sheetName, Direction orientation)
{
  if (orientation != NoDir)
  {
    setSpriteName(sheetName);
    moveTo(getPoint());
    onIdle();
    setOrientation(orientation);
  }
  else
  {
    const auto* animationLibrary = AnimationLibrary::get();
    const QString source = animationLibrary->getAnimation(sheetName, getAnimation()).source;

    if (getSpriteName() != sheetName || getSpriteSource() != source)
    {
      const QString animationName = getAnimationBaseName();

      setSpriteName(sheetName);
      setAnimation(animationName);
    }
  }
}
