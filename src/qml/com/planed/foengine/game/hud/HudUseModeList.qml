import QtQuick 2.15

// Vertical list of an item's use modes. The selected one sits in the middle row,
// its neighbours are grayed out, and the list slides when the selection changes.
Item {
  id: root
  property QtObject item
  property int rowHeight: 17
  property var modes: []
  property int currentIndex: 0
  property bool animated: false

  implicitWidth: 76
  implicitHeight: rowHeight * 3
  clip: true

  function refresh() {
    const available = item ? item.useModes : [];

    // Only replace the model when it differs, otherwise the slide is lost
    if (available.join() !== modes.join())
      modes = Array.from(available);

    const index = item ? modes.indexOf(item.useMode) : -1;

    // A mode missing from the list (ex: "unload") leaves the list where it is
    if (index >= 0)
      currentIndex = index;
    else if (currentIndex >= modes.length)
      currentIndex = 0;
  }

  function select(index) {
    if (item && index >= 0 && index < modes.length && item.useMode !== modes[index])
      item.useMode = modes[index];
  }

  function selectPrevious() { select(currentIndex - 1) }
  function selectNext()     { select(currentIndex + 1) }

  // Jump straight to the right place when another item gets equipped
  function reset() {
    animated = false;
    currentIndex = 0;
    refresh();
    animated = true;
  }

  onItemChanged: reset()
  Component.onCompleted: reset()

  Connections {
    target: root.item
    ignoreUnknownSignals: true
    function onUseModeChanged() { root.refresh() }
  }

  Rectangle {
    visible: root.modes.length > 0
    y: root.rowHeight
    width: parent.width
    height: root.rowHeight
    color: "#a0000000"
    border.color: "#80ffff00"
    radius: 2
  }

  Item {
    width: parent.width
    y: (1 - root.currentIndex) * root.rowHeight

    Behavior on y {
      enabled: root.animated
      NumberAnimation { duration: 220; easing.type: Easing.OutCubic }
    }

    Repeater {
      model: root.modes
      delegate: Item {
        id: row
        readonly property int distance: Math.abs(index - root.currentIndex)
        readonly property bool selected: distance === 0

        y: index * root.rowHeight
        width: root.width
        height: root.rowHeight
        opacity: distance > 1 ? 0 : 1

        Behavior on opacity {
          enabled: root.animated
          NumberAnimation { duration: 220 }
        }

        Text {
          anchors.fill: parent
          anchors.leftMargin: 4
          anchors.rightMargin: 4
          text: i18n.t("use-modes." + modelData)
          color: row.selected ? "yellow" : (rowMouseArea.containsMouse ? "white" : "#8c8c8c")
          style: Text.Outline
          styleColor: "black"
          font.family: application.titleFontName
          font.pixelSize: row.selected ? 14 : 12
          fontSizeMode: Text.HorizontalFit
          minimumPixelSize: 8
          verticalAlignment: Text.AlignVCenter
        }

        // Only the grayed neighbours catch clicks. Everything else falls through
        // to the item slot underneath (left: use item, right: next mode).
        MouseArea {
          id: rowMouseArea
          anchors.fill: parent
          enabled: row.distance === 1
          hoverEnabled: true
          cursorShape: Qt.PointingHandCursor
          onClicked: root.select(index)
          onPressAndHold: root.item.swapUseMode()
        }
      }
    }
  }
}
