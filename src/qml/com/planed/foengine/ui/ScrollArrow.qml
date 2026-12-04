import QtQuick 2.15

CustomLabel {
  id: arrow
  property bool active: true
  signal clicked()

  opacity: active ? 1 : 0.3
  font.pixelSize: 24
  horizontalAlignment: Text.AlignHCenter
  verticalAlignment: Text.AlignVCenter
  style: Text.Outline
  styleColor: "black"

  MouseArea {
    anchors.fill: parent
    onClicked: arrow.clicked()
  }
}
