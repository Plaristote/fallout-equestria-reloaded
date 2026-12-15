#include "character.h"
#include "game/pathfinding/pushing.h"
#include "weight.h"
#include "game.h"
#include "leveltask.h"
#include "characters/actionqueue.h"
#include "characters/scavenging.h"
#include "cmap/race.h"
#include <cmath>

Character::Character(QObject *parent) : ParentType(parent)
{
  dices = new BalancedDiceRoller(this);
  setProperty("float", true);
  actionQueue = new ActionQueue(this);
  inventory->setUser(this);
  connect(actionQueue, &ActionQueue::queueCompleted, this, &Character::onActionQueueCompleted);
  connect(this, &Character::characterKill, this, &Character::died);
  connect(this, &Character::died, [this]() {
    QJSValueList args;

    if (lastKiller)
      args << lastKiller->asJSValue();
    scriptCall("onDied", args);
  });
  connect(this, &Character::died, this, &CharacterBuffs::clearBuffs, Qt::QueuedConnection);
  connect(this, &Character::died, this, &Character::blocksPathChanged);
  connect(this, &Character::died, getFieldOfView(), &FieldOfView::reset, Qt::QueuedConnection);
  connect(this, &Character::died, this, &DynamicObject::zIndexChanged);
  connect(this, &GridObjectComponent::phasedChanged, this, [this]() { if (isPhased()) { onDisappearRequested(); } });
  connect(this, &Sprite::animationFinished, this, &Character::afterDeathAnimation);
}

void Character::update(qint64 delta)
{
  ParentType::update(delta);
  if (isAlive())
  {
    auto* level = LevelTask::get();

    if (level && shouldJoinFight())
      level->joinCombat(this);
  }
}

bool Character::shouldJoinFight() const
{
  auto* level = LevelTask::get();
  bool canJoin = attacksOnSight || (level && level->alreadyInCombat());

  return canJoin && !unconscious && morale > 0 && hasLivingEnemiesInSight();
}

bool Character::isForcedToRun() const
{
  auto* level = LevelTask::get();

  return level && level->isInCombat(const_cast<Character*>(this));
}

void Character::onActionQueueCompleted()
{
  scriptCall("onActionQueueCompleted");
}

void Character::afterDeathAnimation()
{
  QString animationName = getAnimation();
  auto* level = LevelTask::get();

  if ((animationName.startsWith("fall") || animationName.startsWith("death")) && !isAlive())
  {
    unequipUseSlots();
    setAnimation("dead");
    if (level)
      level->addBloodStainAt(getPosition(), static_cast<unsigned char>(getCurrentFloor()));
  }
  else if (getAnimation().startsWith("get-up"))
    setAnimation("idle");
}

void Character::onIdle()
{
  if (isUnconscious() || !isAlive())
    setAnimation("dead");
  else
    ParentType::onIdle();
}

int Character::takeMitigableDamage(int damage, const QString& type, Character* dealer)
{
  if (isAlive())
  {
    QJSValueList params = QJSValueList() << damage << type;
    QJSValue result;

    if (dealer)
      params << dealer->asJSValue();
    result = scriptCall("mitigateDamage", params);
    if (result.isNumber())
      damage = std::max(0, result.toInt());
    return takeDamage(damage, dealer);
  }
  return 0;
}

int Character::takeDamage(int damage, Character* dealer)
{
  return applyDamage(damage, dealer, false);
}

int Character::takeSanctionedDamage(int damage, Character* dealer)
{
  return applyDamage(damage, dealer, true);
}

int Character::applyDamage(int damage, Character* dealer, bool sanctioned)
{
  int  lostHitPoints = 0;
  bool lethal        = false;
  const bool wasHostile = dealer && dealer != this && isEnemy(dealer);

  if (isAlive())
  {
    const int previousHp = getStatistics()->getHitPoints();
    auto hp = previousHp - damage;

    if (hasAnimation("damaged") && !getAnimation().startsWith("fall"))
      setAnimation("damaged");
    getStatistics()->setHitPoints(hp);
    lostHitPoints = previousHp - std::max<int>(getStatistics()->getHitPoints(), 0);
    lethal = hp <= 0;
    if (lethal)
    {
      if (!setDeathAnimation())
        afterDeathAnimation();
      blocksPath = false;
      lastKiller = dealer;
      emit characterKill(this, dealer);
      emit blocksPathChanged();
    }
    else
      reactToAttack(dealer, sanctioned);
    if (hp > 0)
    {
      QJSValueList args = QJSValueList() << damage;

      if (dealer)
        args << dealer->asJSValue();
      scriptCall("onDamageTaken", args);
    }
    if (dealer && dealer != this)
      notifyAttack(dealer, lostHitPoints, lethal, sanctioned, wasHostile);
  }
  return lostHitPoints;
}

