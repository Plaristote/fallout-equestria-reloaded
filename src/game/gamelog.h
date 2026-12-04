#ifndef  GAMELOG_H
# define GAMELOG_H

# include <QAbstractListModel>
# include <QJsonObject>
# include <QJsonArray>
# include <QJSValue>
# include <QVariantMap>

class DynamicObject;

class GameLog : public QAbstractListModel
{
  Q_OBJECT

  Q_PROPERTY(int         count          READ getCount      NOTIFY countChanged)
  Q_PROPERTY(QVariantMap statistics     READ getStatistics NOTIFY statisticsChanged)
  Q_PROPERTY(QString     highlightColor MEMBER highlightColor CONSTANT)

  static const int maximumSize = 500;
public:
  enum Roles
  {
    MessageRole = Qt::UserRole + 1,
    CategoryRole,
    OutcomeRole,
    EffectRole,
    ActorIsPlayerRole,
    TargetIsPlayerRole,
    IsSeparatorRole,
    TextColorRole,
    SymbolRole,
    IconSourceRole,
    TintIconRole
  };

  explicit GameLog(QObject* parent = nullptr);

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  void add(const QJSValue& options, const DynamicObject* player);
  void addText(const QString& text);

  void startCombatTurn(int round, const QString& characterName);
  void endCombat();

  int getCount() const { return entries.size(); }
  QVariantMap getStatistics() const { return statistics.toVariantMap(); }
  void loadStatistics(const QJsonObject&);
  QJsonObject saveStatistics() const { return statistics; }

public slots:
  void retranslate();

signals:
  void countChanged();
  void statisticsChanged();

private:
  struct Participant
  {
    QString name;
    QString faction;
    bool isPlayer = false;
  };

  struct Entry
  {
    QString category, outcome, effect;
    QString key, text, suffix;
    QString itemKey;
    QVariantMap params;
    Participant actor, target;
    QString itemName;
    QString origin; // party, hostile, neutral or null
    int amount = 0;
    bool hasAmount = false;
    QString color, icon;
  };

  static Participant toParticipant(const QJSValue&, const DynamicObject* player);
  static QString originOf(const QJSValue&, const DynamicObject* player);
  static QString toString(const QJSValue& options, const QString& name);
  static QString render(const Entry&);
  static QString automaticSentence(const Entry&, const QVariantMap& variables);
  void append(const Entry&);
  void insert(const Entry&);
  static Entry separator(const QString& type);
  void loadStyle();
  QJsonObject styleFor(const Entry&) const;
  void updateStatistics(const Entry&);
  void increase(const QString& name, int amount);

  QList<Entry> entries;
  QJsonObject statistics;
  QJsonObject defaultStyle;
  QJsonArray styleRules;
  QString highlightColor = "white";
  QString separatorMode = "round";
  std::optional<Entry> pendingSeparator;
  int currentRound = 0;
  bool hasSeparators = false;
};

#endif // GAMELOG_H
