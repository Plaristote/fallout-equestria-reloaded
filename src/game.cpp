#include "globals.h"
#include "game.h"
#include "game/spell.h"
#include "musicmanager.h"
#include "game/mousecursor.h"
#include "i18n.h"
#include <QFile>
#include <QDir>
#include "editor/leveleditorcontroller.h"
#include "cmap/perk.h"
#include "game/inventoryitemlibrary.h"

Game* Game::instance = nullptr;
const QString nullTargetZone("_load");

bool shouldSaveTasks()
{
  return Game::get() && !Game::get()->getIsGameEditor();
}

bool shouldSaveVariables()
{
  return !Game::get() || !Game::get()->getIsGameEditor();
}

Game::Game(QObject *parent) : StorableObject(parent), timePasser(this)
{
  if (instance != nullptr)
    throw std::runtime_error("can't have two Game instances at once");
  instance = this;
  Spell::clearCache();
  dataEngine = new DataEngine(this);
  timeManager = new TimeManager(this);
  diplomacy = new WorldDiplomacy(*dataEngine);
  playerParty = new CharacterParty(this);
  playerParty->setFactionName("player");
  worldmap = new WorldMap(this);
  randomEncounters = new RandomEncounterController(this);
  uniqueCharacterStorage = new UniqueCharacterStorage(this);
  quests = new QuestManager(this);
  tutorials = new TutorialManager(this);
  connect(dataEngine, &DataEngine::reputationChanged, this, [this]() { tutorials->trigger("reputation"); });
  taskManager = new TaskRunner(this);
  dices = new BalancedDiceRoller(this);
  messageLog = new GameLog(this);
  connect(I18n::get(), &I18n::translationsChanged, messageLog, &GameLog::retranslate);
  SoundManager::get()->initialize();
  scriptEngine.installExtensions(QJSEngine::ConsoleExtension);
  scriptEngine.globalObject().setProperty("game", scriptEngine.newQObject(this));
  scriptEngine.globalObject().setProperty("worldmap", scriptEngine.newQObject(worldmap));
  scriptEngine.globalObject().setProperty("quests", scriptEngine.newQObject(quests));
  scriptEngine.globalObject().setProperty("musicManager", scriptEngine.newQObject(MusicManager::get()));
  scriptEngine.globalObject().setProperty("dices", scriptEngine.newQObject(dices));
  scriptEngine.globalObject().setProperty("i18n", scriptEngine.newQObject(I18n::get()));
  scriptEngine.globalObject().setProperty("itemLibrary", scriptEngine.newQObject(InventoryItemLibrary::get()));
  Race::initialize();
  Trait::initialize();
  Perk::initialize();

  connect(worldmap, &WorldMap::cityEntered, this, &Game::onCityEntered);
  connect(&timePasser, &TimePasser::stateChanged, this, &Game::fastPassingChanged);
  connect(this, &Game::gameOver, this, &Game::onGameOver);
  connect(this, &Game::levelChanged, this, &Game::onLevelChanged);
  connect(this, &Game::gameFinished, this, [this]() { isGameOver = true; });
  connect(this, &Game::gameEditorEnabled, dataEngine, [this]() { dataEngine->enableGameEditorMode(isGameEditor); });
}

Game::~Game()
{
  if (SoundManager::get())
    SoundManager::get()->stop();
  scriptEngine.collectGarbage();
  if (instance == this)
    instance = nullptr;
  delete diplomacy;
  if (script)
    delete script;
}

void Game::deleteLater()
{
  if (currentLevel)
    destroyLevelTask();
  instance = nullptr;
  QObject::deleteLater();
}

QJSValue Game::eval(const QString& command)
{
  return scriptEngine.evaluate(command);
}

QString Game::consoleEval(const QString &command)
{
  return eval(command).toString();
}

QVariantList Game::getEndGameSlides() const
{
  QVariantList slides;

  if (script && script->hasMethod("getEndGameSlides"))
  {
    QJSValue result = script->call("getEndGameSlides");
    int length = result.property("length").toInt();

    for (int i = 0 ; i < length ; ++i)
    {
      QJSValue element = result.property(i);
      slides << element.toVariant();
    }
  } 
  return slides;
}

void Game::newPlayerParty(StatModel* statistics)
{
  player = new Character(this);
  player->setObjectName("player");
  player->setStatistics(statistics);
  player->setScript("player.mjs");
  player->setProperty("attacksOnSight", false);
  playerParty->addCharacter(player);
  initializeEvents();
  initializeScript();
  if (script && script->hasMethod("initialize"))
    script->call("initialize");
}

void Game::onLevelChanged()
{
  if (script && script->hasMethod("onLevelChanged"))
    script->call("onLevelChanged");
}

