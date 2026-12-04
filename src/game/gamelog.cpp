#include "gamelog.h"
#include "character.h"
#include "dynamicobject.h"
#include "characterparty.h"
#include "game.h"
#include "i18n.h"
#include "globals.h"
#include <QFile>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QDebug>

static const QStringList statisticNames{
  "healed", "sustainedExternal", "sustainedSelf", "inflicted",
  "criticalFailures", "fallsProne"
};

GameLog::GameLog(QObject* parent) : QAbstractListModel(parent)
{
  loadStatistics(QJsonObject());
  loadStyle();
}

void GameLog::loadStyle()
{
  QFile file(ASSETS_PATH + "console.json");

  defaultStyle = {{"color", "green"}, {"symbol", ">"}, {"tint", true}};
  if (file.open(QIODevice::ReadOnly))
  {
    QJsonParseError error;
    const QJsonObject data = QJsonDocument::fromJson(file.readAll(), &error).object();
    const QJsonObject defaults = data["default"].toObject();

    if (error.error != QJsonParseError::NoError)
      qWarning() << "GameLog: invalid" << file.fileName() << error.errorString();
    for (auto it = defaults.begin() ; it != defaults.end() ; ++it)
      defaultStyle[it.key()] = it.value();
    styleRules = data["rules"].toArray();
    highlightColor = data["highlight"].toString(highlightColor);
    separatorMode = data["separators"].toString(separatorMode);
  }
}

QJsonObject GameLog::styleFor(const Entry& entry) const
{
  const QJsonObject properties{
    {"category",       entry.category},
    {"outcome",        entry.outcome},
    {"effect",         entry.effect},
    {"origin",         entry.origin},
    {"actorIsPlayer",  entry.actor.isPlayer},
    {"targetIsPlayer", entry.target.isPlayer}
  };
  QJsonObject style = defaultStyle;

  for (const QJsonValue& value : styleRules)
  {
    const QJsonObject rule = value.toObject();
    bool matches = true;

    for (auto it = properties.begin() ; it != properties.end() ; ++it)
      matches = matches && (!rule.contains(it.key()) || rule[it.key()] == it.value());
    if (matches)
    {
      for (const char* name : {"color", "symbol", "icon", "tint"})
      {
        if (rule.contains(name))
          style[name] = rule[name];
      }
    }
  }
  if (!entry.color.isEmpty())
    style["color"] = entry.color;
  if (!entry.icon.isEmpty())
    style["icon"] = entry.icon;
  return style;
}

int GameLog::rowCount(const QModelIndex& parent) const
{
  return parent.isValid() ? 0 : entries.size();
}

QHash<int, QByteArray> GameLog::roleNames() const
{
  return {
    {MessageRole,        "message"},
    {CategoryRole,       "category"},
    {OutcomeRole,        "outcome"},
    {EffectRole,         "effect"},
    {ActorIsPlayerRole,  "actorIsPlayer"},
    {TargetIsPlayerRole, "targetIsPlayer"},
    {IsSeparatorRole,    "isSeparator"},
    {TextColorRole,      "textColor"},
    {SymbolRole,         "symbol"},
    {IconSourceRole,     "iconSource"},
    {TintIconRole,       "tintIcon"}
  };
}

QVariant GameLog::data(const QModelIndex& index, int role) const
{
  if (!index.isValid() || index.row() >= entries.size())
    return QVariant();

  const Entry& entry = entries.at(index.row());

  switch (role)
  {
  case MessageRole:        return render(entry);
  case CategoryRole:       return entry.category;
  case OutcomeRole:        return entry.outcome;
  case EffectRole:         return entry.effect;
  case ActorIsPlayerRole:  return entry.actor.isPlayer;
  case TargetIsPlayerRole: return entry.target.isPlayer;
  case IsSeparatorRole:    return entry.category == "separator";
  case TextColorRole:      return styleFor(entry)["color"].toString();
  case SymbolRole:         return styleFor(entry)["symbol"].toString();
  case TintIconRole:       return styleFor(entry)["tint"].toBool();
  case IconSourceRole:
  {
    const QString icon = styleFor(entry)["icon"].toString();

    return icon.isEmpty() ? QString() : FILE_PROTOCOL + ASSETS_PATH + icon;
  }
  }
  return QVariant();
}

