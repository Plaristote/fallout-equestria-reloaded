import QtQuick 2.15
import QtQuick.Controls 2.15
import "../../ui/style" as UiStyle
import "../../ui"

Rectangle {
  id: caseRectangle
  property int indexX
  property int indexY
  property QtObject controller

  property real nearbyShade: 0.6
  property bool nearVisited: false
  property bool visited: false

  height: controller?.caseSize?.height
  width:  controller?.caseSize?.width
  border.width: 1
  border.color: "green"
  color: visited ? "transparent" : Qt.rgba(0, 0, 0, nearVisited ? nearbyShade : 1)

  function isVisited(x, y) {
    const count = controller.caseCount;

    return x >= 0 && y >= 0 && x < count.width && y < count.height
        && controller.isVisible(x, y);
  }

  function hasVisitedNeighbour() {
    for (let y = indexY - 1 ; y <= indexY + 1 ; ++y) {
      for (let x = indexX - 1 ; x <= indexX + 1 ; ++x) {
        if ((x !== indexX || y !== indexY) && isVisited(x, y))
          return true;
      }
    }
    return false;
  }

  function refresh() {
    visited = controller !== null && isVisited(indexX, indexY);
    nearVisited = controller !== null && !visited && hasVisitedNeighbour();
  }

  onControllerChanged: refresh()
  Component.onCompleted: refresh()

  Connections {
    target: controller
    function onCaseRevealed(caseX, caseY) {
      if (Math.abs(caseX - indexX) <= 1 && Math.abs(caseY - indexY) <= 1)
        caseRectangle.refresh();
    }
  }
}
