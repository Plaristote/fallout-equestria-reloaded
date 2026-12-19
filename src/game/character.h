#ifndef  CHARACTER_H
# define CHARACTER_H

# include "globals.h"
# include "dices.hpp"
# include "cmap/statmodel.h"
# include "diplomacy.hpp"
# include <QPointer>
# include "characters/buffs.h"
# define CHARACTER_MAX_MORALE 100

class ActionQueue;

class Character : public CharacterBuffs
{
  Q_OBJECT
  typedef CharacterBuffs ParentType;

  Q_PROPERTY(QObject* actionQueue READ qpropertyActionQueue CONSTANT)
  Q_PROPERTY(int actionPoints MEMBER actionPoints NOTIFY actionPointsChanged)
  Q_PROPERTY(int morale MEMBER morale NOTIFY moraleChanged)
  Q_PROPERTY(bool attacksOnSight MEMBER attacksOnSight NOTIFY attacksOnSightChanged)
  Q_PROPERTY(BalancedDiceRoller* dices MEMBER dices CONSTANT)
public:
  explicit Character(QObject *parent = nullptr);

  void update(qint64) override;
  void load(const QJsonObject&) override;
  void save(QJsonObject&) const override;

  QObject* qpropertyActionQueue() const { return reinterpret_cast<QObject*>(actionQueue); }
  ActionQueue*         getActionQueue() const { return actionQueue; }
  Q_INVOKABLE QString  getDialogName();
  unsigned int         getXpValue() const;
  int                  getMorale() const { return morale; }
  bool                 shouldJoinFight() const;
  Q_INVOKABLE bool     isMoving() const override { return Sprite::isMoving() || currentPath.size() > 0; }
  bool                 isSpriteMoving() const { return Sprite::isMoving(); }
  int                  getZIndex() const override { return isAlive() ? 2 : 1; }
  int                  getCoverValue() const override { return 10; }
  bool                 canGoThrough(Character*) const override;
  Q_INVOKABLE void     moveAway(Character*);
  Q_INVOKABLE bool     getPushedBy(Character* pusher);
  Q_INVOKABLE QJSValue findLootInRange(float radius, bool withContainers = false);
  Q_INVOKABLE bool     takeLoot(InventoryItem*, Inventory* from = nullptr);

  int  getInteractionDistance() const override;
  int  getSneakAbility() const override;
  bool isBlockingPath() const override { return isAlive() && !isPhased(); }

  enum AttackFlag
  {
    AttackLethal     = 1,
    AttackSanctioned = 2, // reserved for scripted damage
    AttackWasHostile = 4  // dealer was already an enemy
  };
  Q_ENUM(AttackFlag)

  bool                isUnconscious() const override { return unconscious || ParentType::isUnconscious(); }
  bool                hasInteractionOverlay() const override { return !isAlive(); }
  virtual QStringList getAvailableInteractions() const override;

  Q_INVOKABLE int   takeMitigableDamage(int damage, const QString& type, Character* dealer);
  Q_INVOKABLE int   takeDamage(int damage, Character* dealer);
  Q_INVOKABLE int   takeSanctionedDamage(int damage, Character* dealer);
  Q_INVOKABLE void  attackedBy(Character* dealer);
  Q_INVOKABLE Character* getLastKiller() const { return lastKiller; }
  Q_INVOKABLE bool  useActionPoints(int amount = 1, const QString& motive = "");
  inline int        getActionPoints() const { return actionPoints; }
  inline int        getMaxActionPoints() const { return statistics ? statistics->get_actionPoints() : 0; }
  void              resetActionPoints();
  Q_INVOKABLE void  fallAwayFrom(int x, int y, int distance);
  Q_INVOKABLE void  fall(int distance, const QString& direction);
  void              fall(int distance, Direction direction);
  Q_INVOKABLE void  fallUnconscious();
  Q_INVOKABLE void  wakeUp();
  bool              setFallAnimation();
  bool              setDeathAnimation();
  void              onIdle() override;

signals:
  void actionPointsChanged();
  void requireJoinCombat();
  void joinedCombat();
  void characterKill(Character* victim, Character* killer);
  void attacked(Character* dealer, int damage, int flags);
  void moraleChanged();
  void attacksOnSightChanged();

private slots:
  void onActionQueueCompleted();
  void onDisappearRequested();
  void afterDeathAnimation();

private:
  virtual QString getScriptPath() const override { return SCRIPTS_PATH + "characters"; }
  bool isForcedToRun() const override;

  int  applyDamage(int damage, Character* dealer, bool sanctioned);
  void reactToAttack(Character* dealer, bool sanctioned);
  void notifyAttack(Character* dealer, int damage, bool lethal, bool sanctioned, bool wasHostile);
  QPointer<Character> lastKiller;

  ActionQueue* actionQueue;
  bool unconscious = false;
  int actionPoints = 0;
  int morale = CHARACTER_MAX_MORALE;
  bool attacksOnSight = true;
  QJSValue jsActionQueue;
  BalancedDiceRoller* dices = nullptr;
};

# include "characters/field_of_view.hpp"
#endif // CHARACTER_H
