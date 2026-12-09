#include "statmodel.h"
#include "plugin.h"
#include "../game/scriptcontroller.h"

CmapPlugin::CmapPlugin()
{

}

void CmapPlugin::toogle(StatModel* model, bool value) const
{
  QJSValueList args;
  QJSValue callback = script.property("onToggled");

  args << model->asJSValue() << value;
  if (callback.isCallable())
    ScriptController::callFunction(callback, args);
}

int CmapPlugin::modifyBaseStatistic(StatModel* model, const QString &attribute, int baseValue) const
{
  QJSValueList args;
  QJSValue callback = script.property("modifyBaseStatistic");

  if (callback.isCallable())
  {
    args << model->asJSValue() << attribute << baseValue;
    return ScriptController::callFunction(callback, args).toInt();
  }
  return baseValue;
}

int CmapPlugin::modifyBaseSkill(StatModel *model, const QString &attribute, int baseValue) const
{
  QJSValueList args;
  QJSValue callback = script.property("modifyBaseSkill");

  if (callback.isCallable())
  {
    args << model->asJSValue() << attribute << baseValue;
    return ScriptController::callFunction(callback, args).toInt();
  }
  return baseValue;
}

int CmapPlugin::modifyExperience(StatModel* model, int experience) const
{
  QJSValue callback = script.property("modifyExperience");

  if (callback.isCallable())
  {
    QJSValueList args;

    args << model->asJSValue() << experience;
    return qRound(ScriptController::callFunction(callback, args).toNumber());
  }
  return experience;
}
