import QtQuick 2.15
import QtQuick.Layouts 1.15

// One row per theme: gear and skills, character and magic, system
GridLayout {
  id: menuPane

  signal openMenu()
  signal openInventory()
  signal openSkilldex()
  signal openCharacterSheet()
  signal openSpellbook()
  signal openPipboy()

  columns: 2
  columnSpacing: 4
  rowSpacing: 6

  HudButton {
    text: i18n.t("hud.inventory")
    shortcutText: "I"
    Layout.fillHeight: true
    onClicked: menuPane.openInventory()
  }

  HudButton {
    text: i18n.t("hud.skills")
    shortcutText: "S"
    Layout.fillHeight: true
    onClicked: menuPane.openSkilldex()
  }

  HudButton {
    text: i18n.t("hud.stats")
    toolTipText: i18n.t("hud.stats-tooltip")
    shortcutText: "O"
    Layout.fillHeight: true
    onClicked: menuPane.openCharacterSheet()
  }

  HudButton {
    text: i18n.t("hud.spells")
    shortcutText: "Z"
    Layout.fillHeight: true
    onClicked: menuPane.openSpellbook()
  }

  HudButton {
    text: i18n.t("hud.pipboy")
    shortcutText: "P"
    Layout.fillHeight: true
    onClicked: menuPane.openPipboy()
  }

  HudButton {
    text: i18n.t("hud.menu")
    shortcutText: "Esc"
    Layout.fillHeight: true
    onClicked: menuPane.openMenu()
  }
}
