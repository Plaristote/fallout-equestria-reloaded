#include "field_of_view.hpp"
#include "../character.h"
#include "game/dices.hpp"
#include "game.h"
#include <algorithm>

using namespace std;

static bool isCharacterInRange(const Character& self, const Character& other, float radius)
{
  return (&other != &self) && other.getDistance(&self) < radius;
}

FieldOfView::FieldOfView(Character& character) : QObject(&character), character(character)
{
  interval = 1;
  timeLeft = 0;
  hasChanges = false;
  connect(this, &FieldOfView::characterDetected,   this, std::bind(&FieldOfView::characterDetectionUpdated, this, std::placeholders::_1, true));
  connect(this, &FieldOfView::characterUndetected, this, std::bind(&FieldOfView::characterDetectionUpdated, this, std::placeholders::_1, false));
}

FieldOfView::~FieldOfView()
{
}

QJSValue FieldOfView::getEnemies() const
{
  auto& engine = Game::get()->getScriptEngine();
  QJSValue retval = engine.newArray();
  QJSValue push = retval.property("push");

  for (Character* character : GetDetectedEnemies())
    push.callWithInstance(retval, QJSValueList() << character->asJSValue());
  return retval;
}

QJSValue FieldOfView::getCharactersInRange() const
{
  auto& engine = Game::get()->getScriptEngine();
  QJSValue retval = engine.newArray();
  QJSValue push = retval.property("push");

  for (Character* character : GetCharactersInRange())
    push.callWithInstance(retval, QJSValueList() << character->asJSValue());
  return retval;
}

QJSValue FieldOfView::getAllies() const
{
  auto& engine = Game::get()->getScriptEngine();
  QJSValue retval = engine.newArray();
  QJSValue push = retval.property("push");

  for (Character* character : GetDetectedAllies())
    push.callWithInstance(retval, QJSValueList() << character->asJSValue());
  return retval;
}

QJSValue FieldOfView::getNonHostiles() const
{
  auto& engine = Game::get()->getScriptEngine();
  QJSValue retval = engine.newArray();
  QJSValue push = retval.property("push");

  for (Character* character : GetDetectedNonHostile())
    push.callWithInstance(retval, QJSValueList() << character->asJSValue());
  return retval;
}

QJSValue FieldOfView::getCharacters() const
{
  auto& engine = Game::get()->getScriptEngine();
  QJSValue retval = engine.newArray();
  QJSValue push = retval.property("push");

  for (Character* character : GetDetectedCharacters())
    push.callWithInstance(retval, QJSValueList() << character->asJSValue());
  return retval;
}

void FieldOfView::SetIntervalDurationFromStatistics(void)
{
  unsigned short   duration   = 3;
  const StatModel* statistics = character.getStatistics();

  if (statistics)
  {   
    unsigned short perception = std::min<unsigned short>(statistics->property("perception").toInt(), 10);

    duration = (10 - perception) / 2;
  }
  interval = (duration != 0 ? duration : 1) * 1000;
  timeLeft = interval;
}

void FieldOfView::update(qint64 delta)
{
  if (timeLeft <= delta && character.isAlive() && !character.isUnconscious())
    runTask();
  else
  {
    timeLeft -= delta;
    emit updated();
  }
}

void FieldOfView::runTask()
{
  SetIntervalDurationFromStatistics();
  LoseTrackOfCharacters(detected_enemies);
  LoseTrackOfCharacters(detected_characters);
  detectCharacters();
  timeLeft = interval;
  propagateChanges();
  emit refreshed();
}

void FieldOfView::propagateChanges()
{
  if (hasChanges)
  {
    hasChanges = false;
    emit changed();
  }
}

void FieldOfView::reset()
{
  const CharacterList forgotten = GetDetectedCharacters();

  detected_characters.clear();
  detected_enemies.clear();
  hasChanges = true;
  for (Character* other : forgotten)
    emit characterUndetected(other);
}

void FieldOfView::removeObject(DynamicObject* object)
{
  if (object->isCharacter())
    removeCharacter(reinterpret_cast<Character*>(object));
}

void FieldOfView::forget(Character* other)
{
  bool forgotten = false;

  for (EntryList* list : {&detected_enemies, &detected_characters})
  {
    auto it = std::find(list->begin(), list->end(), other);

    if (it != list->end())
    {
      list->erase(it);
      forgotten = true;
    }
  }
  if (forgotten)
  {
    hasChanges = true;
    emit characterUndetected(other);
    propagateChanges();
  }
}

void FieldOfView::removeCharacter(Character* character)
{
  disconnect(character, &DynamicObject::beforeDestroy, this, &FieldOfView::removeObject);
  for (auto it = detected_characters.begin() ; it != detected_characters.end() ;)
  {
    if (it->character == character)
    {
      it = detected_characters.erase(it);
      hasChanges = true;
      break ;
    }
    ++it;
  }
  for (auto it = detected_enemies.begin() ; it != detected_enemies.end() ;)
  {
    if (it->character == character)
    {
      it = detected_enemies.erase(it);
      hasChanges = true;
      break ;
    }
    ++it;
  }
}

FieldOfView::CharacterList FieldOfView::GetDetectedCharacters(void) const
{
  CharacterList list;

  AppendEntriesToCharacterList(detected_enemies,    list);
  AppendEntriesToCharacterList(detected_characters, list);
  return list;
}

FieldOfView::CharacterList FieldOfView::GetDetectedEnemies(void) const
{
  CharacterList list;

  AppendEntriesToCharacterList(detected_enemies, list);
  return list;
}

