import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import "../ui/style" as UiStyle
import "../ui" as Ui

RowLayout {
  Label {
    Layout.fillWidth: true
    text: i18n.t("cmap.available-points")
    font.family: application.titleFontName
    font.pointSize: application.titleFont.pointSize * 0.75
    color: "yellow"
    horizontalAlignment: Qt.AlignHCenter
    verticalAlignment: Qt.AlignVCenter
    background: UiStyle.Pane {}
  }
  Ui.Counter {
    Layout.preferredWidth: 50
    Layout.preferredHeight: 50
    value: characterSheet.specialPoints
  }
}
