pragma ComponentBehavior: Bound
import QtQuick 2.15
import QtQuick.Controls 2.15

Item {
  id: noiseOverlay
  required property QtObject controller
  readonly property QtObject levelController: controller.levelController
  readonly property var info: controller.preview
  required property point origin
  required property real cursorX
  required property real cursorY
  anchors.fill: parent
  visible: info !== null
  z: 90

  onInfoChanged: {
    ring.requestPaint();
    if (info)
      gameManager.currentGame.tutorials.trigger("noise");
  }
  onOriginChanged: ring.requestPaint()

  // Tile coordinates (fractional too) to a position in this item. The projection is linear, so it is read
  // from three tiles; a tile is positioned by its top-left corner, hence the half tile added to get its centre.
  function project(x, y) {
    const p00 = levelController.getRenderPositionForTile(0, 0);
    const p10 = levelController.getRenderPositionForTile(1, 0);
    const p01 = levelController.getRenderPositionForTile(0, 1);
    const tileWidth  = p10.x - p01.x;
    const tileHeight = (p10.y - p00.y) + (p01.y - p00.y);

    return Qt.point(
      origin.x + p00.x + x * (p10.x - p00.x) + y * (p01.x - p00.x) + tileWidth / 2,
      origin.y + p00.y + x * (p10.y - p00.y) + y * (p01.y - p00.y) + tileHeight / 2
    );
  }

  function traceCircle(ctx, center, radius) {
    ctx.beginPath();
    for (let step = 0 ; step <= 72 ; ++step) {
      const angle = step / 72 * 2 * Math.PI;
      const point = project(center.x + Math.cos(angle) * radius, center.y + Math.sin(angle) * radius);

      if (step === 0)
        ctx.moveTo(point.x, point.y);
      else
        ctx.lineTo(point.x, point.y);
    }
    ctx.closePath();
  }

  Canvas {
    id: ring
    anchors.fill: parent
    onPaint: {
      const ctx = getContext("2d");
      const info = noiseOverlay.info;

      ctx.clearRect(0, 0, width, height);
      if (!info)
        return ;
      if (info.worstRadius > info.radius + 0.5) {
        noiseOverlay.traceCircle(ctx, info.center, info.worstRadius);
        ctx.setLineDash([10, 8]);
        ctx.lineWidth = 2;
        ctx.strokeStyle = "rgba(255, 140, 0, 0.7)";
        ctx.stroke();
      }
      noiseOverlay.traceCircle(ctx, info.center, info.radius);
      ctx.setLineDash([]);
      ctx.fillStyle = "rgba(255, 80, 0, 0.12)";
      ctx.fill();
      ctx.lineWidth = 3;
      ctx.strokeStyle = "rgba(255, 80, 0, 0.9)";
      ctx.stroke();
    }
  }

  Repeater {
    model: noiseOverlay.info ? noiseOverlay.info.hearing : []
    delegate: Rectangle {
      required property var modelData
      property point at: noiseOverlay.project(modelData.x, modelData.y)
      x: at.x - width / 2
      y: at.y - height / 2
      width: 56; height: 28; radius: 14
      color: "transparent"
      border { width: 3; color: "#e0c020" }
      visible: modelData.z === gameManager.currentGame.level.currentFloor
    }
  }

  Repeater {
    model: noiseOverlay.info ? noiseOverlay.info.seeing : []
    delegate: Rectangle {
      required property var modelData
      property point at: noiseOverlay.project(modelData.x, modelData.y)
      x: at.x - width / 2
      y: at.y - height / 2
      width: 56; height: 28; radius: 14
      color: "transparent"
      border { width: 3; color: "#e03020" }
      visible: modelData.z === gameManager.currentGame.level.currentFloor
    }
  }

  Text {
    x: noiseOverlay.cursorX + 30
    y: noiseOverlay.cursorY + 28
    visible: noiseOverlay.info !== null
    font.family: application.consoleFontName
    font.pointSize: application.consoleFont.normalSize
    color: "#ff8040"
    style: Text.Outline
    styleColor: "black"
    text: noiseOverlay.info ? (
      i18n.t("incidents.preview.crime", { crime: i18n.t(`incidents.types.${noiseOverlay.info.crime}`) }) + "\n" +
      i18n.t("incidents.preview.range", { radius: Math.round(noiseOverlay.info.radius), worst: Math.round(noiseOverlay.info.worstRadius) })
    ) : ""
  }
}
