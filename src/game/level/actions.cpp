#include "actions.h"
#include "game/spell.h"
#include "game/characters/actionqueue.h"
#include "game.h"
#include "i18n.h"
#include "../weight.h"

ActionsComponent::ActionsComponent(QObject *parent) : ParentType(parent)
{
  connect(this, &CursorComponent::mouseModeChanged, this, &ActionsComponent::activeSkillChanged);
}

QString ActionsComponent::getActiveSkill() const
{
  return interactionType == SkillUse && mouseMode == TargetCursor ? activeSkill : QString();
}

void ActionsComponent::unsetActiveItem()
{
  if (activeItem)
  {
    if (interactionType == ItemUse)
      interactionType = NoInteraction;
    disconnect(activeItem, &InventoryItem::beforeDestroy, this, &ActionsComponent::unsetActiveItem);
    disconnect(activeItem, &InventoryItem::parentChanged, this, &ActionsComponent::unsetActiveItem);
    activeItem = nullptr;
    emit activeItemChanged();
  }
}

void ActionsComponent::setActiveItem(const QString& slotName)
{
  if (requireTurn(getPlayer()))
  {
    Inventory*     inventory     = Game::get()->getPlayer()->getInventory();
    InventoryItem* newActiveItem = inventory->getEquippedItem(slotName);

    if (activeItem != newActiveItem)
    {
      resetInteractionMode();
      interactionType = ItemUse;
      activeItem = newActiveItem;
      if (activeItem)
      {
        connect(activeItem, &InventoryItem::beforeDestroy, this, &ActionsComponent::unsetActiveItem);
        connect(activeItem, &InventoryItem::parentChanged, this, &ActionsComponent::unsetActiveItem);
      }
    }
    activeItemSlot = slotName;
    mouseMode = TargetCursor;
    emit activeItemChanged();
    emit mouseModeChanged();
    onActiveItemChanged();
  }
}

void ActionsComponent::resetInteractionMode()
{
  interactionType = NoInteraction;
  activeSkill     = "";
  unsetActiveItem();
  emit activeSkillChanged();
}

void ActionsComponent::onActiveItemChanged()
{
  if (activeItem)
    qDebug() << "InteractionComponent::onActiveItemChanged" << activeItem->getItemType() << ": " << activeItem->requiresTarget();
  if (activeItem && !activeItem->requiresTarget())
    useItemOn(nullptr);
  else if (activeItem)
    targetList.findItemTargets(activeItem, visibleObjects, visibleCharacters);
}

void ActionsComponent::useSpell(const QString &spellName)
{
  if (requireTurn(getPlayer()))
  {
    auto& spell = Spell::requireSpell(spellName);
    auto* actions = getPlayer()->getActionQueue();

    resetInteractionMode();
    switch (spell.getTargetMode())
    {
    case AnyTarget:
      actions->reset();
      actions->pushSpellUse(spellName);
      if (actions->start())
        swapMouseMode();
      break ;
    case CharacterTarget:
    case ZoneTarget:
      interactionType = SpellUse;
      mouseMode = TargetCursor;
      activeSkill = spellName;
      targetList.findNearbyTargets(allDynamicObjects());
      emit mouseModeChanged();
      break ;
    }
  }
}

void ActionsComponent::useSkill(const QString &skill)
{
  if (requireTurn(getPlayer()))
  {
    if (skill == "sneak")
      toggleSneak(getPlayer(), !getPlayer()->isSneaking());
    else
    {
      interactionType = SkillUse;
      activeSkill = skill;
      mouseMode = TargetCursor;
      activeItem = nullptr;
      targetList.findNearbyTargets(allDynamicObjects());
      emit activeItemChanged();
      emit mouseModeChanged();
      emit activeSkillChanged();
    }
  }
}

void ActionsComponent::useSpellOn(Character* user, DynamicObject* target, const QString &spellName)
{
  if (requireTurn(user))
  {
    auto* actions = user->getActionQueue();

    actions->reset();
    actions->pushSpellUseOn(target, spellName);
    if (actions->start())
      swapMouseMode();
  }
}

void ActionsComponent::useSpellAt(Character* user, int posX, int posY, const QString &spellName)
{
  if (requireTurn(user))
  {
    auto* actions = user->getActionQueue();

    actions->reset();
    actions->pushSpellUseAt(posX, posY, spellName);
    if (actions->start())
      swapMouseMode();
  }
}

bool ActionsComponent::canSneak(Character* user)
{
  auto* level = LevelTask::get();
  return !(level && level->isCombatEnabled());
}

bool ActionsComponent::useSneak(Character* user)
{
  if (canSneak(user))
  {
    user->toggleSneaking(true);
    return true;
  }
  else if (user == getPlayer())
    Game::get()->appendToConsole(I18n::get()->t("messages.cannot-sneak"));
  return false;
}

