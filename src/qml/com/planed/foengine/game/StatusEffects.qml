import QtQuick 2.15
import QtQuick.Controls 2.15
import "./StatusChips" as StatusChips

Flow {
  id: root
  property QtObject levelController
  signal openCharacterSheet()
  flow: Flow.TopToBottom
  spacing: 4
  property alias levelHeat: heatChip.levelHeat

  StatusChips.Heat {
    id: heatChip
  }

  StatusChip {
    visible: root.levelController.player.statistics.hasLeveledUp
    label: i18n.t("cmap.level-up")
    accent: "#ffd34d"
    pulsing: visible
    clickable: true
    onClicked: root.openCharacterSheet()
  }

  StatusChip {
    visible: root.levelController.player.sneaking
    label: i18n.t("cmap.sneak")
    accent: "#7fd0ff"
    detectedCount: root.levelController.playerDetectedCount
  }

  Repeater {
    model: root.levelController.player.statistics.buffs
    delegate: StatusChips.Buff {
      required property int index
      buff: root.levelController.player.getBuff(root.levelController.player.statistics.buffs[index])
    }
  }
}