void Game::onGameOver()
{
  isGameOver = true;
  if (player)
    disconnect(player, &Character::died, this, &Game::gameOver);
  disconnect(diplomacy, &WorldDiplomacy::update, this, &Game::onDiplomacyUpdate);
}

void Game::initializeEvents()
{
  connect(diplomacy, &WorldDiplomacy::update, this, &Game::onDiplomacyUpdate);
  connect(player->getInventory(), &Inventory::itemPicked, quests, &QuestManager::onItemPicked);
  connect(player, &Character::died, this, &Game::gameOver);
  connect(player->getStatistics(), &StatModel::levelChanged, player, [this]() { if (player->getStatistics()->property("level").toInt() > 1) getSoundManager()->play("pipbuck/levelup"); });
}

void Game::loadFromDataEngine(std::function<void()> callback)
{
  QString currentLevelName = dataEngine->getCurrentLevel();
  const QJsonObject& variables = dataEngine->getVariables();

  StorableObject::load(variables);
  messageLog->loadStatistics(variables["logStatistics"].toObject());
  taskManager->load(variables);
  diplomacy->initialize();
  timeManager->load(dataEngine->getTimeData());
  playerParty->load(dataEngine->getPlayerParty());
  uniqueCharacterStorage->load(dataEngine->getUniqueCharacterStorage());
  worldmap->load(dataEngine->getWorldmap());
  quests->load(dataEngine->getQuests());
  tutorials->load(variables["tutorials"].toObject());
  player = playerParty->getCharacters().first();
  initializeEvents();
  if (!currentLevelName.isEmpty())
  {
    loadLevel(currentLevelName, nullTargetZone, [this, callback, &variables]()
    {
      if (currentLevel)
        currentLevel->loadCombatState(variables);
      script->call("onLoaded");
      callback();
    });
  }
  else
    emit levelChanged();
  initializeScript();
  if (currentLevelName.isEmpty())
  {
    script->call("onLoaded");
    callback();
  }
}

void Game::initializeScript()
{
  script = new ScriptController(SCRIPTS_PATH + "main.mjs");
  taskManager->setScriptController(script);
  script->initialize(this);
}

QStringList Game::getCharacterTemplateList() const
{
  QDir directory(ASSETS_PATH + "characterTemplates");
  QStringList results = directory.entryList(QStringList() << "*.json");

  for (QString& name : results)
    name = name.remove(".json");
  return results;
}

void Game::prepareEditor()
{
  getDataEngine()->loadFromFile("");
  uniqueCharacterStorage->load(getDataEngine()->getUniqueCharacterStorage());
  uniqueCharacterStorage->log();
  worldmap->load(dataEngine->getWorldmap());
}

QJSValue Game::loadScript(const QString& path)
{
  QJSValue module(false);

  if (QFileInfo(path).exists())
  {
    module = scriptEngine.importModule(path);
    if (module.isError())
    {
      qDebug() << "Couldn't load module" << path << ": uncaught exception at line "
               << module.property("lineNumber").toInt() << ":" << module.property("fileName").toString() << ":" << module.property("message").toString();
      module = false;
    }
  }
  else
    qDebug() << "Couldn't load module" << path << ": file does not exist";
  return module;
}

void Game::onCityEntered(QString name)
{
  switchToLevel(name, "");
}

void Game::onCityEnteredAt(const QString& name, const QString& zone)
{
  switchToLevel(name, zone);
}

LevelTask* Game::newLevelTask()
{
#ifdef GAME_EDITOR
  if (isGameEditor)
    return new LevelEditorController(this);
#endif
  return new LevelTask(this);
}

void Game::setupPlayerPartyIntoLevel(const QString& targetZone)
{
  if (!isGameEditor)
  {
    if (targetZone != nullTargetZone)
    {
      if (currentLevel->insertPartyIntoZone(playerParty, targetZone))
        return ;
      qDebug() << "Game::loadLevel: failed to insert player party into `" << targetZone << '`';
      if (currentLevel->insertPartyIntoZone(playerParty))
        return ;
      qDebug() << "Game::loadLevel: failed to insert player party into the default entry zone";
    }
    playerParty->loadIntoLevel(currentLevel);
  }
}

void Game::loadLevel(const QString &name, const QString& targetZone, QJSValue callback)
{
  if (callback.isCallable())
    loadLevel(name, targetZone, [callback]() { QJSValue(callback).call(); });
  else
    loadLevel(name, targetZone, std::function<void()>());
}

