import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "../ui/style" as UiStyle
import "../ui"
import "./hud"

Pane {
  id: levelHud
  property QtObject gameController
  property QtObject levelController
  property var dragZone

  height: 135
  width: Math.min(parent.width, 1070)
  background: UiStyle.PlayPanel {
    leftWidth: terminalPane.width + 45
    rightWidth: rightMenu.width + 174
  }

  signal openMenu()
  signal openInventory()
  signal openSkilldex()
  signal openSpellbook()
  signal openCharacterSheet()
  signal openPipboy()

  RowLayout {
    anchors { bottom: parent.top; bottomMargin: 10 }

    UiStyle.WarningRectangle {
      visible: levelController.player.statistics.hasLeveledUp
      label: i18n.t("cmap.level-up")
    }

    UiStyle.WarningRectangle {
      visible: levelController.player.sneaking
      label: i18n.t("cmap.sneak")
      Loader {
        anchors.rightMargin: 10
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        sourceComponent: levelController.playerDetectedCount > 0 ? detectedCountComponent : null
      }
      Component {
        id: detectedCountComponent
        RowLayout {
          UiStyle.Icon {
            name: "see"
            Layout.preferredHeight: 20
            Layout.preferredWidth: 20
          }
          Text {
            text: `x${levelController.playerDetectedCount}`
            color: "white"
            font.family: application.consoleFontName
            font.pointSize: application.consoleFont.tinySize
          }
        }
      }
    }

    Repeater {
      model: levelController.player.statistics.buffs
      delegate: UiStyle.WarningRectangle {
        readonly property QtObject buff: levelController.player.getBuff(levelController.player.statistics.buffs[index])
        label: i18n.t(`cmap.buffs.${buff.name}`)
        visible: buff.hudVisible
      }
    }
  }

  HudConsole {
    id: terminalPane
    property bool expanded: terminalHoverArea.containsMouse
    gameController: levelHud.gameController
    anchors.left: parent.left
    anchors.bottom: parent.bottom
    anchors.margins: -4
    width: 300
    height: terminalPane.expanded ? parent.height * 3 : parent.height
    MouseArea {
      id: terminalHoverArea
      hoverEnabled: true
      anchors.fill: parent
      propagateComposedEvents: true
      onClicked:      mouse.accepted = false
      onPressed:      mouse.accepted = false
      onPressAndHold: mouse.accepted = false
      onReleased:     mouse.accepted = false
    }
    Behavior on height {
      NumberAnimation { duration: 277 }
    }
  }

  HudActionPoints {
    id: actionPointPane
    maxActionPoints: levelController.player.statistics.actionPoints
    actionPoints: levelController.player.actionPoints
    anchors.left: terminalPane.right
    anchors.right: combatControls.left
    anchors.top: parent.top
    anchors.topMargin: 10
  }

  HudItemSlots {
    id: itemSlotsPane
    inventory: levelController.player.inventory
    anchors.left: terminalPane.right
    anchors.leftMargin: 5
    anchors.right: combatControls.left
    anchors.rightMargin: 8
    anchors.top: actionPointPane.bottom
    anchors.topMargin: 5
    anchors.bottom: parent.bottom
    anchors.bottomMargin: 1
    activeItem: levelController.activeItem
    dragZone: levelHud.dragZone
    onItemActivated: levelController.setActiveItem(activatedSlot)
  }

  CombatPreview {
    levelController: root.levelController
    maximumWidth: actionPointPane.width - 2 * anchors.horizontalCenterOffset
    anchors {
      bottom: actionPointPane.top
      bottomMargin: 10
      horizontalCenter: actionPointPane.horizontalCenter
      horizontalCenterOffset: 30
    }
  }

  HudCombatControls {
    id: combatControls
    anchors {
      bottom: parent.bottom
      right: countersDisplay.left
      top: parent.top
      rightMargin: 10
      topMargin: 20
    }
    width: 100
  }

  Column {
    id: countersDisplay
    anchors.right: rightMenu.left
    anchors.rightMargin: 10
    anchors.bottom: parent.bottom
    anchors.bottomMargin: -5

    UiStyle.ColumnLabel {
      anchors.horizontalCenter: parent.horizontalCenter
      icon: "hp"
      text: i18n.t("hud.HP")
      size: 16
    }

    HudCounter {
      source: levelController.player.statistics.hitPoints
    }

    UiStyle.ColumnLabel {
      anchors.horizontalCenter: parent.horizontalCenter
      icon: "ac"
      text: i18n.t("hud.AC")
      size: 16
    }

    HudCounter {
      source: levelController.player.statistics.armorClass
    }
  }

  HudMenu {
    id: rightMenu
    anchors {
      right: parent.right
      bottom: parent.bottom
      top: parent.top
      rightMargin: 5
      topMargin: 3
      bottomMargin: 3
    }
    onOpenInventory: levelHud.openInventory()
    onOpenSkilldex: levelHud.openSkilldex()
    onOpenCharacterSheet: levelHud.openCharacterSheet()
    onOpenSpellbook: levelHud.openSpellbook()
    onOpenPipboy: levelHud.openPipboy()
    onOpenMenu: levelHud.openMenu()
  }
}