QString GameLog::toString(const QJSValue& options, const QString& name)
{
  const QJSValue value = options.property(name);

  return value.isString() ? value.toString() : QString();
}

// Accepts either a direct reference to the DynamicObject, or its script controller
static DynamicObject* toDynamicObject(const QJSValue& value)
{
  auto* object = qobject_cast<DynamicObject*>(value.toQObject());

  if (!object && value.isObject())
    object = qobject_cast<DynamicObject*>(value.property("model").toQObject());
  return object;
}

GameLog::Participant GameLog::toParticipant(const QJSValue& value, const DynamicObject* player)
{
  Participant participant;

  if (value.isString())
    participant.name = value.toString();
  else if (const DynamicObject* object = toDynamicObject(value))
  {
    participant.name = object->getDisplayName();
    participant.isPlayer = object == player;
    if (object->isCharacter())
      participant.faction = qobject_cast<const Character*>(object)->getFactionName();
  }
  return participant;
}

QString GameLog::originOf(const QJSValue& value, const DynamicObject* player)
{
  const auto* actor = qobject_cast<const Character*>(toDynamicObject(value));
  const auto* playerCharacter = qobject_cast<const Character*>(player);

  if (!actor)
    return QString();
  if (actor == playerCharacter || Game::get()->getPlayerParty()->containsCharacter(actor))
    return "party";
  return actor->isEnemy(playerCharacter) ? "hostile" : "neutral";
}

void GameLog::add(const QJSValue& options, const DynamicObject* player)
{
  Entry entry;
  const QJSValue item = options.property("item");
  const QJSValue amount = options.property("amount");
  const QJSValue params = options.property("params");

  entry.category = toString(options, "category");
  if (entry.category.isEmpty())
    entry.category = "system";
  entry.outcome = toString(options, "outcome");
  entry.effect  = toString(options, "effect");
  entry.key     = toString(options, "key");
  entry.text    = toString(options, "text");
  entry.suffix  = toString(options, "suffix");
  entry.color   = toString(options, "color");
  entry.icon    = toString(options, "icon");
  entry.actor   = toParticipant(options.property("actor"), player);
  entry.origin  = originOf(options.property("actor"), player);
  entry.target  = toParticipant(options.property("target"), player);
  if (item.isString())
    entry.itemName = item.toString();
  else if (const DynamicObject* object = toDynamicObject(item))
  {
    const QString itemType = object->property("itemType").toString();

    if (itemType.isEmpty())
      entry.itemName = object->getDisplayName();
    else
      entry.itemKey = "items." + itemType;
  }
  if (amount.isNumber())
  {
    entry.amount = amount.toInt();
    entry.hasAmount = true;
  }
  if (params.isObject())
    entry.params = params.toVariant().toMap();

  updateStatistics(entry);
  append(entry);
}

void GameLog::addText(const QString& text)
{
  Entry entry;

  entry.category = "system";
  entry.text = text;
  append(entry);
}

void GameLog::append(const Entry& entry)
{
  const QString message = render(entry);

  if (message.isEmpty())
  {
    qWarning() << "GameLog: nothing to display for category" << entry.category
               << "outcome" << entry.outcome << "(provide a key or a text)";
    return ;
  }
  if (pendingSeparator)
  {
    insert(*pendingSeparator);
    pendingSeparator.reset();
    hasSeparators = true;
  }
  insert(entry);
  qDebug() << "[Console] :> " << message;
}

void GameLog::insert(const Entry& entry)
{
  if (entries.size() >= maximumSize)
  {
    beginRemoveRows(QModelIndex(), 0, 0);
    entries.removeFirst();
    endRemoveRows();
  }
  beginInsertRows(QModelIndex(), entries.size(), entries.size());
  entries.append(entry);
  endInsertRows();
  emit countChanged();
}

GameLog::Entry GameLog::separator(const QString& type)
{
  Entry entry;

  entry.category = "separator";
  entry.outcome = type;
  entry.key = "log.separator." + type;
  return entry;
}

void GameLog::startCombatTurn(int round, const QString& characterName)
{
  if (separatorMode == "turn")
  {
    pendingSeparator = separator("turn");
    pendingSeparator->params = {{"actor", characterName}};
  }
  else if (separatorMode == "round" && round != currentRound)
  {
    pendingSeparator = separator("round");
    pendingSeparator->params = {{"round", round}};
  }
  currentRound = round;
}

