#include "combat.h"
#include "game.h"
#include "game/characters/actionqueue.h"
#include "i18n.h"

double CombatComponent::combatSpeedOption = 1.0;

CombatComponent::CombatComponent(QObject *parent) : VisualEffectsComponent(parent)
{
  connect(this, &InteractionComponent::activeItemChanged,   this, &CombatComponent::onActiveItemChanged);
  connect(this, &CombatComponent::currentCombattantChanged, this, &CombatComponent::updateWaitingMode);
  connect(this, &CombatComponent::combatChanged,            this, &CombatComponent::updateWaitingMode);
  connect(this, &CombatComponent::combatChanged,            this, &CombatComponent::onCombatStateChanged);
  connect(this, &CombatComponent::combattantsChanged,       this, &CombatComponent::onCombattantsChanged);
  connect(this, &CombatComponent::currentCombattantChanged, this, &CombatComponent::onCurrentCombattantChanged);
  connect(this, &CombatComponent::scheduleCombatEnd,        this, &CombatComponent::tryToEndCombat, Qt::QueuedConnection);
}

void CombatComponent::updateWaitingMode()
{
  enableWaitingMode(combat && !isCharacterTurn(getPlayer()));
}

void CombatComponent::registerDynamicObject(DynamicObject* object)
{
  TextBubblesComponent::registerDynamicObject(object);
  if (object->isCharacter())
  {
    auto* character = dynamic_cast<Character*>(object);

    addCharacterObserver(
      character,
      connect(character, &Character::requireJoinCombat, [this, character]() { joinCombat(character); })
    );
    addCharacterObserver(
      character,
      connect(character, &Character::movementFinished, [this, character]() { if (combat && getPlayer()) { getPlayer()->getFieldOfView()->detectCharacter(character); } })
    );
  }
}

void CombatComponent::unregisterDynamicObject(DynamicObject* object)
{
  if (combat && object->isCharacter())
    leaveCombat(dynamic_cast<Character*>(object));
  TextBubblesComponent::unregisterDynamicObject(object);
}

bool CombatComponent::isPlayerTurn() const
{
  return isCharacterTurn(Game::get()->getPlayer());
}

bool CombatComponent::isCharacterTurn(Character *character) const
{
  return combatIterator >= 0 && combattants.size() > combatIterator && combattants[combatIterator] == character;
}

void CombatComponent::onActiveItemChanged()
{
  if (activeItem && activeItem->isCombatItem())
    joinCombat(Game::get()->getPlayer());
}

bool CombatComponent::characterJoiningCombat(Character* character)
{
  if (character->scriptCall("shouldJoinOngoingCombat").toBool())
  {
    joinCombat(character);
    return true;
  }
  return false;
}

void CombatComponent::joinCombat(Character* character)
{
  if (character && !isInCombat(character) && character->isAlive())
  {
    character->resetActionPoints();
    combattants << character;
    if (combat == false)
      startCombat(character);
    if (isInCombat(character))
    {
      emit character->joinedCombat();
      if (character == getPlayer())
        Game::get()->getTutorials()->trigger("combat");
      emit combattantsChanged();
    }
  }
}

void CombatComponent::startCombat(Character* character)
{
  if (!combat)
  {
    combat = true;
    combatRound = 1;
    emit combatChanged();
    emit currentCombattantChanged();
    initializeCharacterTurn(character);
  }
}

void CombatComponent::leaveCombat(Character* character)
{
  auto index = combattants.indexOf(character);

  if (index >= 0)
  {
    if (index == combatIterator)
      onNextCombatTurn();
    if (index <= combatIterator && combatIterator > 0)
      combatIterator--;
    finalizeArmorClassBonus(character);
    combattants.removeAll(character);
    emit combattantsChanged();
  }
}

bool CombatComponent::isCombatEnabled() const
{
  if (combattants.size() > 1 && combat == true)
  {
    const auto* player = getPlayer();
    auto check = [player](const Character* character) { return character != player && character->shouldJoinFight(); };
    auto it    = std::find_if(combattants.begin(), combattants.end(), check);

    return it != combattants.end();
  }
  return false;
}

bool CombatComponent::tryToEndCombat()
{
  if (!isCombatEnabled())
  {
    combat = false;
    combatIterator = 0;
    combattants.clear();
    emit combatChanged();
    emit combattantsChanged();
    return true;
  }
  return false;
}

void CombatComponent::sortCombattants()
{
  const QList<Character*> previousOrder = combattants;

  std::sort(combattants.begin(), combattants.end(), [](Character* a, Character* b) -> bool
  {
    return a->getStatistics()->get_sequence() > b->getStatistics()->get_sequence();
  });
  if (combattants != previousOrder)
    emit combattantsChanged();
}

