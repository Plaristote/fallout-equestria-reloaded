import QtQuick 2.15
import QtQuick.Controls 2.15

Flow {
  id: root
  property QtObject levelController
  signal openCharacterSheet()
  flow: Flow.TopToBottom
  spacing: 4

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
    delegate: StatusChip {
      id: chip
      required property int index
      readonly property QtObject buff: root.levelController.player.getBuff(root.levelController.player.statistics.buffs[index])
      readonly property string descriptionKey: `cmap.descriptions.buffs.${buff.name}`
      readonly property string translatedDescription: i18n.t(descriptionKey)

      label: i18n.t(`cmap.buffs.${buff.name}`)
      description: translatedDescription === descriptionKey ? "" : translatedDescription
      chargeCount: buff?.script?.charges || 0

      function updateChargeCount() {
        chip.chargeCount = buff.getVariable("charges");
      }

      Connections {
        target: chip.buff
        function onVariableChanged(name, value) { updateChargeCount(); }
      }
    } // END StatusChip
  }
}
