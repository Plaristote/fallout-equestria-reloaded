#include "questmanager.h"
#include "game.h"
#include <QJsonArray>

static QJsonArray* pendingQuests = nullptr;

QuestManager::QuestManager(QObject *parent) : QObject(parent)
{
  connect(Game::get(), &Game::levelChanged, this, &QuestManager::onLevelChanged);
}

Quest* QuestManager::addQuest(const QString& name, int flags)
{
  Quest* quest = getQuest(name);

  if (!quest && pendingQuests)
  {
    for (int i = 0 ; i < pendingQuests->size() ; ++i)
    {
      const QJsonObject data = pendingQuests->at(i).toObject();

      if (name == data["name"].toString())
      {
        pendingQuests->removeAt(i);
        quest = new Quest(this);
        quest->load(data);
        list << quest;
        break ;
      }
    }
  }
  if (!quest)
  {
    quest = new Quest(this);
    list << quest;
    quest->initialize(name, (flags & HiddenQuest) > 0);
    if ((flags & HiddenQuest) > 0)
      emit listChanged();
  }
  if (quest->isHidden() && (flags & NormalQuest) > 0)
    quest->setHidden(false);
  return quest;
}

Quest* QuestManager::getQuest(const QString& name) const
{
  for (Quest* quest : std::as_const(list))
  {
    if (quest->property("name").toString() == name)
      return quest;
  }
  return nullptr;
}

bool QuestManager::hasQuest(const QString& name) const
{
  Quest* quest = getQuest(name);

  return quest != nullptr && !quest->isHidden();
}

void QuestManager::load(const QJsonObject& data)
{
  QJsonArray pending = data["list"].toArray();

  pendingQuests = &pending;
  while (!pending.isEmpty())
  {
    const QJsonObject jsonQuest = pending.at(0).toObject();
    const QString name = jsonQuest["name"].toString();
    Quest* quest = getQuest(name);

    pending.removeAt(0);
    if (!quest)
    {
      quest = new Quest(this);
      quest->load(jsonQuest);
      list << quest;
    }
  }
  pendingQuests = nullptr;
  emit listChanged();
}

QJsonObject QuestManager::save() const
{
  QJsonObject data;
  QJsonArray jsonList;

  for (const Quest* quest : list)
    jsonList << quest->save();
  data.insert("list", jsonList);
  return data;
}

void QuestManager::onCharacterKilled(Character* victim, Character* killer)
{
  for (Quest* quest : std::as_const(list))
  {
    if (quest->inProgress())
      quest->onCharacterKilled(victim, killer);
  }
}

void QuestManager::onItemPicked(InventoryItem* item)
{
  for (Quest* quest : std::as_const(list))
  {
    if (quest->inProgress())
      quest->onItemPicked(item);
  }
}

void QuestManager::onLevelChanged()
{
  for (Quest* quest : std::as_const(list))
  {
    if (quest->inProgress())
      quest->onLevelChanged();
  }
}
