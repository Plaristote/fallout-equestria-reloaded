import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Effects
import "../../ui/style" as UiStyle

Item {
  id: line
  property string message
  property color textColor: "green"
  property color highlightColor: "white"
  property string symbol: ">"
  property string iconSource
  property bool tintIcon: true
  property bool isSeparator: false
  property bool latest: false
  property real glow: 0
  readonly property color currentColor: Qt.tint(textColor, Qt.rgba(highlightColor.r, highlightColor.g, highlightColor.b, glow))

  implicitHeight: label.implicitHeight

  SequentialAnimation {
    running: line.latest && !line.isSeparator
    loops: 4
    onStopped: line.glow = 0
    NumberAnimation { target: line; property: "glow"; to: 1; duration: 250 }
    NumberAnimation { target: line; property: "glow"; to: 0; duration: 1000 }
  }

  FontMetrics {
    id: metrics
    font: label.font
  }

  Item {
    id: pictogram
    visible: !line.isSeparator
    width: metrics.height + 3
    height: metrics.height

    Image {
      anchors.verticalCenter: parent.verticalCenter
      width: metrics.height
      height: metrics.height
      source: line.iconSource
      sourceSize: Qt.size(width * 2, height * 2)
      fillMode: Image.PreserveAspectFit
      mipmap: true
      layer.enabled: line.tintIcon
      layer.effect: MultiEffect {
        colorization: 1
        colorizationColor: line.currentColor
      }
    }

    // Shown when there's no pictogram
    Text {
      visible: line.iconSource.length === 0
      text: line.symbol
      color: line.currentColor
      font: label.font
    }
  }

  Text {
    id: label
    x: line.isSeparator ? (line.width - width) / 2 : pictogram.width
    width: line.isSeparator ? Math.min(implicitWidth, line.width) : line.width - pictogram.width
    horizontalAlignment: Text.AlignJustify
    wrapMode: Text.WordWrap
    text: line.message
    color: line.currentColor
    font.family: application.consoleFont.name
    font.pointSize: application.consoleFont.tinySize
  }

  Rectangle {
    visible: line.isSeparator
    anchors.verticalCenter: parent.verticalCenter
    anchors.left: parent.left
    width: Math.max(0, label.x - 5)
    height: 1
    color: line.textColor
  }

  Rectangle {
    visible: line.isSeparator
    anchors.verticalCenter: parent.verticalCenter
    anchors.right: parent.right
    width: Math.max(0, line.width - label.x - label.width - 5)
    height: 1
    color: line.textColor
  }
}
