import QtQuick 2.12
import QtQuick.Controls 2.12
import QtQuick.Layouts 1.12
import "../ui/style" as UiStyle
import "../ui" as Ui

RowLayout {
  property QtObject characterSheet
  property string label: i18n.t("cmap.available-skill-points")
  property alias value: counter.value

  Label {
    text: label
    font.family: application.titleFontName
    font.pointSize: application.titleFont.pointSize * 0.75
    color: "white"
    padding: 10
    leftPadding: 30
    background: UiStyle.Pane {}
    Layout.fillWidth: true
  }
  Ui.Counter {
    id: counter
    Layout.preferredWidth: 50
    Layout.preferredHeight: 50
    value: characterSheet.skillPoints
  }
}