void Character::attackedBy(Character* dealer)
{
  const bool wasHostile = dealer && dealer != this && isEnemy(dealer);

  reactToAttack(dealer, false);
  if (dealer && dealer != this && isAlive())
    notifyAttack(dealer, 0, false, false, wasHostile);
}

void Character::notifyAttack(Character* dealer, int damage, bool lethal, bool sanctioned, bool wasHostile)
{
  const int flags = (lethal     ? AttackLethal     : 0)
                  | (sanctioned ? AttackSanctioned : 0)
                  | (wasHostile ? AttackWasHostile : 0);

  emit attacked(dealer, damage, flags);
  scriptCall("onAttacked", QJSValueList() << dealer->asJSValue() << damage << flags);
}

void Character::reactToAttack(Character* dealer, bool sanctioned)
{
  if (dealer != nullptr && dealer != this && !isAlly(dealer))
  {
    if (!sanctioned && !isEnemy(dealer))
      addGrudge(dealer);
    getFieldOfView()->setEnemyDetected(dealer);
    emit requireJoinCombat();
  }
}

int Character::getInteractionDistance() const
{
  return isAlive() ? 1 : 0;
}

int Character::getSneakAbility() const
{
  int      ability = statistics ? statistics->get_sneak() : DetectableComponent::getSneakAbility();
  QJSValue modified = scriptCall("modifySneakAbility", QJSValueList() << ability);

  return modified.isNumber() ? modified.toInt() : ability;
}

QStringList Character::getAvailableInteractions() const
{
  if (isAlive())
    return DynamicObject::getAvailableInteractions();
  return StorageObject::getAvailableInteractions();
}

void Character::moveAway(Character* target)
{
  auto* level = LevelTask::get();

  if (level) [[likely]]
  {
    QVector<QPoint> candidates = getAvailableSurroundingCases();

    if (!actionQueue->isEmpty() || (level->isInCombat(this) && getActionPoints() == 0))
      return ;
    std::sort(candidates.begin(), candidates.end(), [target](QPoint a, QPoint b)
    {
      return target->getDistance(a) > target->getDistance(b);
    });
    if (candidates.length() > 0)
    {
      QPoint destination = candidates.first();

      actionQueue->reset();
      actionQueue->pushMovement(destination.x(), destination.y());
      actionQueue->start();
    }
  }
}

bool Character::getPushedBy(Character* pusher)
{
  auto* level = LevelTask::get();
  auto* grid  = level ? level->getFloorGrid(getCurrentFloor()) : nullptr;
  auto* here  = grid ? grid->getGridCase(getPoint()) : nullptr;

  if (pusher && canGoThrough(pusher))
  {
    auto candidates = Pushing::escapeCases(*here, pusher->getPoint());
    const QList<Point>& pusherPath = pusher->getCurrentPath();

    if (!candidates.isEmpty())
    {
      // Get away from the pusher, yet avoid his path
      std::sort(candidates.begin(), candidates.end(), [&](const LevelGrid::CaseContent* a, const LevelGrid::CaseContent* b)
      {
        bool inTheWayA = pusherPath.contains(a->position);
        bool inTheWayB = pusherPath.contains(b->position);

        if (inTheWayA != inTheWayB)
          return inTheWayB;
        return GridComponent::getSquaredDistance(pusher->getPosition(), a->position)
             > GridComponent::getSquaredDistance(pusher->getPosition(), b->position);
      });
      Point destination = candidates.first()->position;

      // Trade place with pusher if there's no other options
      if (pusherPath.contains(destination))
        destination = pusher->getPoint();
      connect(this, &Sprite::movementFinished, this, [this]()
      {
        if (!getAnimation().startsWith("fall"))
          onIdle();
      }, Qt::SingleShotConnection);
      moveTo(destination);
      return true;
    }
  }
  return false;
}

QString Character::getDialogName()
{
  return script ? script->property("dialog").toString() : "";
}

unsigned int Character::getXpValue() const
{
  return script ? script->property("xpValue").toUInt() : 25;
}

bool Character::useActionPoints(int amount, const QString& actionType)
{
  auto* level = LevelTask::get();

  if (level && level->isInCombat(this))
  {
    if (amount <= actionPoints)
    {
      actionPoints -= amount;
      emit actionPointsChanged();
      if (level->getPlayer() == this)
      {
        auto* stats = getStatistics();
        auto  maxActionPoints = stats->get_actionPoints();
        double duration = std::ceil(static_cast<double>(WORLDTIME_TURN_DURATION) / static_cast<double>(maxActionPoints) * static_cast<double>(amount));

        updateFieldOfView(duration);
      }
      return true;
    }
    return false;
  }
  return isAlive();
}

void Character::fallAwayFrom(int x, int y, int distance)
{
  int directionFlag = 0;

  if (x > position.x())
    directionFlag |= LeftDir;
  else if (x < position.x())
    directionFlag |= RightDir;
  if (y > position.y())
    directionFlag |= UpperDir;
  else if (y < position.y())
    directionFlag |= BottomDir;
  fall(distance, static_cast<Direction>(directionFlag));
}

