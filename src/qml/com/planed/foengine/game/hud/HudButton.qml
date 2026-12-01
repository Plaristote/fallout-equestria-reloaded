import QtQuick 2.15
import QtQuick.Controls 2.15
import "../../ui/style" as UiStyle

// A HUD button with a readable label and its keyboard shortcut in the corner
UiStyle.TinyButton {
  id: button
  property string shortcutText
  property string toolTipText

  implicitWidth: 80
  implicitHeight: 31
  padding: 0
  font.pixelSize: 12

  ToolTip.visible: toolTipText.length > 0 && hovered
  ToolTip.delay: 400
  ToolTip.text: toolTipText

  contentItem: Item {
    Text {
      anchors.centerIn: parent
      text: button.text
      font: button.font
      color: "white"
      style: Text.Outline
      styleColor: "black"
      horizontalAlignment: Text.AlignHCenter
      fontSizeMode: Text.HorizontalFit
      minimumPixelSize: 8
    }

    Text {
      anchors { top: parent.top; right: parent.right; topMargin: 1; rightMargin: 4 }
      text: button.shortcutText
      font.pixelSize: 9
      font.bold: true
      color: "#f4d9a6"
      style: Text.Outline
      styleColor: "black"
    }
  }
}
