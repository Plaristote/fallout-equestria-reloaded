import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "./style" as UiStyle

Pane {
  property QtObject model
  property var evaluateValue: null
  property bool withValue: false
  property bool valueVoid: false
  id: objectPreview
  background: UiStyle.TerminalPane {}
  height: objectPreviewColumn.height + 50
  anchors.margins: 5

  ColumnLayout {
    id: objectPreviewColumn
    spacing: 5
    anchors.left: parent.left
    anchors.right: parent.right

    Text {
      Layout.fillWidth: true
      font.family: application.consoleFontName
      font.pointSize: application.consoleFont.bigSize
      text: i18n.t(`items.${objectPreview.model.objectName}`)
      color: "white"
      wrapMode: Text.Wrap
    }

    Rectangle {
      Layout.fillWidth: true
      Layout.preferredHeight: 1
      color: "green"
    }

    Flickable {
      Layout.fillWidth: true
      Layout.preferredHeight: 100
      contentHeight: descText.height
      clip: true

      ScrollBar.vertical:   UiStyle.TerminalScrollbar { orientation: Qt.Vertical }

      Text {
        id: descText
        width: parent.width - 15
        font.family: application.consoleFontName
        font.pointSize: application.consoleFont.tinySize
        textFormat: Text.RichText
        text: model.description
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignJustify
        color: "white"
      }
    }

    Rectangle {
      Layout.fillWidth: true
      Layout.preferredHeight: 1
      color: "green"
    }

    Text {
      Layout.fillWidth: true
      visible: objectPreview.model.stolen === true
      font.family: application.consoleFontName
      font.pointSize: application.consoleFont.tinySize
      text: i18n.t("Stolen")
      color: "#ff5040"
    }

    Text {
      Layout.fillWidth: true
      font.family: application.consoleFontName
      font.pointSize: application.consoleFont.tinySize
      text: i18n.t("Weight") + ": " + objectPreview.model.weight
      color: "white"
    }

    Text {
      Layout.fillWidth: true
      font.family: application.consoleFontName
      font.pointSize: application.consoleFont.tinySize
      text: {
        const value = evaluateValue
          ? evaluateValue(objectPreview.model)
          : objectPreview.model.value;

        return i18n.t("Value") + ": " + value;
      }
      visible: withValue
      font.strikeout: valueVoid
      color: valueVoid ? "gray" : "white"
    }
  }
}