void Character::fall(int distance, const QString &directionName)
{
  if (distance && directionByName.contains(directionName))
  {
    Direction direction = directionByName[directionName];

    fall(distance, direction);
  }
  else
    setFallAnimation();
}

void Character::fall(int distance, Direction direction)
{
  auto*  level  = LevelTask::get();
  QPoint from   = getPosition();
  QPoint target = from;

  if (direction != NoDir && level)
  {
    auto* grid  = level->getGrid();

    while (distance > 0)
    {
      QPoint candidate = target;
      auto*  currentCase = grid->getGridCase(candidate.x(), candidate.y());

      if (direction & UpperDir)
        candidate.ry() -= 1;
      else if (direction & BottomDir)
        candidate.ry() += 1;
      if (direction & LeftDir)
        candidate.rx() -= 1;
      else if (direction & RightDir)
        candidate.rx() += 1;
      if (currentCase && !currentCase->isLinkedTo(candidate))
        break ;
      target = candidate;
      distance--;
    }
  }
  actionQueue->reset();
  actionQueue->pushSliding(target);
  actionQueue->start();
}

void Character::fallUnconscious()
{
  if (!unconscious)
  {
    unconscious = true;
    actionPoints = 0;
    setFallAnimation();
    emit actionPointsChanged();
    emit unconsciousChanged();
    scriptCall("onFellUnconscious");
  }
}

void Character::wakeUp()
{
  if (unconscious)
  {
    unconscious = false;
    setAnimation("get-up");
    emit unconsciousChanged();
  }
}

bool Character::setFallAnimation()
{
  if (!getAnimation().startsWith("fall"))
  {
    if (hasAnimation("fall"))
    {
      setAnimation("fall");
      scriptCall("onFell");
      return true;
    }
  }
  return false;
}

bool Character::setDeathAnimation()
{
  if (!getAnimation().startsWith("death"))
  {
    if (hasAnimation("death"))
    {
      setAnimation("death");
      return true;
    }
    return setFallAnimation();
  }
  return false;
}

void Character::resetActionPoints()
{
  actionPoints = isAlive() ? getStatistics()->get_actionPoints() : 0;
  emit actionPointsChanged();
}

void Character::load(const QJsonObject& data)
{
  actionPoints   = data["ap"].toInt();
  unconscious    = data["ko"].toBool(false);
  morale         = data["morale"].toInt(CHARACTER_MAX_MORALE);
  attacksOnSight = data["attacksOnSight"].toBool(true);
  ParentType::load(data);
}

void Character::save(QJsonObject& data) const
{
  data["ap"] = actionPoints;
  if (unconscious)
    data["ko"] = unconscious;
  if (morale != CHARACTER_MAX_MORALE)
    data["morale"] = morale;
  if (!attacksOnSight)
    data["attacksOnSight"] = attacksOnSight;
  ParentType::save(data);
}

QJSValue Character::findLootInRange(float radius, bool withContainers)
{
  typedef CharacterScavengingCandidate Candidate;
  auto*                     level  = LevelTask::get();
  CharacterScavengingFilter scavengingFilter(*this);
  QList<DynamicObject*>     objects;
  Candidate::List           candidates;

  scavengingFilter.radius = radius;
  scavengingFilter.withContainers = withContainers;
  if (level && isAlive())
  {
    objects = level->findDynamicObjects([&](DynamicObject& candidate) { return scavengingFilter(candidate); });
    for (DynamicObject* object : objects)
    {
      Candidate candidate = Candidate::from(object);

      candidate.pathCost = getActionQueue()->getReachApCost(candidate.object, candidate.object->getInteractionDistance());
      if (candidate.pathCost >= 0)
        candidates << candidate;
    }
    std::sort(candidates.begin(), candidates.end());
    return Candidate::toJSValue(candidates, this);
  }
  return Game::get()->getScriptEngine().newArray();
}

bool Character::takeLoot(InventoryItem* item, Inventory* from)
{
  LevelTask* level;

  if (!item || !isAlive() || !statistics)
    return false;
  if (!Weight::fits(inventory->getTotalWeight() + item->getWeight(), statistics->get_carryWeight()))
    return false;
  if (from)
  {
    if (!from->contains(item))
      return false;
    from->removeItem(item);
    inventory->addItem(item);
  }
  else if ((level = LevelTask::get()) != nullptr)
    level->pickUpItem(this, item);
  else
    return false;
  return true;
}
  
bool Character::canGoThrough(Character* character) const
{
  return isAlive() && actionQueue->isEmpty() && CharacterMovement::canGoThrough(character);
}

void Character::onDisappearRequested()
{
  auto* level = LevelTask::get();

  if (level)
  {
    for (Character* other : level->findCharacters([this](Character& candidate) { return &candidate != this; }))
      other->getFieldOfView()->forget(this);
  }
}
