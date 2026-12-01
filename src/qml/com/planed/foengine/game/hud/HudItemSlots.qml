import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Effects
import "../../ui/style" as UiStyle
import "../../ui"

Item {
  property QtObject inventory
  property QtObject activeItem
  property int focusedItem: 0
  property var dragZone
  id: itemSlotsPane

  Component.onCompleted: refreshUsableSlots(itemSlotsRepeater)

  signal itemActivated(string activatedSlot)

  Connections {
    target: inventory
    function onEquippedItemsChanged() {
      refreshUsableSlots(itemSlotsRepeater);
    }
  }

  function refreshUsableSlots(target) {
    const slotNames   = inventory.slotNames;
    const usableSlots = [];

    for (var i = 0 ; i < slotNames.length ; ++i) {
      if (slotNames[i].startsWith("use-"))
        usableSlots.push(slotNames[i]);
    }
    target.model = [];
    target.model = usableSlots;
  }

  Row {
    anchors.top: parent.top
    anchors.bottom: parent.bottom

    Repeater {
      id: itemSlotsRepeater
      model: itemSlotsPane.inventory.slotNames
      delegate: BorderImage {
        id: itemSlotRoot
        property string slotName: itemSlotsRepeater.model[index]
        property QtObject slotItem: itemSlotsPane.inventory.getEquippedItem(slotName)
        property bool activated: activeItem === slotItem

        anchors { top: parent.top; bottom: parent.bottom }
        width: itemSlotsPane.width / 2
        source: "qrc:/assets/ui/itemSlot.png"
        border { left: 4; bottom: 4; right: 4; top: 4 }
        clip: true
        layer.enabled: true
        layer.effect: MultiEffect {
          brightness: {
            if (itemSlotRoot.activated && slotHover.hovered)
              return 0.4;
            if (itemSlotRoot.activated || slotHover.hovered)
              return 0.2;
            return -0.2;
          }
        }

        DropArea {
          anchors.fill: parent
          function receiveInventoryItem(inventoryItem) {
            if (inventory.canEquipItem(inventoryItem, slotName) && inventoryItem !== slotItem)
              inventory.equipItem(inventoryItem, slotName);
          }
        }

        HoverHandler { id: slotHover }

        function nextUseMode() {
          if (slotItem)
            slotItem.swapUseMode();
        }

        MouseArea {
          id: mouseArea
          property int wheelDelta: 0
          anchors.fill: parent
          hoverEnabled: true
          acceptedButtons: Qt.LeftButton | Qt.RightButton
          cursorShape: Qt.PointingHandCursor
          onClicked: {
            switch (mouse.button) {
            case Qt.LeftButton:
              itemActivated(slotName);
              break;
            case Qt.RightButton:
              itemSlotRoot.nextUseMode();
              break ;
            }
          }
          onPressAndHold: itemSlotRoot.nextUseMode()
          onWheel: function(wheel) {
            wheelDelta += wheel.angleDelta.y;
            if (Math.abs(wheelDelta) >= 120) {
              if (wheelDelta > 0)
                useModeList.selectPrevious();
              else
                useModeList.selectNext();
              wheelDelta = 0;
            }
          }
        }

        Item {
          anchors.centerIn: parent
          anchors.horizontalCenterOffset: useModeList.modes.length > 0 ? 20 : 0
          width: itemIcon.width
          height: itemIcon.height
          DraggableItemIcon {
            id: itemIcon
            model: slotItem
            visible: slotItem && slotItem.icon !== "any.png"
            dragZone: itemSlotsPane.dragZone
            longPressEnabled: true
            onClicked: mouseArea.clicked(mouse)
            onLongPressed: itemSlotRoot.nextUseMode()
          }
        }

        Loader {
          anchors { top: parent.top; right: parent.right; bottom: parent.bottom }
          anchors.margins: 5
          sourceComponent: slotItem && slotItem.maxAmmo > 0 ? ammoDisplay : null
          width: 10
        }

        Component {
          id: ammoDisplay
          Rectangle {
            color: "black"
            Rectangle {
              color: "white"
              anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
              height: parent.height * (slotItem.ammo / slotItem.maxAmmo);
            }
          }
        }

        Text {
          anchors.top: parent.top
          anchors.left: parent.left
          anchors.margins: 5
          font.family: application.titleFontName
          font.pixelSize: 14
          color: "yellow"
          style: Text.Outline
          styleColor: "black"
          text: slotItem ? i18n.t("items." + slotItem.itemType) : ""
        }

        Text {
          anchors.bottom: parent.bottom
          anchors.right: parent.right
          anchors.margins: 5
          font.family: application.titleFontName
          font.pixelSize: 14
          color: "yellow"
          style: Text.Outline
          styleColor: "black"
          text: slotItem && slotItem.useMode ? slotItem.getActionPointCost() + " " + i18n.t("AP") : ""
        }

        HudUseModeList {
          id: useModeList
          anchors.bottom: parent.bottom
          anchors.left: parent.left
          anchors.margins: 4
          rowHeight: Math.min(17, Math.floor((itemSlotRoot.height - 28) / 3))
          item: itemSlotRoot.slotItem
        }

        Shortcut {
          sequence: (index + 1).toString()
          onActivated: itemActivated(slotName)
        }
      } // END Button
    } // END Repeater
  } // END Row
}
