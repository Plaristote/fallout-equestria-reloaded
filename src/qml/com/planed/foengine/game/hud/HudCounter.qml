import QtQuick 2.15
import "../../ui/style" as UiStyle

UiStyle.TerminalPane {
  id: counter
  property int source: 0
  property int minimumDigits: 3
  property color textColor: "white"

  property int baseDuration: 260
  property int maximumDuration: 1400
  property real durationExponent: 0.45

  property real displayValue: 0

  readonly property int target: Math.max(0, source)
  readonly property int digitCount: Math.max(minimumDigits,
    String(Math.ceil(Math.max(target, displayValue))).length)

  width: Math.max(60, drums.width + 8)
  height: 40

  function durationFor(delta) {
    return Math.min(maximumDuration,
                    Math.round(baseDuration * Math.pow(Math.max(1, delta), durationExponent)));
  }

  function drumPosition(value, rank) {
    const step  = Math.pow(10, rank);
    const whole = Math.floor(value / step);
    const carry = Math.max(0, value - whole * step - (step - 1));

    return (whole % 10) + carry;
  }

  function rollToTarget() {
    const interrupted = animation.running;

    animation.stop();
    if (displayValue === target)
      return ;
    animation.from = displayValue;
    animation.to = target;
    animation.duration = durationFor(Math.abs(target - displayValue));
    animation.easing.type = interrupted ? Easing.OutQuad : Easing.InOutQuad;
    animation.start();
  }

  onTargetChanged: rollToTarget()
  Component.onCompleted: {
    animation.stop();
    displayValue = target;
  }

  NumberAnimation {
    id: animation
    target: counter
    property: "displayValue"
  }

  Row {
    id: drums
    anchors.centerIn: parent
    spacing: 1

    Repeater {
      model: counter.digitCount
      delegate: HudRollingDigit {
        position: counter.drumPosition(counter.displayValue, counter.digitCount - 1 - index)
        textColor: counter.textColor
      }
    }
  }
}
