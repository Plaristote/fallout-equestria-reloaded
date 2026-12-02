import QtQuick 2.15
import ".."

StatusChip {
  id: root
  // {faction, value, tier} while the faction of the current level (`get faction()` on the level script) is after
  // the player, null otherwise. Heat decays with time, so it is read again every second.
  property var levelHeat

  // Orange at 0, Red at 100
  function heatAccent(value) {
    const ratio = Math.max(0, Math.min(1, value / 100));
    const orange = { r: 1.0,   g: 0.604, b: 0.18 };
    const red    = { r: 0.878, g: 0.125, b: 0.125 };

    return Qt.rgba(orange.r + (red.r - orange.r) * ratio,
                   orange.g + (red.g - orange.g) * ratio,
                   orange.b + (red.b - orange.b) * ratio, 1);
  }

  function refreshHeat() {
    const json = gameManager.currentGame.consoleEval("game.script.getLevelHeat()");

    levelHeat = json ? JSON.parse(json) : null;
  }

  Timer {
    interval: 1234
    repeat: true
    running: true
    triggeredOnStart: true
    onTriggered: root.refreshHeat()
  }

  visible: root.levelHeat != null
  label: root.levelHeat ? i18n.t(`reputation.heat-${root.levelHeat.tier}`) : ""
  description: root.levelHeat ? `${i18n.t(`factions.${root.levelHeat.faction}.name`)}: ${root.levelHeat.value}` : ""
  accent: root.levelHeat ? root.heatAccent(root.levelHeat.value) : "#ff9a2e"
  pulsing: visible && (root.levelHeat.tier === "hunt" || root.levelHeat.tier === "war")
}
