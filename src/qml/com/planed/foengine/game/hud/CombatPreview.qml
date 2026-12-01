import QtQuick 2.15
import Game 1.0 as Game
import "../../ui"

Item {
  id: root
  property QtObject levelController
  property real maximumWidth: 400
  readonly property int squareSize: 25
  readonly property int spacing: 6
  readonly property int arrowWidth: 16
  readonly property real contentWidth: Math.max(0, repeater.count * (squareSize + spacing) - spacing)
  readonly property bool overflowing: contentWidth > maximumWidth
  property Item hoveredSquare: null

  width: Math.min(contentWidth, maximumWidth)
  height: squareSize

  onWidthChanged: Qt.callLater(showActiveCombattant)

  function scrollTo(position) {
    const target = Math.max(0, Math.min(position, contentWidth - view.width));

    scrollAnimation.stop();
    scrollAnimation.to = target;
    scrollAnimation.start();
  }

  function scrollBy(squares) {
    const origin = scrollAnimation.running ? scrollAnimation.to : view.contentX;

    scrollTo(origin + squares * (squareSize + spacing));
  }

  // Also keeps the neighbours in sight, to show who played and who's next
  function showActiveCombattant() {
    if (!levelController)
      return ;

    const position = levelController.turn * (squareSize + spacing);
    const margin = Math.max(0, Math.min(squareSize + spacing, (view.width - squareSize) / 2));

    if (position - margin < view.contentX)
      scrollTo(position - margin);
    else if (position + squareSize + margin > view.contentX + view.width)
      scrollTo(position + squareSize + margin - view.width);
    else
      scrollTo(view.contentX); // stays within bounds when combattants leave
  }

  Connections {
    target: root.levelController
    function onCurrentCombattantChanged() { Qt.callLater(root.showActiveCombattant); }
    function onCombattantsChanged()       { Qt.callLater(root.showActiveCombattant); }
  }

  Flickable {
    id: view
    anchors.fill: parent
    anchors.leftMargin:  root.overflowing ? root.arrowWidth : 0
    anchors.rightMargin: root.overflowing ? root.arrowWidth : 0
    contentWidth: root.contentWidth
    contentHeight: height
    flickableDirection: Flickable.HorizontalFlick
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    onMovementStarted: scrollAnimation.stop()

    NumberAnimation {
      id: scrollAnimation
      target: view
      property: "contentX"
      duration: 250
      easing.type: Easing.OutQuad
    }

    Row {
      spacing: root.spacing

      Repeater {
        id: repeater
        model: root.levelController.combattants
        delegate: Rectangle {
          id: square
          property QtObject character: root.levelController.combattants[index]
          property bool isSelf:  character === root.levelController.player
          property bool isAlly:  character.isAlly(root.levelController.player)
          property bool isEnemy: character.isEnemy(root.levelController.player)
          property bool isActive: root.levelController.turn === index
          readonly property string spriteName: character ? character.spriteName : ""

          height: root.squareSize
          width:  root.squareSize
          color: {
            if (isSelf)
              return "lightgreen";
            else if (isAlly)
              return "green";
            else if (isEnemy)
              return "red";
            return "white";
          }

          CharacterSpritePreview {
            character: square.character
            animationRepeat: true
            withDirectionAnimation: false
            anchors.fill: parent
            anchors.margins: 3
          }

          Rectangle {
            anchors.fill: parent
            color: "transparent"
            border.width: square.isActive ? 3 : 2
            border.color: square.isActive ? "yellow" : "black"
          }

          CustomLabel {
            anchors.centerIn: parent
            visible: character.unconscious
            text: "KO"
            style: Text.Outline
            styleColor: "black"
          }

          MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            onClicked: root.levelController.cameraFocusRequired(character)
            onContainsMouseChanged: {
              if (containsMouse)
                root.hoveredSquare = square;
              else if (root.hoveredSquare === square)
                root.hoveredSquare = null;
            }
          }
        }
      }
    }
  }

  // Mouse wheel scrolling
  MouseArea {
    anchors.fill: parent
    acceptedButtons: Qt.NoButton
    onWheel: (wheel) => {
      const delta = wheel.angleDelta.y !== 0 ? wheel.angleDelta.y : wheel.angleDelta.x;

      if (root.overflowing && delta !== 0)
        root.scrollBy(delta > 0 ? -1 : 1);
      else
        wheel.accepted = false;
    }
  }

  component ScrollArrow: CustomLabel {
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

  ScrollArrow {
    anchors.left: parent.left
    width: root.arrowWidth
    height: root.height
    visible: root.overflowing
    text: "<"
    active: !view.atXBeginning
    onClicked: root.scrollBy(-1)
  }

  ScrollArrow {
    anchors.right: parent.right
    width: root.arrowWidth
    height: root.height
    visible: root.overflowing
    text: ">"
    active: !view.atXEnd
    onClicked: root.scrollBy(1)
  }

  // Outside of the scrolled area, so that it isn't clipped
  Column {
    id: tooltip
    readonly property QtObject character: root.hoveredSquare ? root.hoveredSquare.character : null

    visible: character !== null
    anchors.bottom: parent.top
    anchors.bottomMargin: 10
    x: root.hoveredSquare
       ? view.x + root.hoveredSquare.x - view.contentX + (root.squareSize - width) / 2
       : 0

    CustomLabel {
      text: tooltip.character ? tooltip.character.displayName : ""
      style: Text.Outline
      styleColor: "black"
    }
    CustomLabel {
      text: tooltip.character ? `Sequence: ${tooltip.character.statistics.sequence}` : ""
      style: Text.Outline
      styleColor: "black"
    }
  }
}