void Game::loadLevel(const QString &name, const QString& targetZone, std::function<void()> callback)
{
  QTimer* timer;

  if (player && !player->isAlive())
    return ;
  emit requestLoadingScreen();
  timer = new QTimer(this);
  timer->start(500);
  connect(timer, &QTimer::timeout, timer, &QObject::deleteLater);
  connect(timer, &QTimer::timeout, this, [this, name, targetZone, callback]()
  {
    auto scriptObject = scriptEngine.globalObject();

    setProperty("saveLock", false);
    MusicManager::get()->play(name);
    dataEngine->setCurrentLevel(name);
    currentLevel = newLevelTask();
    scriptObject.setProperty("level", scriptEngine.newQObject(currentLevel));
    connect(currentLevel, &LevelTask::displayConsoleMessage, this, &Game::appendToConsole);
    connect(currentLevel, &LevelTask::exitZoneEntered, this, &Game::changeZone, Qt::QueuedConnection);
    try
    {
      qDebug() << "Game::loadLevel" << name << targetZone << isGameEditor;
      currentLevel->load(name, dataEngine);
      currentLevel->setPaused(false);
      setupPlayerPartyIntoLevel(targetZone);
      if (!isGameEditor)
        currentLevel->onLoaded();
    }
    catch (const std::runtime_error& error)
    {
      delete currentLevel;
      currentLevel = nullptr;
      emit loadError(QString(error.what()));
    }
    if (callback)
      callback();
    emit levelChanged();
  });
}

void Game::switchToLevel(const QString& name, const QString& targetZone, QJSValue callback)
{
  auto function = [=]()
  {
    if (!isGameOver)
      loadLevel(name, targetZone, callback);
  };
  static QMetaObject::Connection listener;

  if (exitingLevel)
  {
    disconnect(listener);
    listener = connect(currentLevel, &QObject::destroyed, function);
  }
  else if (currentLevel)
  {
    listener = connect(currentLevel, &QObject::destroyed, function);
    exitLevel(true);
  }
  else
  {
    tutorials->onLevelLeft(); // leaving the world map
    function();
  }
}

void Game::switchToCity(const QString& name, const QString& levelName, const QString& targetZone, QJSValue callback)
{
  WorldMapCity* city = worldmap->getCity(name);

  if (city)
  {
    QString targetLevel = levelName.isEmpty() ? city->getLevel() : levelName;

    worldmap->moveToCity(city);
    switchToLevel(targetLevel, targetZone, callback);
  }
  else
    qDebug() << "Game::switchToCity: " << name << " is not a city name";
}

void Game::destroyLevelTask()
{
  emit levelDestroy();
  currentLevel->deleteLater();
  currentLevel = nullptr;
}

void Game::exitLevel(QJSValue callback)
{
  auto function = [callback]() { callback.call(); };
  static QMetaObject::Connection listener;

  if (currentLevel)
  {
    if (exitingLevel)
    {
      disconnect(listener);
      listener = connect(currentLevel, &QObject::destroyed, function);
    }
    else
    {
      listener = connect(currentLevel, &QObject::destroyed, function);
      exitLevel(false);
    }
  }
  else
    function();
}

#ifdef GAME_EDITOR
bool Game::forgetLevel(const QString& name)
{
  if (!currentLevel || currentLevel->getName() != name)
  {
    uniqueCharacterStorage->forgetLevel(name);
    return dataEngine->forgetLevel(name);
  }
  return false;
}
#endif

void Game::exitLevel(bool silent)
{
  if (currentLevel)
  {
    auto* timer = new QTimer(this);

    emit requestLoadingScreen();
    exitingLevel = true;
    tutorials->onLevelLeft();
    timer->setInterval(500);
    timer->start();
    if (!silent)
      script->call("onExitingLevel");
    connect(timer, &QTimer::timeout, timer, &QObject::deleteLater);
    connect(timer, &QTimer::timeout, this, [this, silent]()
    {
      auto scriptObject = scriptEngine.globalObject();

      MusicManager::get()->play("worldmap");
      disconnect(currentLevel, &LevelTask::displayConsoleMessage, this, &Game::appendToConsole);
      disconnect(currentLevel, &LevelTask::exitZoneEntered, this, &Game::changeZone);
      playerParty->extractFromLevel(currentLevel);
      uniqueCharacterStorage->saveUniqueCharactersFromLevel(currentLevel);
      currentLevel->onExit();
      currentLevel->save(dataEngine, false);
      destroyLevelTask();
      scriptObject.deleteProperty("level");
      dataEngine->exitLevel();
      MouseCursor::get()->updatePointerType();
      setProperty("saveLock", false);
      if (!silent)
        emit levelChanged();
      exitingLevel = false;
    });
  }
  else
    qDebug() << "Game::exitLevel called, but level is null";
}

void Game::changeZone(TileZone* tileZone)
{
  QString targetZone = tileZone->getTargetZone();

  if (tileZone->getTarget() != "")
  {
    if (targetZone.length() == 0 && currentLevel)
      targetZone = currentLevel->getName();
    switchToLevel(tileZone->getTarget(), targetZone);
  }
  else if (targetZone.length() > 0 && currentLevel)
  {
    playerParty->extractFromLevel(currentLevel);
    currentLevel->insertPartyIntoZone(playerParty, targetZone);
  }
  else
    exitLevel();
}

