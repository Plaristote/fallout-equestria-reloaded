#include "tutorialmanager.h"
#include "globals.h"
#include "game.h"
#include "i18n.h"
#include <QFile>
#include <QDir>
#include <QJsonArray>
#include <QSettings>
#include <QRegularExpression>

static const char* enabledSetting = "tutorialsEnabled";
static const QString fallbackLocale = DEFAULT_LOCALE;

static QString topicPath(const QString& topic)
{
  return ASSETS_PATH + "tutorials/" + topic;
}

static QStringList pagesInDirectory(const QString& path)
{
  return QDir(path).entryList(QStringList() << "*.html", QDir::Files, QDir::Name);
}

static QStringList pagesForTopic(const QString& topic)
{
  QStringList results = pagesInDirectory(topicPath(topic) + '/' + fallbackLocale);

  if (results.isEmpty())
    results = pagesInDirectory(topicPath(topic) + '/' + I18n::get()->getCurrentLocale());
  return results;
}

// "01_movement.html" to "tutorial.topics.<topic>.movement"
static QString titleKey(const QString& topic, QString page)
{
  static const QRegularExpression decorations("^\\d+_|\\.html$");

  return "tutorial.topics." + topic + '.' + page.remove(decorations);
}

TutorialManager::TutorialManager(QObject* parent) : QObject(parent)
{
  connect(I18n::get(), &I18n::translationsChanged, this, &TutorialManager::loadCurrentPage);
}

bool TutorialManager::isEnabled()
{
  return QSettings().value(enabledSetting, true).toBool();
}

void TutorialManager::setEnabled(bool value)
{
  QSettings().setValue(enabledSetting, value);
}

void TutorialManager::onEnabledChanged()
{
  emit changed();
}

bool TutorialManager::hasTopic(const QString& topic) const
{
  return !topic.isEmpty() && !pagesForTopic(topic).isEmpty();
}

bool TutorialManager::trigger(const QString& topic)
{
  Game* game = Game::get();

  return game && !game->getIsGameEditor() && !isSeen(topic) && show(topic);
}

bool TutorialManager::show(const QString& topic)
{
  if (isEnabled() && hasTopic(topic))
  {
    open(topic);
    return true;
  }
  return false;
}

void TutorialManager::open(const QString& topic)
{
  int page = 0;

  for (const Entry& entry : std::as_const(stack))
  {
    if (entry.topic == topic)
      page = entry.page;
  }
  removeFromStack(topic);
  stack.append({topic, page, false});
  seen.insert(topic);
  loadCurrentPage();
  Game::get()->getSoundManager()->play("tutorial-show");
}

void TutorialManager::removeFromStack(const QString& topic)
{
  stack.removeIf([&topic](const Entry& entry) { return entry.topic == topic; });
}

void TutorialManager::close()
{
  if (!stack.isEmpty())
  {
    stack.removeLast();
    loadCurrentPage();
  }
}

void TutorialManager::reduce()
{
  if (!stack.isEmpty())
  {
    stack.last().reduced = true;
    emit changed();
  }
}

void TutorialManager::restore()
{
  if (!stack.isEmpty())
  {
    stack.last().reduced = false;
    emit changed();
  }
}

void TutorialManager::reset()
{
  seen.clear();
  stack.clear();
  loadCurrentPage();
}

void TutorialManager::onLevelLeft()
{
  if (!stack.isEmpty() && stack.last().reduced)
    stack.clear();
  else
    stack.removeIf([](const Entry& entry) { return entry.reduced; });
  loadCurrentPage();
}

void TutorialManager::setPage(int value)
{
  if (!stack.isEmpty() && value >= 0 && value < pages.size() && value != stack.last().page)
  {
    stack.last().page = value;
    loadCurrentPage();
  }
}

void TutorialManager::loadCurrentPage()
{
  pages.clear();
  title.clear();
  html.clear();
  if (!stack.isEmpty())
  {
    Entry& entry = stack.last();

    pages = pagesForTopic(entry.topic);
    if (!pages.isEmpty())
    {
      entry.page = qBound(0, entry.page, static_cast<int>(pages.size()) - 1);
      {
        const QString pageName = pages[entry.page];
        QString path = topicPath(entry.topic) + '/' + I18n::get()->getCurrentLocale() + '/' + pageName;

        if (!QFile::exists(path))
          path = topicPath(entry.topic) + '/' + fallbackLocale + '/' + pageName;
        {
          QFile file(path);

          if (file.open(QIODevice::ReadOnly))
            html = QString::fromUtf8(file.readAll());
          else
            qDebug() << "TutorialManager: could not open" << path;
          title = I18n::get()->t(titleKey(entry.topic, pageName));
        }
      }
    }
  }
  emit changed();
}

void TutorialManager::load(const QJsonObject& data)
{
  const QJsonArray seenData = data["seen"].toArray();
  const QJsonArray stackData = data["stack"].toArray();

  seen.clear();
  stack.clear();
  for (const QJsonValue& value : seenData)
    seen.insert(value.toString());
  for (const QJsonValue& value : stackData)
  {
    const QJsonObject entry = value.toObject();
    const QString     topic = entry["topic"].toString();

    if (hasTopic(topic))
      stack.append({topic, entry["page"].toInt(), entry["reduced"].toBool()});
  }
  loadCurrentPage();
}

QJsonObject TutorialManager::save() const
{
  QStringList seenTopics = seen.values();
  QJsonArray stackData;

  seenTopics.sort();
  for (const Entry& entry : stack)
    stackData << QJsonObject{{"topic", entry.topic}, {"page", entry.page}, {"reduced", entry.reduced}};
  return {{"seen", QJsonArray::fromStringList(seenTopics)}, {"stack", stackData}};
}
