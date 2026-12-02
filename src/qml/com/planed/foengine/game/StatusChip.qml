import QtQuick 2.15
import QtQuick.Controls 2.15
import "../ui/style" as UiStyle

UiStyle.WarningRectangle {
  id: chip
  property int detectedCount: 0
  property int chargeCount: 0
  readonly property int count: detectedCount > 0 ? detectedCount : chargeCount

  Row {
    id: countLabel
    visible: chip.count > 0
    anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
    spacing: 2
    UiStyle.Icon {
      name: "see"
      visible: chip.detectedCount > 0
      width: 14; height: 14
      anchors.verticalCenter: parent.verticalCenter
    }
    Text {
      text: `x${chip.count}`
      color: "white"
      font.family: application.consoleFontName
      font.pointSize: application.consoleFont.tinySize
    }
  }
}
