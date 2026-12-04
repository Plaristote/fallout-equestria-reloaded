import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.12
import "../../ui/style" as UiStyle
import "../../ui"

Pane {
  id: root
  property QtObject controller // TutorialManager
  background: UiStyle.TerminalPane {}

  RowLayout {
    id: controls
    anchors.left: parent.left
    anchors.right: parent.right

    TerminalButton {
      Layout.fillWidth: true
      text: i18n.t("tutorial.previous")
      onClicked: root.controller.page--
      enabled: !!root.controller && root.controller.page > 0
    }
    TerminalButton {
      Layout.fillWidth: true
      text: i18n.t("tutorial.next")
      onClicked: root.controller.page++
      enabled: !!root.controller && root.controller.page < root.controller.pageCount - 1
    }
    TerminalButton {
      text: "_"
      onClicked: root.controller.reduce()
    }
    TerminalButton {
      text: "X"
      onClicked: root.controller.close()
    }
  }

  Text {
    id: title
    anchors.top: controls.bottom
    anchors.horizontalCenter: parent.horizontalCenter
    font.pixelSize: 20
    text: root.controller ? `${root.controller.title} ${root.controller.page + 1}/${root.controller.pageCount}` : ""
    color: "white"
  }

  CustomFlickable {
    id: htmlFlickable
    anchors.top: title.bottom
    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
    contentHeight: htmlView.height
    activated: htmlArea.containsMouse

    ScrollBar.vertical: UiStyle.TerminalScrollbar { orientation: Qt.Vertical }

    clip: true
    Text {
      id: htmlView
      textFormat: Text.RichText
      text: root.controller ? root.controller.html : ""
      color: "white"
      width: 300
      wrapMode: Text.Wrap
      onTextChanged: htmlFlickable.contentY = 0
    }

    MouseArea {
      id: htmlArea
      anchors.fill: parent
      hoverEnabled: true
    }
  }
}
