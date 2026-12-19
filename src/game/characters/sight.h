#ifndef  CHARACTERSIGHT_H
# define CHARACTERSIGHT_H

# include "inventory.h"

class FieldOfView;

class CharacterSight : public CharacterInventory
{
  Q_OBJECT
  typedef CharacterInventory ParentType;

  Q_PROPERTY(FieldOfView* fieldOfView MEMBER fieldOfView)
public:
  explicit CharacterSight(QObject *parent = nullptr);
  virtual ~CharacterSight();

  Q_INVOKABLE bool  hasLineOfSight(const DynamicObject*) const;
  Q_INVOKABLE bool  hasLineOfSight(int x, int y) const { return hasLineOfSight({x, y, floor}); }
  bool              hasLineOfSight(Point target) const;

  static bool       hasSightFrom(const DynamicObject*, Point position);
  static bool       hasSightFrom(Point target, Point position);
  FieldOfView*      getFieldOfView() const { return fieldOfView; }

private slots:
  void refreshFieldOfView();
  void onRefreshed();
  void onCharacterDetected(Character*);

protected:
  void updateFieldOfView(double duration);
  bool hasLivingEnemiesInSight() const;

private:
  FieldOfView* fieldOfView;
};

#endif // CHARACTERSIGHT_H