void GameLog::endCombat()
{
  pendingSeparator.reset();
  if (hasSeparators)
    insert(separator("combat-end"));
  hasSeparators = false;
  currentRound = 0;
}

QString GameLog::render(const Entry& entry)
{
  const I18n* i18n = I18n::get();
  QVariantMap variables;
  QString message;

  if (!entry.actor.name.isEmpty())
    variables.insert("actor", entry.actor.name);
  if (!entry.target.name.isEmpty())
    variables.insert("target", entry.target.name);
  if (!entry.itemKey.isEmpty())
    variables.insert("item", i18n->t(entry.itemKey));
  else if (!entry.itemName.isEmpty())
    variables.insert("item", entry.itemName);
  if (entry.hasAmount)
    variables.insert("amount", entry.amount);
  for (auto it = entry.params.begin() ; it != entry.params.end() ; ++it)
    variables.insert(it.key(), it.value());

  if (!entry.text.isEmpty())
    message = entry.text;
  else if (!entry.key.isEmpty())
    message = i18n->t(entry.key, variables);
  else
    message = automaticSentence(entry, variables);

  if (!entry.suffix.isEmpty())
    message += (message.isEmpty() ? "" : " ") + entry.suffix;
  return message;
}

// Sentences are listed under log.<category>.<outcome> as "0", "1", from the most detailed to the least. The first one we can fill entirely is used.
static QString findSentence(const QString& base, const QVariantMap& variables)
{
  static const QRegularExpression placeholder("\\{\\{(\\w+)\\}\\}");
  const I18n* i18n = I18n::get();

  for (int i = 0 ; i18n->hasTranslation(base + '.' + QString::number(i)) ; ++i)
  {
    const QString sentence = i18n->t(base + '.' + QString::number(i));
    auto matches = placeholder.globalMatch(sentence);
    bool complete = true;

    while (matches.hasNext())
      complete = variables.contains(matches.next().captured(1)) && complete;
    if (complete)
      return i18n->t(base + '.' + QString::number(i), variables);
  }
  return QString();
}

QString GameLog::automaticSentence(const Entry& entry, const QVariantMap& variables)
{
  const QString base = "log." + entry.category + '.';
  QString message;

  if (!entry.outcome.isEmpty())
    message = findSentence(base + entry.outcome, variables);
  if (message.isEmpty())
    message = findSentence(base + "default", variables);
  if (!entry.effect.isEmpty())
  {
    const Participant& subject = entry.outcome == "critical-failure" ? entry.actor : entry.target;
    QVariantMap effectVariables(variables);

    if (!subject.name.isEmpty())
      effectVariables.insert("subject", subject.name);

    const QString effect = findSentence("log.effects." + entry.effect, effectVariables);

    if (!effect.isEmpty())
      message += (message.isEmpty() ? "" : " ") + effect;
  }
  return message;
}

void GameLog::updateStatistics(const Entry& entry)
{
  const bool hurts = entry.category == "attack" || entry.category == "damage";

  if (entry.amount > 0)
  {
    if (entry.category == "heal" && entry.actor.isPlayer)
      increase("healed", entry.amount);
    else if (hurts && entry.target.isPlayer)
      increase(entry.actor.isPlayer ? "sustainedSelf" : "sustainedExternal", entry.amount);
    else if (hurts && entry.actor.isPlayer && !entry.target.name.isEmpty())
      increase("inflicted", entry.amount);
  }
  if (entry.outcome == "critical-failure")
    increase("criticalFailures", 1);
  if (entry.effect == "fall-prone")
    increase("fallsProne", 1);
}

void GameLog::increase(const QString& name, int amount)
{
  statistics[name] = statistics[name].toInt() + amount;
  emit statisticsChanged();
}

void GameLog::loadStatistics(const QJsonObject& data)
{
  for (const QString& name : statisticNames)
    statistics[name] = data[name].toInt();
  emit statisticsChanged();
}

void GameLog::retranslate()
{
  if (!entries.isEmpty())
    emit dataChanged(index(0), index(entries.size() - 1), {MessageRole});
}
