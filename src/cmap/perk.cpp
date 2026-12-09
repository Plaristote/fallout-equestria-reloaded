#include "perk.h"
#include "../game/scriptcontroller.h"
#include "pluginloader.h"
#include "statmodel.h"

QMap<QString, Perk> Perk::perks;

void Perk::initialize()
{
  perks.clear();
  perks = CmapPlugins::load<Perk>(SCRIPTS_PATH + "cmap/perks");
}

QStringList Perk::getAvailablePerks(StatModel* statistics)
{
  QStringList results;

  for (auto it = perks.begin() ; it != perks.end() ; ++it)
  {
    QJSValue callback = it->script.property("isAvailableFor");
    bool available = true;

    if (callback.isCallable())
      available = ScriptController::callFunction(callback, QJSValueList() << statistics->asJSValue()).toBool();
    if (available)
      results << it->name;
  }
  return results;
}
