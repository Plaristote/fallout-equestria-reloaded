#include "globals.h"
#include "inventoryitem.h"
#include "../inventoryitemlibrary.h"
#include "game.h"
#include "i18n.h"
#include "../weight.h"
#include <cmath>
#include <QDebug>

InventoryItem::InventoryItem(QObject* parent) : DynamicObject(parent), quantity(1)
{
  blocksPath = false;
  connect(this, &InventoryItem::quantityChanged, this, &InventoryItem::weightChanged);
  connect(this, &InventoryItem::ammoChanged,     this, &InventoryItem::weightChanged);
  connect(this, &InventoryItem::quantityChanged, this, &InventoryItem::valueChanged);
  connect(this, &InventoryItem::itemTypeChanged, this, &InventoryItem::updateScript);
  connect(this, &InventoryItem::itemTypeChanged, this, &InventoryItem::updateSprite);
  setSpriteName("items");
}

QString InventoryItem::getIcon() const
{
  auto itemData = InventoryItemLibrary::get()->getObject(itemType);

  if (itemData.isObject())
    return itemData["icon"].toString("any.png");
  return "any.png";
}

QString InventoryItem::getCategory() const
{
  auto itemData = InventoryItemLibrary::get()->getObject(itemType);

  if (itemData.isObject())
    return itemData["type"].toString("misc");
  return "weapon";
}

QString InventoryItem::getDescription() const
{
  QJSValue retval = scriptCall("getDescription");

  if (retval.isString())
    return retval.toString();
  return I18n::get()->t("item-descriptions." + itemType);
}

QString InventoryItem::getDefaultMode() const
{
  QJSValue defaultMode = script ? script->property("defaultUseMode") : QJSValue();

  if (defaultMode.isString())
    return defaultMode.toString();
  return useMode;
}

QString InventoryItem::getDisplayName() const
{
  const I18n* i18n = I18n::get();

  return i18n->t("items." + itemType);
}

QStringList InventoryItem::getAvailableInteractions() const
{
  if (script && script->hasMethod("getAvailableInteractions"))
    return DynamicObject::getAvailableInteractions();
  return QStringList() << "use" << "look" << "use-skill";
}

bool InventoryItem::triggerInteraction(Character *character, const QString &interactionType)
{
  bool result = DynamicObject::triggerInteraction(character, interactionType);

  if (!result && interactionType == "use")
  {
    LevelTask::get()->pickUpItem(character, this);
    return true;
  }
  return result;
}

double InventoryItem::getUnitWeight() const
{
  auto itemData = InventoryItemLibrary::get()->getObject(itemType);

  if (itemData.isObject())
    return itemData["weight"].toDouble(1);
  return 1;
}

double InventoryItem::getAmmoWeight() const
{
  if (ammo > 0 && script)
  {
    const QJSValue ammoType = script->property("ammoType");

    if (ammoType.isString())
    {
      auto ammoData = InventoryItemLibrary::get()->getObject(ammoType.toString());

      if (ammoData.isObject())
        return ammoData["weight"].toDouble(1) * ammo;
    }
  }
  return 0;
}

double InventoryItem::getWeight() const
{
  return Weight::round(getUnitWeight() * getQuantity() + getAmmoWeight());
}

double InventoryItem::getWeightOf(int amount) const
{
  return amount >= getQuantity() ? getWeight() : Weight::round(getUnitWeight() * amount);
}

int InventoryItem::getValue() const
{
  auto itemData = InventoryItemLibrary::get()->getObject(itemType);

  if (itemData.isObject())
    return itemData["value"].toInt(1);
  return 1;
}

int InventoryItem::evaluateValue(Character* buyer, Character* seller)
{
  if (script && script->hasMethod("evaluateValue"))
  {
    auto result = script->call("evaluateValue", QJSValueList() << buyer->asJSValue() << seller->asJSValue());

    if (result.isNumber())
      return result.toInt();
  }
  return getValue();
}

bool InventoryItem::isDestructible() const
{
  QJSValue destructible = script ? script->property("destructible") : QJSValue();

  return destructible.isBool() ? destructible.toBool() : true;
}

bool InventoryItem::isGroupable(InventoryItem* other)
{
  auto itemData = InventoryItemLibrary::get()->getObject(itemType);
  bool result   = true;

  if (itemData.isObject())
    result = itemData["isGroupable"].toBool(result);
  if (script && script->hasMethod("isGroupable"))
  {
    QJSValueList args;

    args << (other ? other->asJSValue() : QJSValue())
         << result;
    result = script->call("isGroupable", args).toBool();
  }
  else if (other)
    result = result && getItemType() == other->getItemType();
  if (other && !hasSameStolenMark(other))
    result = false;
  if (ammo > 0 || (other && other->ammo > 0))
    result = false;
  return result;
}

bool InventoryItem::isStolen() const
{
  return !getStolenMark().isEmpty();
}

QVariantMap InventoryItem::getStolenMark() const
{
  if (stolenMark.isEmpty())
    return QVariantMap();
  const qlonglong expires = stolenMark.value("expires", 0).toLongLong();

  if (expires > 0)
  {
    auto* timeManager = Game::get()->getTimeManager();

    if (timeManager && timeManager->getTimestamp() >= expires)
      return QVariantMap();
  }
  return stolenMark;
}

