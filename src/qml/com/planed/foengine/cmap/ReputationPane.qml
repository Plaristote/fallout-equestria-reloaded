import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "../ui/style" as UiStyle

Pane {
  property QtObject dataEngine: gameManager.currentGame.dataEngine
  property var factions: dataEngine.getFactionList()
  property string selectedProperty
  readonly property var heatColors: ({ "watch": "#e0c050", "report": "orange", "hunt": "#e05030", "war": "#c01010" })
  property var heatTiers: ({})

  signal selectProperty(string selectedName)

  function reputationCategory(value) {
    if (value >= 25 && value < 100)
      return "liked";
    if (value >= 100 && value < 150)
      return "liked+";
    if (value >= 150 && value < 200)
      return "liked++";
    if (value >= 200)
      return "max";
    if (value <= -25 && value > -100)
      return "disliked"
    if (value <= -100 && value > -150)
      return "disliked+";
    if (value <= -150 && value > -200)
      return "disliked++";
    if (value <= -200)
      return "min";
    return "neutral";
  }

  function refreshHeat() {
    const result = gameManager.currentGame.consoleEval("game.script.getHeatTiers()");

    heatTiers = result ? JSON.parse(result) : {};
  }

  function heatTier(faction) {
    return heatTiers[faction] ? heatTiers[faction] : "none";
  }

  Component.onCompleted: {
    refreshHeat();
  }

  background: UiStyle.TerminalPane {}

  GridLayout {
    columns: 3
    columnSpacing: 12
    rowSpacing: 3
    width: parent.width

    Repeater {
      model: factions.length * 3
      delegate: Text {
        property string faction: factions[Math.floor(index / 3)]
        property int column: index % 3
        property int reputation: dataEngine.getReputation(faction)
        property string category: reputationCategory(reputation)
        property string heatTierName: heatTier(faction)
        property string propertyName: `factions.${faction}`

        visible: dataEngine.hasReputation(faction)
        text: {
          if (column === 0)
            return i18n.t(`factions.${faction}.name`);
          if (column === 1)
            return dataEngine.hasReputation(faction) ? i18n.t(`reputation.${category}`) : "";
          return heatTierName !== "none" ? i18n.t(`reputation.heat-${heatTierName}`) : "";
        }
        font.family: application.consoleFont.name
        font.pointSize: application.consoleFont.tinySize
        color: column === 2 ? (heatColors[heatTierName] || "white") : (selectedProperty === propertyName ? "green" : "white")
        Layout.fillWidth: column === 0
        MouseArea {
          anchors.fill: parent
          onClicked: selectProperty(propertyName)
        }
      }
    }
  }
}