FieldOfView::CharacterList FieldOfView::GetDetectedCharactersMatching(std::function<bool (Character*)> functor) const
{
  CharacterList list = GetDetectedCharacters();
  
  for (auto it = list.begin() ; it != list.end() ;)
  {
    if (functor(*it))
      ++it;
    else
      it = list.erase(it);
  }
  return list;
}

FieldOfView::CharacterList FieldOfView::GetDetectedNonHostile(void) const
{
  return (GetDetectedCharactersMatching([this](Character* detected_character) -> bool
  {
    return !(character.isAlly(detected_character)) && !(character.isEnemy(detected_character));
  }));
}

FieldOfView::CharacterList FieldOfView::GetDetectedAllies(void) const
{
  return GetDetectedCharactersMatching([this](Character* detected_character) -> bool
  {
    return character.isAlly(detected_character);
  });
}

void FieldOfView::AppendEntriesToCharacterList(const EntryList& entries, CharacterList& list) const
{
  for (auto it = entries.begin() ; it != entries.end() ; ++it)
  {
    if (it->character)
      list.push_back(it->character);
  }
}

bool FieldOfView::hasLivingEnemiesInSight(void) const
{
  for (auto iterator = detected_enemies.begin() ; iterator != detected_enemies.end() ; ++iterator)
  {
    if ((**iterator).isAlive())
      return true;
  }
  return false;
}

bool FieldOfView::isDetected(const Character* character_to_check) const
{
  if (character.isEnemy(character_to_check))
    return IsCharacterInList(character_to_check, detected_enemies);
  return IsCharacterInList(character_to_check, detected_characters);
}

bool FieldOfView::IsCharacterInList(const Character* character_to_check, const EntryList& list) const
{
  return (find(list.begin(), list.end(), character_to_check) != list.end());
}

inline bool FieldOfView::UpdateCharacterDetection(Character* checking_character)
{
  if (checking_character->isPhased())
    return false;
  if (character.isAlly(checking_character) || !checking_character->isAlive())
  {
    setCharacterDetected(checking_character);
    return true;
  }
  else if (character.hasLineOfSight(checking_character) && CheckIfEnemyIsDetected(*checking_character))
  {
    if (character.isEnemy(checking_character) && checking_character->isAlive())
    {
      setEnemyDetected(checking_character);
      return true;
    }
    else
    {
      setCharacterDetected(checking_character);
      return true;
    }
  }
  return false;
}

bool FieldOfView::detectCharacter(Character* other)
{
  return other
     && other != &character
     && isCharacterInRange(character, *other, GetRadius())
     && UpdateCharacterDetection(other);
}

void FieldOfView::detectCharacters()
{
  CharacterList characters_in_range = GetCharactersInRange();
  auto          iterator            = characters_in_range.begin();

  for (; iterator < characters_in_range.end() ; ++iterator)
  {
    Character* checking_character = *iterator;

    if (checking_character != &character) [[likely]]
      UpdateCharacterDetection(checking_character);
  }
}

bool FieldOfView::CheckIfEnemyIsDetected(Character& enemy) const
{
  return !(enemy.isSneaking()) || CheckIfSneakingEnemyIsDetected(enemy);
}

bool FieldOfView::CheckIfSneakingEnemyIsDetected(Character& enemy) const
{
  return enemy.tryDetection(&character);
}

void FieldOfView::setEnemyDetected(Character* enemy)
{
  if (enemy)
    InsertOrUpdateCharacterInList(*enemy, detected_enemies);
}

void FieldOfView::setCharacterDetected(Character* character)
{
  if (character)
  {
    if (this->character.isEnemy(character) && character->isAlive())
      setEnemyDetected(character);
    else
      InsertOrUpdateCharacterInList(*character, detected_characters);
  }
}

void FieldOfView::InsertOrUpdateCharacterInList(Character& character, EntryList& list)
{
  auto iterator = find(list.begin(), list.end(), &character);

  if (iterator != list.end())
    iterator->time_to_live = FOV_TTL;
  else
  {
    hasChanges = true;
    list.push_back(&character);
    connect(&character, &DynamicObject::beforeDestroy, this, &FieldOfView::removeObject);
    emit characterDetected(&character);
  }
}

float FieldOfView::GetRadius() const
{
  const StatModel* stat_controller = character.getStatistics();
  int              perception      = 5;

  if (stat_controller)
    perception = stat_controller->getPerception();
  return static_cast<float>(2 + perception * 3);
}

FieldOfView::CharacterList FieldOfView::GetCharactersInRange() const
{
  auto* level = LevelTask::get();

  if (level)
  {
    CharacterList characters = level->getCharactersInRange(character.getPosition(), GetRadius());

    characters.removeOne(&character);
    return characters;
  }
  return CharacterList();
}

FieldOfView::Entry::Entry(Character* character) : character(character), time_to_live(FOV_TTL)
{
}

bool FieldOfView::Entry::isAlive() const
{
  return !character.isNull() && character->isAlive() && !character->isPhased();
}

void FieldOfView::LoseTrackOfCharacters(EntryList& entries)
{
  auto character = entries.begin();

  while (character != entries.end())
  {
    character->time_to_live--;
    if (character->time_to_live < 0 || !character->isAlive())
    {
      Character* forgottenCharacter = character->character;

      character = entries.erase(character);
      hasChanges = true;
      emit characterUndetected(forgottenCharacter);
    }
    else
      character++;
  }
}
 