void InventoryItem::setStolenMark(const QVariantMap& value)
{
  stolenMark = value;
  emit stolenChanged();
}

void InventoryItem::clearStolenMark()
{
  if (!stolenMark.isEmpty())
  {
    stolenMark.clear();
    emit stolenChanged();
  }
}

bool InventoryItem::hasSameStolenMark(InventoryItem* other) const
{
  const QVariantMap mark = getStolenMark();
  const QVariantMap otherMark = other ? other->getStolenMark() : QVariantMap();

  return mark.value("origin") == otherMark.value("origin")
      && mark.value("level")  == otherMark.value("level")
      && mark.isEmpty() == otherMark.isEmpty();
}

InventoryItem* InventoryItem::split(int amount)
{
  QJsonObject data;
  auto* copy = new InventoryItem();

  save(data);
  data["quantity"] = amount;
  copy->load(data);
  return copy;
}

QStringList InventoryItem::getUseModes() const
{
  if (script)
  {
    QJSValue useModes = script->property("useModes");

    if (useModes.isArray())
      return script->property("useModes").toVariant().toStringList();
  }
  return QStringList() << "use";
}

bool InventoryItem::requiresTarget() const
{
  if (script)
    return script->property("requiresTarget").toBool();
  return true;
}

bool InventoryItem::usesZoneTarget() const
{
  if (script)
    return script->property("zoneTarget").toBool();
  return false;
}

int InventoryItem::getZoneTargetSize() const
{
  if (script)
    return script->property("zoneSize").toInt();
  return 0;
}

void InventoryItem::add(int amount)
{
  quantity += amount;
  emit quantityChanged();
}

bool InventoryItem::remove(int amount)
{
  if (quantity > amount)
  {
    quantity -= amount;
    emit quantityChanged();
    return true;
  }
  return false;
}

void InventoryItem::loadAsEquippedBy(Character* user)
{
  if (user)
    scriptCall("onLoadedAsEquipped", QJSValueList() << user->asJSValue());
}

void InventoryItem::onEquippedBy(Character* user, bool on)
{
  resetUseMode();
  if (user)
    scriptCall("onEquipped", QJSValueList() << user->asJSValue() << on);
}

bool InventoryItem::canEquipInSlot(const QString& slotType)
{
  if (script && script->hasMethod("canEquipInSlotType"))
  {
    QJSValueList args;

    args << slotType;
    return script->call("canEquipInSlotType", args).toBool();
  }
  return slotType == "any";
}

int InventoryItem::getActionPointCost()
{
  if (script && script->hasMethod("getActionPointCost"))
    return script->call("getActionPointCost").toInt();
  return 2;
}

bool InventoryItem::isCombatItem()
{
  QJSValue value;

  if (script)
    value = script->property("triggersCombat");
  return value.isBool() ? value.toBool() : false;
}

static int maxDistance(QPoint a, QPoint b)
{
  return std::max(std::abs(a.x() - b.x()), std::abs(a.y() - b.y()));
}

bool InventoryItem::isInRange(DynamicObject *target)
{
  if (target)
  {
    QJSValue result = scriptCall("isInRange", QJSValueList() << target->asJSValue());

    if (result.isNull() || result.isUndefined())
    {
      float range = getRange();
      auto* owner = getOwner();

      if (!owner || owner->getCurrentFloor() != target->getCurrentFloor())
        return false;
      if (range == 1.f)
        return maxDistance(owner->getPosition(), target->getPosition()) <= 1;
      return std::floor(owner->getDistance(target)) <= range;
    }
    return result.toBool();
  }
  return true;
}

float InventoryItem::getRange() const
{
  QJSValue result = scriptCall("getRange");

  if (result.isNumber())
    return static_cast<float>(result.toNumber());
  return 1.f;
}

bool InventoryItem::isValidTarget(DynamicObject* target)
{
  if (target && !target->isPhased() && script && script->hasMethod("isValidTarget"))
    return script->call("isValidTarget", QJSValueList() << target->asJSValue()).toBool();
  return false;
}

QJSValue InventoryItem::useOn(DynamicObject* target)
{
  DynamicObject* owner = getOwner();

  if (script)
  {
    QJSValueList params;

    if (target)
      params << target->asJSValue();
    if (script->hasMethod("attemptToUseOn"))
    {
      if (this->requiresTarget() && (!target || !isValidTarget(target)))
      {
        if (owner && owner == Game::get()->getPlayer())
          Game::get()->appendToConsole(I18n::get()->t("messages.invalid-target"));
        return false;
      }
      return script->call("attemptToUseOn", params);
    }
    else if (script->hasMethod("useOn"))
      return script->call("useOn", params);
  }
  if (target && target->scriptProperty("onUseItem").isCallable())
      return target->scriptCall("onUseItem", QJSValueList() << (owner ? owner->asJSValue() : QJSValue()) << this->asJSValue());
  return false;
}