void CombatComponent::removeDeadCombattants()
{ 
  for (auto it = 0 ; it < combattants.size() ;)
  {
    Character* character = combattants.at(it);

    if (!character->isAlive())
      leaveCombat(character);
    else
      ++it;
  }
}

void CombatComponent::onNextCombatTurn()
{
  Character* previous;
  Character* current;
  bool shouldFinalizeTurn = !nothingHappenedInCombatTurn();

  previous = combattants.at(combatIterator);
  if (isPlayerTurn())
  {
    if (mouseMode != MovementCursor)
      swapMouseMode();
  }
  qDebug() << "CombatComponent::onNextCombatTurn" << combatIterator;
  combatIterator = combatIterator + 1 >= combattants.size() ? 0 : combatIterator + 1;
  current  = combattants.at(combatIterator);
  if (previous && previous->isAlive())
    finalizeCharacterTurn(previous);
  if (combatIterator == 0)
  {
    if (shouldFinalizeTurn)
    {
      combatRound++;
      finalizeRound();
      current = combattants.at(combatIterator);
    }
    if (!tryToEndCombat())
      initializeCharacterTurn(current);
  }
  else
    initializeCharacterTurn(current);
  emit currentCombattantChanged();
}

bool CombatComponent::nothingHappenedInCombatTurn() const
{
  return combattants.size() < 2;
}

void CombatComponent::onCharacterDied(Character* character)
{
  finalizeArmorClassBonus(character);
  leaveCombat(character);
  TextBubblesComponent::onCharacterDied(character);
}

void CombatComponent::initializeArmorClassBonus(Character* character)
{
  int      armorClass;
  int      bonus = character->getActionPoints();
  QJSValue scripted = character->scriptCall("getEndTurnArmorClassBonus", QJSValueList() << bonus);

  if (scripted.isNumber())
    bonus = scripted.toInt();
  finalizeArmorClassBonus(character);
  armorClass = character->getStatistics()->get_armorClass();
  armorClassBonuses.insert(character, bonus);
  character->getStatistics()->set_armorClass(armorClass + bonus);
}

void CombatComponent::finalizeArmorClassBonus(Character* character)
{
  auto it = armorClassBonuses.find(character);

  if (it != armorClassBonuses.end())
  {
    int armorClass = character->getStatistics()->get_armorClass();

    character->getStatistics()->set_armorClass(armorClass - it.value());
    armorClassBonuses.erase(it);
  }
}

void CombatComponent::finalizeAllArmorClassBonus()
{
  for (Character* character : armorClassBonuses.keys())
    finalizeArmorClassBonus(character);
}

void CombatComponent::initializeCharacterTurn(Character* character)
{
  finalizeArmorClassBonus(character);
  if (!character->isUnconscious())
  {
    Game::get()->getMessageLog()->startCombatTurn(combatRound, character->getDisplayName());
    if (character == getPlayer())
      Game::get()->getSoundManager()->play("start-turn");
    character->getFieldOfView()->runTask();
    character->scriptCall("onTurnStart");
  }
  else
    onNextCombatTurn();
}

void CombatComponent::finalizeCharacterTurn(Character* character)
{
  if (character == getPlayer())
    Game::get()->getSoundManager()->play("end-turn");
  initializeArmorClassBonus(character);
  character->getActionQueue()->reset();
  character->resetActionPoints();
  character->updateTasks(WORLDTIME_TURN_DURATION);
}

void CombatComponent::finalizeRound()
{
  Game::get()->getTimeManager()->addElapsedMilliseconds(WORLDTIME_TURN_DURATION);
  sortCombattants();
}

bool CombatComponent::requireTurn(Character* character)
{
  if (!combat || !character || !isInCombat(character) || isCharacterTurn(character))
    return true;
  if (character == getPlayer())
    Game::get()->appendToConsole(I18n::get()->t("messages.not-your-turn"));
  return false;
}

void CombatComponent::passTurn(Character *character)
{
  if (isCharacterTurn(character))
    onNextCombatTurn();
}

void CombatComponent::onCombatStateChanged()
{
  Game::get()->getSoundManager()->play(combat ? "start-combat" : "end-combat");
  getPlayer()->getActionQueue()->reset();
  if (combat)
    scriptCall("onCombatStarted");
  else if (!combat)
  {
    finalizeAllArmorClassBonus();
    Game::get()->getMessageLog()->endCombat();
    scriptCall("onCombatEnded");
  }
}

void CombatComponent::onCurrentCombattantChanged()
{
  if (combat)
    scriptCall("onCurrentCombattantChanged");
}

void CombatComponent::onCombattantsChanged()
{
  if (combat)
    scriptCall("onCombattantsChanged");
}
