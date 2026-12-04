#ifndef TUTORIALMANAGER_H
#define TUTORIALMANAGER_H

#include <QObject>
#include <QJsonObject>
#include <QSet>
#include <QList>

class TutorialManager : public QObject
{
  Q_OBJECT

  Q_PROPERTY(bool    enabled   READ isEnabled    NOTIFY changed)
  Q_PROPERTY(bool    visible   READ isVisible    NOTIFY changed)
  Q_PROPERTY(bool    reduced   READ isReduced    NOTIFY changed)
  Q_PROPERTY(QString topic     READ getTopic     NOTIFY changed)
  Q_PROPERTY(int     page      READ getPage      WRITE setPage NOTIFY changed)
  Q_PROPERTY(int     pageCount READ getPageCount NOTIFY changed)
  Q_PROPERTY(QString title     READ getTitle     NOTIFY changed)
  Q_PROPERTY(QString html      READ getHtml      NOTIFY changed)
public:
  explicit TutorialManager(QObject* parent = nullptr);

  static bool isEnabled();
  static void setEnabled(bool);

  Q_INVOKABLE bool trigger(const QString& topic);
  Q_INVOKABLE bool show(const QString& topic);
  Q_INVOKABLE void close();
  Q_INVOKABLE void reduce();
  Q_INVOKABLE void restore();
  Q_INVOKABLE void reset();
  Q_INVOKABLE bool hasTopic(const QString& topic) const;
  Q_INVOKABLE bool isSeen(const QString& topic) const { return seen.contains(topic); }

  void             onLevelLeft();
  void             onEnabledChanged();

  void             load(const QJsonObject&);
  QJsonObject      save() const;

  bool             isVisible() const { return isEnabled() && !stack.isEmpty() && !stack.last().reduced; }
  bool             isReduced() const { return isEnabled() && !stack.isEmpty() && stack.last().reduced; }
  QString          getTopic() const { return stack.isEmpty() ? QString() : stack.last().topic; }
  int              getPage() const { return stack.isEmpty() ? 0 : stack.last().page; }
  int              getPageCount() const { return pages.size(); }
  const QString&   getTitle() const { return title; }
  const QString&   getHtml() const { return html; }
  void             setPage(int);

signals:
  void changed();

private:
  struct Entry
  {
    QString topic;
    int     page;
    bool    reduced;
  };

  void open(const QString& topic);
  void removeFromStack(const QString& topic);
  void loadCurrentPage();

  QList<Entry>  stack; // FILO
  QSet<QString> seen;
  QStringList   pages;
  QString       title, html;
};

#endif // TUTORIALMANAGER_H