void InventoryItem::useReload(bool refill)
{
  const QStringList modes = getUseModes();

  if (modes.indexOf("reload") >= 0)
    useFromInventory(refill ? "reload" : "unload");
}

QJSValue InventoryItem::useAt(int x, int y)
{
  if (script)
  {
    if (this->usesZoneTarget())
      return script->call("attemptToUseAt", QJSValueList() << x << y);
  }
  return false;
}

void InventoryItem::useFromInventory(QString mode)
{
  const auto  backup = useMode;
  QJSValue    result;

  if (mode.isEmpty())
  {
    const QStringList useModes = getUseModes();
    mode = useModes.length() > 0 ? useModes.first() : QString();
  }
  useMode = mode;
  result = useOn(nullptr);
  if (result.isObject())
  {
    QJSValue callback = result.property("callback");

    if (callback.isCallable())
      callback.call();
  }
  else if (result.toBool())
    script->call("useOn");
  useMode = backup;
}

void InventoryItem::setCountdown(int value)
{
  if (script && script->hasMethod("onCountdownReceived"))
    script->call("onCountdownReceived", QJSValueList() << value);
}

void InventoryItem::swapUseMode()
{
  QStringList useModes = getUseModes();
  int currentIndex = useModes.indexOf(useMode);

  switch (useModes.length())
  {
  case 0:
    useMode = "use";
    break ;
  case 1:
    useMode = useModes.first();
    break;
  default:
    if (currentIndex + 1 >= useModes.length() || currentIndex == -1)
      useMode = useModes.first();
    else
      useMode = useModes[currentIndex + 1];
    break ;
  }
  emit useModeChanged();
}

void InventoryItem::resetUseMode()
{
  const QStringList useModes = getUseModes();

  useMode = useModes.length() > 0 ? useModes.first() : "use";
  emit useModeChanged();
}

void InventoryItem::setUseMode(const QString& mode)
{
  useMode = mode;
  emit useModeChanged();
}

int InventoryItem::getUseSuccessRate(DynamicObject* target)
{
  if (isValidTarget(target))
  {
    if (script && script->hasMethod("getUseSuccessRate"))
      return script->call("getUseSuccessRate", QJSValueList() << target->asJSValue()).toInt();
    else if (isInRange(target))
      return 95;
  }
  return 0;
}

int InventoryItem::getUseAtSuccessRate(int x, int y)
{
  if (usesZoneTarget())
  {
    DynamicObject* owner = getOwner();

    if (script && script->hasMethod("getUseAtSuccessRate"))
      return script->call("getUseAtSuccessRate", QJSValueList() << x << y).toInt();
    else if (owner)
    {
      QPoint position = owner->getPosition();
      QPoint targetPosition(x, y);

      if (getRange() >= LevelTask::get()->getDistance(position, targetPosition))
        return 95;
    }
  }
  return 0;
}

DynamicObject* InventoryItem::getOwner() const
{
  Inventory* inventory = qobject_cast<Inventory*>(parent());
  Character* character = qobject_cast<Character*>(parent());

  if (inventory)
    return inventory->getUser();
  else if (character)
    return character;
  else if (parent())
    qDebug() << "WARNING InventoryItem has no owner" << parent()->metaObject()->className();
  return nullptr;
}

void InventoryItem::updateScript()
{
  auto itemData = InventoryItemLibrary::get()->getObject(itemType);
  QString scriptName = itemType + ".mjs";

  if (itemData.isObject())
    scriptName = itemData["scriptName"].toString(scriptName);
  if (!QFileInfo(getScriptPath() + '/' + scriptName).isFile())
    scriptName = QString();
  setScript(scriptName);
  emit useModesChanged();
}

void InventoryItem::updateSprite()
{
  QString animationName = "any";
  auto itemData = InventoryItemLibrary::get()->getObject(itemType);

  if (itemData.isObject())
    animationName = itemData["sprite"].toString(animationName);
  setAnimation(animationName);
}

void InventoryItem::save(QJsonObject& data) const
{
  data["itemType"] = itemType;
  data["quantity"] = quantity;
  if (virtualItem)
    data["virtual"] = virtualItem;
  data["useMode"] = useMode;
  if (!stolenMark.isEmpty())
    data["stolenMark"] = QJsonObject::fromVariantMap(stolenMark);
  if (ammo > 0)
    data["ammo"] = ammo;
  if (maxAmmo > 0)
    data["maxAmmo"] = maxAmmo;
  DynamicObject::save(data);
  data.remove("script");
}

void InventoryItem::load(const QJsonObject& data)
{
  itemType = data["itemType"].toString();
  quantity = data["quantity"].toInt(1);
  virtualItem = data["virtual"].toBool();
  useMode = data["useMode"].toString();
  stolenMark = data["stolenMark"].toObject().toVariantMap();
  ammo = data["ammo"].toInt(0);
  maxAmmo = data["maxAmmo"].toInt(0);
  DynamicObject::load(data);
  if (getSpriteName().isEmpty())
    setSpriteName("items");
  emit itemTypeChanged();
  emit quantityChanged();
  emit objectNameChanged();
  emit useModeChanged();
  emit stolenChanged();
}
