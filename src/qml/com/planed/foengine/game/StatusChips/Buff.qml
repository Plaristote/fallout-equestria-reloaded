import QtQuick 2.15
import ".."

StatusChip {
  id: chip
  property QtObject buff
  property string descriptionKey: `cmap.descriptions.buffs.${buff.name}`
  property string translatedDescription: i18n.t(descriptionKey)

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
}
