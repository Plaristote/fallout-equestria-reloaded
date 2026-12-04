pragma ComponentBehavior: Bound
import QtQuick 2.15
import QtQuick.Controls 2.15
import "../ui/style" as UiStyle
import "../ui"
import "./hud" as Hud
import "./level"

LevelDisplay {
  id: root
  property bool hasOverlay: interactionMenu.visible ||
                            inventoryViewContainer.activated ||
                            itemPickerContainer.activated ||
                            skilldex.visible ||
                            spellbook.visible ||
                            countdownDialog.visible ||
                            controlsDialog.visible ||
                            mainMenu.activated
  property bool isCurrentView: application.currentView === root.parent
  property alias debugConsole: debugConsole
  enabled: !gameController.fastPassTime

  function openMenu() {
    levelController.paused = !mainMenu.activated;
    if (interactionMenu.visible)
      interactionMenu.interactionTarget = null;
    mainMenu.toggle()
  }

  onHasOverlayChanged: if (isCurrentView) { levelController.paused = hasOverlay }
  onPickedObject: levelController.objectClicked(dynamicObject)
  onPickedTile:   levelController.tileClicked(tileX, tileY)

  Hud.Actions {
    id: actions
    level: root.levelController
    enabled: application.currentView === root.parent
    onMenuTriggered:           root.openMenu()
    onPreviousTargetTriggered: levelController.centerCursorOn(levelController.targetList.previousTarget())
    onNextTargetTriggered:     levelController.centerCursorOn(levelController.targetList.nextTarget())
    onInventoryTriggered:      inventoryViewContainer.toggle()
    onSkilldexTriggered:       skilldex.visible = !skilldex.visible
    onSpellbookTriggered:      spellbook.visible = !spellbook.visible
    onDebugModeTriggered:      debugConsole.visible = !debugConsole.visible
    onHelpTriggered:           controlsDialog.open()
    onBackTriggered: {
      if  (mainMenu.activated)
        mainMenu.toggle();
      else if (controlsDialog.visible)
        controlsDialog.close();
      else if (interactionMenu.visible)
        interactionMenu.interactionTarget = null;
      else if (countdownDialog.visible)
        countdownDialog.visible = false;
      else if (inventoryViewContainer.activated)
        inventoryViewContainer.toggle();
      else if (skilldex.visible)
        skilldex.visible = false;
      else if (spellbook.visible)
        spellbook.visible = false;
      else if (itemPickerContainer.activated)
        itemPickerContainer.item.closed();
      else
        root.openMenu()
    }
  }

  NoisePreviewController {
    id: noiseController
    levelController: root.levelController
    skillPanel: skilldex
    contextMenu: interactionMenu
    hoveredObject: levelMouseArea.hoveredObject
    hoverTile: renderTarget.hoverTile
    hasOverlay: root.hasOverlay
    active: root.isCurrentView
  }

  NoisePreview {
    id: noisePreview
    controller: noiseController
    origin: renderTarget.origin
    cursorX: levelCursor.mouseX
    cursorY: levelCursor.mouseY
  }

  Item {
    id: levelCursor
    property real mouseX: levelMouseArea.mouseX
    property real mouseY: levelMouseArea.mouseY

    UsageSuccessHint {
      levelController: root.levelController
      target: levelMouseArea.hoveredObject
      targetTile: renderTarget.hoverTile
    }
  }

  IncidentDebugger {
    id: incidentDebugger
    levelController: root.levelController
    anchors.left: parent.left
    anchors.top: parent.top
    anchors.leftMargin: 5
    anchors.topMargin: 5
  }

  DynamicObjectMetrics {
    id: debugMetrics
    levelController: root.levelController
    anchors.left: parent.left
    anchors.top: incidentDebugger.visible ? incidentDebugger.bottom : parent.top
  }

  StatusEffects {
    id: statusEffects
    levelController: root.levelController
    tutorials: root.gameController ? root.gameController.tutorials : null
    anchors {
      left: debugMetrics.visible ? debugMetrics.right : parent.left
      top: parent.top
      leftMargin: 10; topMargin: 5
    }
    height: Math.max(0, root.height - levelHud.height - 30)
    onOpenCharacterSheet: actions.openCharacterSheet.trigger()
  }

  LevelTextBubbles {
    origin: renderTarget.origin
  }

  Hud.InteractionMenu {
    id: interactionMenu
    levelController: root.levelController
    mouseArea: levelMouseArea
    bottomLimit: root.height - levelHud.height
  }

  Connections {
    target: gameController

    function onRequireScreenshot(path) {
      mainMenu.visible = levelHud.visible = false;
      root.grabToImage(result => {
        mainMenu.visible = mainMenu.activated;
        levelHud.visible = true;
        result.saveToFile(path);
      });
    }
  }

  Connections {
    target: levelController

    function onStartDialog(dialogController) {
      console.log("ztarting dialog controller", dialogController);
      console.log("text iz ", dialogController.text);
      openDialogTimer.dialogController = dialogController;
      levelController.paused = true;
    }

    function onStartLooting(lootingController) {
      console.log("ztarting looting controller", lootingController);
      application.pushView("game/Looting.qml", {controller: lootingController});
      levelController.paused = true;
    }

    function onCountdownRequired(item) {
      countdownDialog.item = item;
      countdownDialog.visible = true;
    }
  }

  Timer {
    id: openDialogTimer
    property var dialogController: null
    running: dialogController !== null
    interval: 150
    onTriggered: {
      application.pushView("game/Dialog.qml", {controller: dialogController});
      levelController.paused = true;
      dialogController = null;
    }
  }

  Hud.ItemDropArea {
    anchors.fill: parent
    hoverTile: levelMouseArea.hoverTile
  }

  Hud.PlayerInventory {
    id: inventoryViewContainer
    anchors.fill: parent
    state: "hidden"
    inventoryHeight: height - levelHud.height - 100
    reservedWidth: tutorialPane.visible ? tutorialPane.x + tutorialPane.width : 0
  }

  Hud.TutorialPane {
    id: tutorialPane
    anchors {
      left: statusEffects.left
      top: parent.top
      topMargin: statusEffects.spacing
      bottom: levelHud.top
    }
    width: 350
    visible: controller && controller.visible
    controller: statusEffects.tutorials
  }

  LevelHud {
    id: levelHud
    anchors.bottom: parent.bottom
    anchors.bottomMargin: 5
    anchors.horizontalCenter: parent.horizontalCenter
    gameController:  root.gameController
    levelController: root.levelController
    dragZone: root

    onOpenMenu: actions.openMenu.trigger()
    onOpenPipboy: actions.openPipboy.trigger()
    onOpenInventory: actions.openInventory.trigger()
    onOpenCharacterSheet: actions.openCharacterSheet.trigger()
    onOpenSpellbook: actions.openSpellbook.trigger()
    onOpenSkilldex: {
      skilldex.target = null;
      actions.openSkilldex.trigger();
    }
  }

  Hud.Skilldex {
    id: skilldex
    anchors.bottom: levelHud.top
    anchors.right: parent.right
    maxHeight: parent.height - levelHud.height
    visible: false
    onVisibleChanged: if (visible) { spellbook.visible = false }
    character: levelController.player
    onPickedSkill: {
      actions.openSkilldex.trigger();
      if (skilldex.target)
        levelController.useSkillOn(levelController.player, skilldex.target, skillName);
      else
        levelController.useSkill(skillName);
    }
  }

  Hud.Spelldex {
    id: spellbook
    anchors.bottom: levelHud.top
    anchors.right: parent.right
    maxHeight: parent.height - levelHud.height
    visible: false
    character: levelController.player
    onVisibleChanged: if (visible) { skilldex.visible = false }
    onPickedSpell: {
      actions.openSpellbook.trigger();
      levelController.useSpell(spellName);
    }
  }

  UiStyle.UnderlayView {
    id: itemPickerContainer
    state: "hidden"
    anchors.fill: parent
    sourceComponent: itemPickerComponent
    itemCentered: false

    Component {
      id: itemPickerComponent
      Hud.ItemPicker {
        id: itemPicker
        anchors {
          top: parent.top
          topMargin: 50
          left: parent.left
          leftMargin: root.width > 1200 ? root.width / 4 : root.width / 8
        }
        width: root.width > 1200 ? root.width * 1/2 : root.width * 3/4
        height: root.height - levelHud.height
        inventory: levelController.player.inventory
        onClosed: {
          itemPickerContainer.state = "hidden";
          target = selectedObject = null;
        }
        onAccepted: {
          itemPickerContainer.state = "hidden";
          levelController.useItemOn(itemPicker.selectedObject, itemPicker.target, itemPicker.selectedObject.defaultUseMode);
          target = selectedObject = null;
        }
      }
    }
  }

  Hud.CountdownDialog {
    id: countdownDialog
    visible: false
  }

  FastTimePassView {}

  FpsWidget {
    anchors.top:   parent.top
    anchors.right: parent.right
    visible: levelController.debugMode

    Text {
      anchors.top: parent.bottom; anchors.right: parent.right
      color: "white"
      text: renderTarget.hoverTile != null ? renderTarget.hoverTile[0] + '/' + renderTarget.hoverTile[1] : ''
    }
  }

  Hud.DebugConsole {
    id: debugConsole
    visible: false
    gameController: root.gameController
    anchors {
      left: parent.left; right: parent.right
      top: parent.top
    }
  }

  Hud.ControlsDialog {
    id: controlsDialog
    anchors.centerIn: parent
    height: root.height - levelHud.height
    width: Math.min(parent.width, 1070)
  }

  Hud.Menu {
    id: mainMenu
    anchors.fill: parent
    state: "hidden"
  }

  Loader {
    anchors { top: parent.top; right: parent.right }
    source: root.levelController.combat ? "qrc:/game/hud/CombatSpeedWidget.qml" : ""
  }
}
