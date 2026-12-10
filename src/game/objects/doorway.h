#ifndef  DOORWAY_H
# define DOORWAY_H

# include "../dynamicobject.h"

class LevelGrid;

class Doorway : public DynamicObject
{
  Q_OBJECT

  Q_PROPERTY(bool    opened        MEMBER opened NOTIFY openedChanged)
  Q_PROPERTY(bool    locked        MEMBER locked NOTIFY lockedChanged)
  Q_PROPERTY(bool    destroyed     MEMBER destroyed NOTIFY destroyedChanged)
  Q_PROPERTY(QString keyName       MEMBER keyName NOTIFY keyNameChanged)
  Q_PROPERTY(int     lockpickLevel MEMBER lockpickLevel NOTIFY lockpickLevelChanged)
  Q_PROPERTY(QString openSound   MEMBER openSound   NOTIFY soundChanged)
  Q_PROPERTY(QString closeSound  MEMBER closeSound  NOTIFY soundChanged);
  Q_PROPERTY(QString lockedSound MEMBER lockedSound NOTIFY soundChanged);
public:
  static constexpr int OpeningApCost = 2;

  Doorway(QObject* parent = nullptr);

  void save(QJsonObject&) const override;
  void load(const QJsonObject&) override;

  QVector<Point> getInteractionPositions() const;
  int getInteractionDistance() const override { return 0; }
  QStringList getAvailableInteractions() const override;
  Q_INVOKABLE bool bustOpen(int damage);
  bool isBlockingPath() const override { return false; }
  bool triggerInteraction(Character* character, const QString& interactionType) override;
  int getCoverValue() const override;
  int getZIndex() const override { return 2; }
  Q_INVOKABLE bool onGoThrough(Character*);
  Q_INVOKABLE bool canGoThrough(Character*) const;

  Q_INVOKABLE bool onUse(Character* character);

signals:
  void destroyedChanged();
  void openedChanged();
  void lockedChanged();
  void keyNameChanged();
  void lockpickLevelChanged();
  void soundChanged();

public slots:
  void updateTileConnections();
  void removeTileConnections();
private slots:
  void updateAccessPath();
  void updateAnimation();
  void updateEdgeCover();
  void clearEdgeCover();

private:
  bool tryToOpen(Character&);
  void toggle();
  void setCoverOnCase(LevelGrid*, QPoint, bool horizontal);

  bool      destroyed = false;
  bool      opened = false;
  bool      locked = false;
  QString   keyName;
  int       lockpickLevel;
  QString   openSound, closeSound, lockedSound;
  QVector<void*> tileConnections;
  QPoint         edgeCase;
  unsigned char  edgeFloor = 0;
  bool           edgeHorizontal = false;
  bool           hasEdgeCover = false;
};

#endif // DOORWAY_H
