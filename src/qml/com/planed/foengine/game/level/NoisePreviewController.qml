import QtQuick 2.15

Item {
  id: controller
  required property QtObject levelController   // the level: activeSkill, activeItem, mouseMode, player
  required property Item skillPanel            // Hud.Skilldex: visible, hoveredSkill, target
  required property Item contextMenu           // Hud.InteractionMenu: visible, hoveredType, interactionTarget
  property QtObject hoveredObject: null        // what is under the cursor
  property var hoverTile: null                 // the tile under the cursor, [x, y]
  property bool hasOverlay: false              // a panel or a menu is open over the level
  property bool active: true                   // the level is the view the player is looking at

  property var preview: null                   // what to draw, or null
  property string requestSignature: ""

  readonly property bool aimingSkill: levelController.activeSkill !== ""
  readonly property bool aimingItem: levelController.mouseMode === 2 && !!levelController.activeItem
                                     && (levelController.player.sneaking || String(levelController.activeItem.itemType).startsWith("lockpicking-kit"))
  readonly property bool shown: active && (aimingSkill || aimingItem || skillPanel.hoveredSkill !== "" || contextMenu.hoveredType !== "")

  Timer {
    interval: 150
    repeat: true
    running: controller.shown
    onTriggered: controller.refresh()
    onRunningChanged: if (!running) { controller.requestSignature = ""; controller.preview = null; }
  }

  // What the player is about to do, or null
  function request() {
    // Skill panel opened on a target picked beforehand: hovering a skill shows what it would cost there
    if (skillPanel.visible)
      return skillPanel.hoveredSkill !== "" && skillPanel.target ? { mode: "skill", type: skillPanel.hoveredSkill, target: skillPanel.target.path } : null;
    if (contextMenu.visible && contextMenu.hoveredType !== "" && contextMenu.interactionTarget)
      return { mode: "interaction", type: contextMenu.hoveredType, target: contextMenu.interactionTarget.path };
    if (hasOverlay)
      return null;
    if (aimingSkill)
      return hoveredObject ? { mode: "skill", type: levelController.activeSkill, target: hoveredObject.path } : null;
    if (aimingItem) {
      return {
        mode: "item",
        target: hoveredObject ? hoveredObject.path : "",
        tile: hoverTile ? [hoverTile[0], hoverTile[1]] : null
      };
    }
    return null;
  }

  function refresh() {
    const current = shown ? request() : null;
    // The same request is asked again every second: who sees the player changes as characters move
    const signature = current ? JSON.stringify(current) + "@" + Math.floor(Date.now() / 1000) : "";

    if (signature === requestSignature)
      return ;
    requestSignature = signature;
    // getIncidentPreview takes the request as a JSON string
    const json = current ? scriptCall("getIncidentPreview", JSON.stringify(current)) : "";

    preview = json ? JSON.parse(json) : null;
  }

  function scriptCall(method, jsonArgument) {
    const argument = jsonArgument === undefined ? "" : JSON.stringify(jsonArgument);
    const result = gameManager.currentGame.consoleEval(`game.script.${method}(${argument})`);

    return result ? result : "";
  }
}
