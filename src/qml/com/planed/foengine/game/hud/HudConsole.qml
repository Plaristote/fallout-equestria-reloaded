import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Effects
import "../../ui/style" as UiStyle

Pane {
  property QtObject gameController
  background: UiStyle.TerminalPane {}

  onHeightChanged: {
    terminalFlickable.contentY = terminalFlickable.contentHeight - terminalFlickable.height
  }

  Flickable {
    id: terminalFlickable
    anchors.fill: parent
    contentHeight: terminalContent.height
    clip: true

    ScrollBar.vertical: UiStyle.TerminalScrollbar { orientation: Qt.Vertical }

    Column {
      id: terminalContent
      width: parent.width - 10
      onHeightChanged: terminalFlickable.contentY = Math.max(0, terminalContent.height - terminalFlickable.height);

      Repeater {
        model: gameController.messageLog
        delegate: HudConsoleLine {
          width: terminalContent.width - 5
          latest: index + 1 === gameController.messageLog.count
          highlightColor: gameController.messageLog.highlightColor
          message: model.message
          textColor: model.textColor
          symbol: model.symbol
          iconSource: model.iconSource
          tintIcon: model.tintIcon
          isSeparator: model.isSeparator
        }
      }
    }
  }
}
