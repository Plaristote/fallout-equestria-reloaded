import QtQuick 2.15

ListModel {
  id: model
  property QtObject levelController
  property int revision: 0

  onLevelControllerChanged: sync()
  Component.onCompleted: sync()

  function indexInList(list, entry, from) {
    for (let i = from ; i < list.length ; ++i) {
      if (list[i] === entry)
        return i;
    }
    return -1;
  }

  function removeDisappearedCombattantsFrom(list) {
    for (let i = model.count - 1 ; i >= 0 ; --i) {
      if (indexInList(list, model.get(i).entry, 0) < 0)
        model.remove(i);
    }
  }

  function findNextCombattantFrom(list, at) {
    for (let i = at ; i < model.count ; ++i) {
      if (model.get(i).entry === list[at])
        return i;
    }
    return -1;
  }

  function sync() {
    const list = levelController ? levelController.combattants : [];

    removeDisappearedCombattantsFrom(list);
    for (let i = 0 ; i < list.length ; ++i) {
      const current = findNextCombattantFrom(list, i);

      if (current < 0)
        model.insert(i, { entry: list[i] });
      else if (current !== i)
        model.move(current, i, 1);
    }
    revision++;
  }
}
