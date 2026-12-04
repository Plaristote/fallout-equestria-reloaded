pragma ComponentBehavior: Bound
import QtQuick 2.12
import "../../ui/style" as UiStyle
import "../../ui"

UiStyle.UnderlayView {
  id: root
  sourceComponent: inventoryView
  itemCentered: false
  property real inventoryHeight: inventoryView.height
  property real reservedWidth: 0

  onActivatedChanged: if (activated) gameManager.currentGame.tutorials.trigger("inventory")

  Loader {
    id: dropArea
    anchors.fill: parent
    z: 1
  }

  Timer {
    id: dropAreaReset
    interval: 5
    running: true
    onTriggered: dropArea.sourceComponent = dropAreaImpl
  }

  Component {
    id: dropAreaImpl
    DropArea {
      keys: ["InventoryItem"]
      function receiveInventoryItem(inventoryItem) {
        gameManager.currentGame.player.inventory.dropItem(inventoryItem);
        if (typeof soundManager != "undefined")
          soundManager.play("put-down");
        dropAreaReset.running = true;
        dropArea.sourceComponent = null;
      }
      Rectangle {
        anchors.fill: parent
        color: parent.containsDrag ? "red" : "transparent"
        opacity: 0.3
      }
    }
  }

  Component {
    id: inventoryView
    CharacterInventory {
      character: gameManager.currentGame.player
      anchors {
        top: parent.top
        topMargin: 50
        left: parent.left
        leftMargin: Math.max(root.width / 8, root.reservedWidth + 10)
      }
      width: Math.min(root.width * 3/4, root.width - anchors.leftMargin - 10)
      height: root.height - 200
      onClosed: root.toggle()
      onHeightChanged: root.inventoryHeight = height;
      dragZone: root
    }
  }
}
