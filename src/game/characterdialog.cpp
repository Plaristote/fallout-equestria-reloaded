#include "globals.h"
#include "characterdialog.h"
#include "game.h"
#include "utils/javascript2i18n.hpp"
#include <QFile>
#include <QJsonArray>
#include <QDebug>

CharacterDialog::CharacterDialog(QObject *parent) : QObject(parent), player(nullptr)
{
  barter     = new BarterController(this);
  customFont = new CustomFont(this);
  mood       = "neutral";
  ambiance   = "wasteland";
  connect(this, &CharacterDialog::barterEnded, this, &CharacterDialog::onBarterEnded);
}

CharacterDialog::~CharacterDialog()
{
  if (script)
    delete script;
}

void CharacterDialog::swapNpc(Character* npc)
{
  if (npc)
  {
    this->npc = npc;
    if (npc->isCharacter())
      prepareDialogWithCharacter();
    emit npcChanged();
  }
}

void CharacterDialog::prepareDialogWithCharacter()
{
  Character* character = reinterpret_cast<Character*>(npc);

  barter->initialize(script, player, character);
  character->getFieldOfView()->setCharacterDetected(player);
  player->getFieldOfView()->setCharacterDetected(character);
}

bool CharacterDialog::load(const QString& name, Character* player, DynamicObject* npc, const QString& state)
{
  const QString path = SCRIPTS_PATH + "/dialogs/" + name;
  QFile file(path + ".json");

  if (file.open(QIODevice::ReadOnly))
  {
    this->player     = player;
    this->npc        = npc;
    translationGroup = "dialogs." + name;
    data.load(QJsonDocument::fromJson(file.readAll()).object());
    ambiance         = Game::get()->getDialogAmbiance(npc);
    script = new ScriptController(path + ".mjs");
    if (npc->isCharacter())
      prepareDialogWithCharacter();
    connect(npc, &DynamicObject::objectNameChanged, this, &CharacterDialog::nameChanged);
    script->initialize(this);
    if (loadState(state.isEmpty() ? getEntryPoint() : state))
    {
      emit ready();
      return true;
    }
  }
  else
    qDebug() << "Could not load dialog file " << (path + ".json");
  return false;
}

QString CharacterDialog::getEntryPoint()
{
  if (script->hasMethod("getEntryPoint"))
  {
    auto entryPoint = script->call("getEntryPoint");

    if (entryPoint.isString())
      return entryPoint.toString();
    else if (entryPoint.isObject())
      return data.registerAnonymousState(entryPoint);
  }
  return data.getDefaultEntryPoint();
}

bool CharacterDialog::isOptionAvailable(const QString &answer)
{
  return data.isAnswerAvailable(*this, answer);
}

void CharacterDialog::loadOption(const QString &answer)
{
  if (isOptionAvailable(answer))
    options.push_back(answer);
}

bool CharacterDialog::loadState(const QString& reference)
{
  const auto& stateData = data.findState(reference);
  DialogState state;

  if (stateData)
  {
    options.clear();
    if (!stateReference.isEmpty())
      stateHistory.push_front(stateReference);
    stateReference = reference;
    state   = stateData->setAsCurrentState(*this);
    text    = state.text;
    if (!state.mood.isEmpty())
      mood  = state.mood;
    for (const QString& answer : state.answers)
      loadOption(answer);
    if (options.length() == 0)
      options.push_back("exit");
    emit stateReferenceChanged();
    emit textChanged();
    emit optionsChanged();
    emit moodChanged();
    return true;
  }
  else
  {
    qDebug() << "CharacterDialog: ended prematurely, state not found:" << reference;
    emit dialogEnded();
  }
  return false;
}

void CharacterDialog::selectOption(const QString& answerSymbol)
{
  QString nextState;

  answerHistory.push_front(answerSymbol);
  if (answerSymbol != "exit")
    nextState = getNextState(answerSymbol);
  if (!nextState.isEmpty())
    loadState(nextState);
  else
    emit dialogEnded();
}

QString CharacterDialog::getNextState(const QString& answerSymbol)
{
  return data.triggerAnswer(*this, answerSymbol);
}

QString CharacterDialog::getName() const
{
  return npc ? npc->getDisplayName() : QString();
}

QString CharacterDialog::t(const QString &name, const QVariantMap& options) const
{
  QString translationPath = translationGroup + '.' + name;
  QVariantMap parameters{
    {"name", player ? player->getStatistics()->getName() : QString()},
    {"npc", npc && npc->isCharacter() ? reinterpret_cast<Character*>(npc)->getStatistics()->getName() : getName()}
  };

  parameters = fetchScriptVariablesFromTranslation(translationPath, parameters, script);
  for (auto it = options.begin() ; it != options.end() ; ++it)
    parameters.insert(it.key(), it.value());
  return I18n::get()->t(translationPath, parameters);
}

QString CharacterDialog::tWithFallback(const QString& name, const QVariantMap& options, const QString& fallback) const
{
  QString translationPath = translationGroup + '.' + name;

  if (I18n::get()->hasTranslation(translationPath))
    return t(name, options);
  return fallback;
}

QString CharacterDialog::getOptionText(const QString& key)
{
  const auto& answer = data.findAnswer(key);

  if (answer)
    return answer->getText(*this);
  return "[...]";
}

QStringList CharacterDialog::getStateList() const
{
  QStringList result;

  for (const auto& state : data.getStates())
    result.push_back(state->getSymbol());
  return result;
}

QStringList CharacterDialog::getAnswerList() const
{
  QStringList result;

  for (const auto& answer : data.getAnswers())
    result.push_back(answer->getSymbol());
  return result;
}

bool CharacterDialog::tryToBarter()
{
  if (npc->isCharacter() && barter->tryToBarter())
  {
    emit barterStarted();
    return true;
  }
  return false;
}

void CharacterDialog::onBarterEnded()
{
  if (script->hasMethod("onBarterEnded"))
    script->call("onBarterEnded");
}
