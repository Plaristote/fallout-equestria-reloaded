#include <QRegularExpression>
#include <QDebug>
#include "dynamicobject.h"
#include "character.h"
#include "game.h"
#include "i18n.h"

DynamicObject::DynamicObject(QObject *parent) : ParentType(parent)
{
  position = QPoint(-1,-1);
  taskManager = new TaskRunner(this);
  connect(this, &DynamicObject::blocksPathChanged, this, &DynamicObject::onBlocksPathChanged);
  connect(this, &GridObjectComponent::phasedChanged, this, &DynamicObject::blocksPathChanged);
  connect(this, &DynamicObject::objectNameChanged, this, &DynamicObject::pathChanged);
  connect(this, &DynamicObject::parentChanged,     this, &DynamicObject::pathChanged);
}

DynamicObject::~DynamicObject()
{
}

ObjectGroup* DynamicObject::getGroup() const
{
  return qobject_cast<ObjectGroup*>(parent());
}

QString DynamicObject::getPath() const
{
  const ObjectGroup* group = getGroup();
  const QString parentPath = group ? group->getPath() : QString();

  return parentPath.length() > 0 ? parentPath + '.' + getObjectName() : getObjectName();
}

QString DynamicObject::getRelativePath(const ObjectGroup& group) const
{
  QString path = getPath();
  QString from = group.getPath();

  if (from.length() > 0)
    return path.right(path.length() - (from.length() + 1));
  return path;
}

void DynamicObject::setScript(const QString& name)
{
  ParentType::setScript(name);
  taskManager->setScriptController(script);
}

void DynamicObject::updateTasks(qint64 v)
{
  taskManager->update(v);
}

QString DynamicObject::getBaseName() const
{
  QRegularExpression regexp("#.*$");
  return QString(objectName).replace(regexp, "");
}

QString DynamicObject::getHint() const
{
  QJSValue hint = scriptCall("getHint");

  return hint.isString() ? hint.toString() : QString();
}

float DynamicObject::getDistance(const DynamicObject* target) const
{
  return getDistance(target->getPosition());
}

float DynamicObject::getDistance(QPoint other) const
{
  auto self  = getPosition();
  auto a = self.x() - other.x();
  auto b = self.y() - other.y();

  // use pathvinding distance
  return static_cast<float>(std::max(std::abs(a), std::abs(b)));
  // or use actual distance
  //return std::sqrt(static_cast<float>(a * a + b * b));
}

QStringList DynamicObject::getAvailableInteractions() const
{
  if (script && script->hasMethod("getAvailableInteractions"))
    return script->call("getAvailableInteractions").toVariant().toStringList();
  if (interactive)
    return QStringList() << "look";
  return QStringList();
}

bool DynamicObject::triggerInteraction(Character* character, const QString &interactionType)
{
  static const QMap<QString, QString> callbackMap = {
    {"talk-to",   "onTalkTo"},
    {"push",      "onPush"},
    {"use",       "onUse"},
    {"look",      "onLook"}
  };
  const QString callback = callbackMap[interactionType];
  bool  handled = false;

  if (character)
    handled = scriptCall(callback, QJSValueList() << character->asJSValue()).toBool();
  if (interactionType == "look" && !handled)
    return defaultLookInteraction();
  return handled;
}

bool DynamicObject::defaultLookInteraction()
{
  const I18n* i18n = I18n::get();

  Game::get()->appendToConsole(i18n->t("inspection.item", {
    {"item", getDisplayName()}
  }));
  return true;
}

QString DynamicObject::getDisplayName() const
{
  QJSValue displayName = scriptProperty("displayName");

  return displayName.isString()
    ? displayName.toString()
    : I18n::get()->t("objects." + getBaseName());
}

bool DynamicObject::triggerSkillUse(Character *user, const QString &skillName, std::function<bool()> fallback)
{
  QString methodName = skillName;
  const I18n* i18n = I18n::get();
  bool result = false;

  methodName[0] = methodName[0].toUpper();
  methodName = "onUse" + methodName;
  qDebug() << "Trying to call" << methodName;
  if (user && script && script->hasMethod(methodName))
    result = script->call(methodName, QJSValueList() << user->asJSValue()).toBool();
  if (!result)
  {
    if (fallback)
      result = fallback();
    else if (user == Game::get()->getPlayer())
    {
      Game::get()->appendToConsole(
        i18n->t("messages.use-skill-does-nothing", {
          {"skillName", i18n->t("cmap." + skillName)},
          {"target", getDisplayName()}
        })
      );
    }
  }
  return result;
}

void DynamicObject::setVisible(bool value)
{
  if (visible != value)
  {
    visible = value;
    emit visibilityChanged();
  }
}

bool DynamicObject::isDestructible() const
{
  if (script)
    return script->property("destructible").toBool();
  return false;
}

void DynamicObject::onBlocksPathChanged()
{
  auto* level = LevelTask::get();
  auto* grid  = level ? level->getFloorGrid(floor) : nullptr;

  if (grid)
  {
    if (blocksPath)
      grid->moveObject(this, position.x(), position.y());
    else
      grid->removeObject(this);
  }
}

QPoint DynamicObject::getSpriteOffset() const
{
  GridComponent* level = LevelTask::get();

  if (level)
    return getSpritePosition() - level->getTilePosition(getPosition());
  return QPoint(0, 0);
}

void DynamicObject::setSpriteOffset(QPoint offset)
{
  GridComponent* level = LevelTask::get();

  if (level)
  {
    setRenderPosition(level->getTilePosition(getPosition()) + offset);
    emit spritePositionChanged();
  }
}

void DynamicObject::playSound(const QString& sound, qreal volume) const
{
  Game::get()->getSoundManager()->play(this, sound, volume);
}

void DynamicObject::load(const QJsonObject& data)
{
  objectName = data["objectName"].toString();
  nextPosition.setX(data["nextX"].toInt()); nextPosition.setY(data["nextY"].toInt());
  blocksPath = data["blocksPath"].toBool(true);
  interactive = data["interactive"].toBool(true);
  emit blocksPathChanged();
  taskManager->load(data);
  ParentType::load(data);
  emit positionChanged();
}

void DynamicObject::save(QJsonObject& data) const
{
  data["objectName"] = objectName;
  data["nextX"] = nextPosition.x(); data["nextY"] = nextPosition.y();
  if (!blocksPath)
    data["blocksPath"] = blocksPath;
  if (!interactive)
    data["interactive"] = false;
  ParentType::save(data);
  taskManager->save(data);
}