bool Game::canSave() const
{
  return currentLevel ? currentLevel->canSave() : true;
}

void Game::save()
{
  QJsonObject partyData, timeData, uniqueCharactersData, variables;

  StorableObject::save(variables);
  taskManager->save(variables);
  timeManager->save(timeData);
  playerParty->save(partyData);
  if (isGameEditor && currentLevel)
  {
    // In GameEditor, the level is not "exited", so we need
    // to extract unique characters back in their storage,
    // and repop them in the level
    uniqueCharacterStorage->saveUniqueCharactersFromLevel(currentLevel);
    uniqueCharacterStorage->save(uniqueCharactersData);
    currentLevel->save(dataEngine, true);
    uniqueCharacterStorage->loadUniqueCharactersToLevel(currentLevel);
  }
  else
  {
    uniqueCharacterStorage->save(uniqueCharactersData);
    if (currentLevel)
    {
      currentLevel->save(dataEngine, true);
      currentLevel->saveCombatState(variables);
    }
  }
  dataEngine->setTimeData(timeData);
  dataEngine->setQuests(quests->save());
  dataEngine->setWorldmap(worldmap->save());
  dataEngine->setPlayerParty(partyData);
  dataEngine->setUniqueCharacterStorage(uniqueCharactersData);
  variables["logStatistics"] = messageLog->saveStatistics();
  if (!isGameEditor)
    variables["tutorials"] = tutorials->save();
  dataEngine->setVariables(variables);
}

void Game::setFactionAsEnemy(const QString& a, const QString& b, bool set)
{
  diplomacy->setAsEnemy(set, a, b);
}

void Game::onDiplomacyUpdate(const QStringList& factions, bool enemy)
{
  if (script->hasMethod("diplomacyUpdate"))
  {
    QJSValue array = scriptEngine.newArray();

    for (const auto& faction : factions)
      array.property("push").callWithInstance(array, QJSValueList() << faction);
    script->call("diplomacyUpdate", QJSValueList() << array << enemy);
  }
}

QString Game::getDialogAmbiance(DynamicObject* npc)
{
  if (currentLevel)
    return currentLevel->getDialogAmbianceFor(npc);
  return "wasteland";
}

QJSValue Game::callScriptMethod(const QString& name, const QJSValueList& args)
{
  return script && script->hasMethod(name) ? script->call(name, args) : QJSValue();
}

void Game::appendToConsole(const QString& message)
{
  messageLog->addText(message);
}

void Game::log(const QJSValue& options)
{
  messageLog->add(options, player);
}

void Game::advanceTime(unsigned int minutes)
{
  timeManager->addElapsedMinutes(static_cast<int>(minutes));
  if (currentLevel)
    currentLevel->advanceTime(minutes);
  else
  {
    qint64 delta = minutes * 60 * 1000;

    for (Character* character : playerParty->getCharacters())
      character->updateTasks(delta);
    taskManager->update(delta);
    if (script)
      script->call("outdoorsTick", QJSValueList() << minutes);
  }
}

void Game::asyncAdvanceTime(unsigned int minutes)
{
  timePasser.advanceTime(minutes);
}

void Game::asyncAdvanceTime(unsigned int minutes, QJSValue callback)
{
  timePasser.advanceTime(minutes, callback);
}

void Game::asyncAdvanceToHour(unsigned int hour, unsigned int minutes, QJSValue callback)
{
  DateTime time = timeManager->getDateTime();
  DateTime targetTimeOfDay = DateTime(DateTime::Hours(hour) + DateTime::Minutes(minutes));
  DateTime target = time.GetStartOfDay() + targetTimeOfDay;

  if (target < time)
    target = target + DateTime::Days(1);
  asyncAdvanceTime((target.GetTimestamp() - time.GetTimestamp()) / 60, callback);
}

void Game::deleteNpcGroup(CharacterParty* party) const
{
  if (party) [[likely]]
  {
    for (Character* character : party->getCharacters())
    {
      if (uniqueCharacterStorage->holds(character))
        character->setParent(uniqueCharacterStorage);
    }
    party->deleteLater();
  }
}

Character* Game::getCharacter(const QString& characterSheet) const
{
  Character* match = nullptr;
  auto condition = [characterSheet](const Character& character) { return character.getCharacterSheet() == characterSheet; };

  if (currentLevel)
    match = currentLevel->findCharacter(condition);
  if (!match && playerParty)
    match = playerParty->find(condition);
  return match ? match : uniqueCharacterStorage->getCharacter(characterSheet);
}

void Game::openPrompt(const QString& message, QJSValue options)
{
  if (promptDialog)
    promptDialog->deleteLater();
  promptDialog = new PromptDialog(message, options, this);
  emit promptRequired(message);
}