bool ActionsComponent::toggleSneak(Character* user, bool toggle)
{
  if (user)
  {
    if (toggle)
      return useSneak(user);
    else
      user->toggleSneaking(toggle);
  }
  return true;
}

void ActionsComponent::useSkillOn(Character* user, DynamicObject* target, const QString &skill)
{
  if (requireTurn(user))
  {
    int distance = target->getInteractionDistance();
    auto* actions = user->getActionQueue();

    qDebug() << "Useskillon distance =" << distance;
    actions->reset();
    actions->pushReach(target, static_cast<float>(distance));
    actions->pushSkillUse(target, skill);
    if (actions->start())
      swapMouseMode();
  }
}

void ActionsComponent::useItemOn(DynamicObject* target)
{
  if (activeItem)
    useItemOn(getPlayer(), activeItem, target);
  else
    qDebug() << "InteractionComponent::useItemOn: activeItem is null";
}

void ActionsComponent::useItemOn(InventoryItem *item, DynamicObject *target, const QString& useMode)
{
  DynamicObject* owner = item->getOwner();

  if (owner && owner->isCharacter())
    useItemOn(reinterpret_cast<Character*>(owner), item, target, useMode);
}

void ActionsComponent::useItemOn(Character* user, InventoryItem* item, DynamicObject* target, const QString& useMode)
{
  if (requireTurn(user))
  {
    auto* actions = user->getActionQueue();

    actions->reset();
    if (target && target->isDoorway() && item->getRange() <= 1.f)
      actions->pushReach(target, 0.f); // Keys, lockpicks: from where the door can be used, like the "use" interaction and the skills do
    else if (target && (!item->isInRange(target) || !user->hasLineOfSight(target)))
      actions->pushReach(target, item->getRange());
    actions->pushItemUse(target, item, useMode);
    if (actions->start())
      swapMouseMode();
  }
}

void ActionsComponent::useItemAt(int x, int y)
{
  if (activeItem)
    useItemAt(getPlayer(), activeItem, x, y);
  else
    qDebug() << "InteractionComponent::useItemAt: activeItem is null";
}

void ActionsComponent::useItemAt(InventoryItem *item, int x, int y)
{
  DynamicObject* owner = item->getOwner();

  if (owner && owner->isCharacter())
    useItemAt(reinterpret_cast<Character*>(owner), item, x, y);
}

void ActionsComponent::useItemAt(Character *user, InventoryItem *item, int x, int y)
{
  if (requireTurn(user))
  {
    auto* actions = user->getActionQueue();

    actions->reset();
    if (user->getDistance(QPoint(x, y)) > item->getRange())
      actions->pushReachCase(x, y, item->getRange());
    actions->pushItemUseAt(x, y, item);
    if (actions->start())
      swapMouseMode();
  }
}

void ActionsComponent::pickUpItem(Character* character, InventoryItem* item)
{
  Inventory* inventory = character->getInventory();
  StatModel* statistics = character->getStatistics();

  if (Weight::fits(inventory->getTotalWeight() + item->getWeight(), statistics->get_carryWeight()))
  {
    detachObject(item);
    inventory->addItem(item);
    if (character == getPlayer())
      Game::get()->getSoundManager()->play("pick-up");
  }
  else if (character == getPlayer())
    Game::get()->appendToConsole(I18n::get()->t("messages.cannot-carry-more"));
}

int ActionsComponent::getUseSuccessRate(DynamicObject* target) const
{
  switch (interactionType)
  {
  case SkillUse:
    return 100;
  case SpellUse:
    return Spell::requireSpell(activeSkill).getUseSuccessRate(getPlayer(), target);
  case ItemUse:
    if (activeItem)
      return activeItem->getUseSuccessRate(target);
    break ;
  }
  return 0;
}

int ActionsComponent::getUseAtSuccessRate(int x, int y) const
{
  switch (interactionType)
  {
  case SkillUse:
    return 1;
  case SpellUse:
    return Spell::requireSpell(activeSkill).getUseSuccessRateAt(getPlayer(), x, y);
  case ItemUse:
    if (activeItem)
      return activeItem->getUseAtSuccessRate(x, y);
    break ;
  }
  return 0;
}

int ActionsComponent::getTargetZoneSize() const
{
  switch (interactionType)
  {
  case SkillUse:
    break ;
  case SpellUse:
    return Spell::requireSpell(activeSkill).getZoneTargetSize(getPlayer());
  case ItemUse:
    if (activeItem)
      return activeItem->getZoneTargetSize();
    break ;
  }
  return 1;
}
