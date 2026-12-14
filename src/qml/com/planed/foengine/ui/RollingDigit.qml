import QtQuick 2.15

Rectangle {
  id: drum
  property real position: 0
  property color textColor: "white"
  property int pixelSize: 20

  readonly property int digit: Math.floor(position)
  readonly property real roll: position - digit

  implicitWidth: 16
  implicitHeight: 28
  clip: true
  gradient: Gradient {
    GradientStop { position: 0.0; color: "#050505" }
    GradientStop { position: 0.5; color: "#2b2a26" }
    GradientStop { position: 1.0; color: "#050505" }
  }

  Repeater {
    model: 2
    delegate: Text {
      width: drum.width
      height: drum.height
      y: (index - drum.roll) * drum.height
      text: (drum.digit + index) % 10
      color: drum.textColor
      font.family: application.titleFontName
      font.pixelSize: drum.pixelSize
      horizontalAlignment: Text.AlignHCenter
      verticalAlignment: Text.AlignVCenter
    }
  }

  Rectangle {
    id: shades
    anchors.fill: parent
    gradient: Gradient {
      GradientStop { position: 0.0;  color: "#e0000000" }
      GradientStop { position: 0.3;  color: "#00000000" }
      GradientStop { position: 0.7;  color: "#00000000" }
      GradientStop { position: 1.0;  color: "#e0000000" }
    }
  }
}
