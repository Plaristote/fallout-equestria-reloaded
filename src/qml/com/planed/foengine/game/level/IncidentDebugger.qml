import QtQuick 2.15

Rectangle {
  id: incidentDebug
  required property QtObject levelController
  readonly property var snapshot: null
  readonly property bool polling: levelController.debugMode

  visible: polling && snapshot !== null
  width: 340
  height: debugText.height + 16
  color: Qt.rgba(0, 0, 0, 0.7)
  border.color: "gray"
  z: 90

  function describe(incident) {
    return `#${incident.id} ${incident.type} [${incident.faction || "-"}] ${incident.victim ? incident.victim + " " : ""}`
         + `t=${incident.ticks} looking=${incident.investigators}`;
  }

  function format() {
    const lines = [];

    if (!snapshot)
      return "";
    lines.push("HEAT");
    for (const faction in snapshot.heat)
      lines.push(`  ${faction}: ${snapshot.heat[faction].value} (${snapshot.heat[faction].tier})`);
    lines.push("PENDING");
    snapshot.pending.forEach(incident => lines.push("  " + describe(incident)));
    lines.push("UNSEEN MURDERS (waiting for a body)");
    snapshot.hidden.forEach(incident => lines.push("  " + describe(incident)));
    lines.push("INVESTIGATING: " + snapshot.investigating.join(", "));
    lines.push("NOBODY NOTICED (last ones, with the reason)");
    snapshot.voided.forEach(incident => lines.push(`  #${incident.id} ${incident.type}: ${incident.why}`));
    return lines.join("\n");
  }

  function refresh() {
    const answer = gameManager.currentGame.consoleEval("game.script.getIncidentDebug()");

    if (answer && answer.startsWith("{"))
      snapshot = JSON.parse(answer);
    else {
      if (answer)
        console.log("IncidentDebugger:", answer);
      snapshot = null;
    }
  }

  Timer {
    interval: 1000
    repeat: true
    triggeredOnStart: true
    running: incidentDebug.polling
    onTriggered: incidentDebug.refresh()
  }

  Text {
    id: debugText
    x: 8; y: 8
    width: parent.width - 16
    wrapMode: Text.WordWrap
    font.family: application.consoleFont.name
    font.pointSize: application.consoleFont.tinySize
    color: "white"
    text: incidentDebug.format()
  }
}
