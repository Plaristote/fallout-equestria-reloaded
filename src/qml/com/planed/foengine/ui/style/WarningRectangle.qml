import QtQuick 2.15
import QtQuick.Controls 2.15

Rectangle {
  id: chip
  property string label
  property string description
  property color accent: "yellow"
  property bool pulsing: false
  property bool clickable: false

  signal clicked()

  color: chip.accent
  height: 32
  width: 232

  Image {
    source: "qrc:/assets/ui/hud.png"
    sourceClipRect: Qt.rect(204, 0, 232, 32)
    anchors.fill: parent

    Text {
      anchors.centerIn: parent
      text: label
      elide: Text.ElideRight
      color: chip.accent
      font.family: application.consoleFontName
      font.pointSize: application.consoleFont.tinySize
      font.capitalization: Font.Capitalize
      font.bold: true
    }
  }

  SequentialAnimation on opacity {
    running: chip.pulsing
    loops: Animation.Infinite
    NumberAnimation { to: 0.55; duration: 700 }
    NumberAnimation { to: 1;    duration: 700 }
  }

  MouseArea {
    id: chipArea
    anchors.fill: parent
    hoverEnabled: true
    cursorShape: chip.clickable ? Qt.PointingHandCursor : Qt.ArrowCursor
    onClicked: if (chip.clickable) chip.clicked()
  }

  ToolTip {
    visible: chipArea.containsMouse && chip.description.length > 0
    delay: 400
    text: chip.description
  }
}
