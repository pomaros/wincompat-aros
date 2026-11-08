// SPDX-License-Identifier: MIT
// Copyright (c) 2026 John Knipper
import QtQuick 2.15
import QtQuick.Window 2.15

Window {
    id: root
    property bool hidden: Qt.application.arguments.join(" ").indexOf("hidden") >= 0
    width: 480; height: 200; visible: !hidden; color: "#203a52"
    property bool showCounter: !hidden && Qt.application.arguments.join(" ").indexOf("no-text") < 0
    title: showCounter ? "AROS Qt periodic timer" : "AROS Qt periodic timer without text"
    property int ticks: 0
    property double started: 0
    property bool finished: false
    property var arrivals: []
    property var bindingCosts: []
    property double readyLoggingMs: 0
    Loader {
        anchors.fill: parent; active: root.showCounter
        sourceComponent: Text { horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; color: "white"; font.pixelSize: 22; text: "Timer callbacks: " + root.ticks }
    }
    Timer {
        id: periodic; interval: 16; repeat: true; running: true
        onTriggered: {
            if (finished) return
            var before = Date.now()
            ticks++
            arrivals.push(before - started)
            bindingCosts.push(Date.now() - before)
            if (ticks >= 5) {
                finished = true
                periodic.stop()
                console.log("QT_PERIODIC_PASS ticks=" + ticks + " elapsed_ms=" + (Date.now() - started)
                    + " text=" + showCounter + " arrivals_ms=" + arrivals.join(",")
                    + " binding_ms=" + bindingCosts.join(",") + " ready_log_ms=" + readyLoggingMs)
                Qt.quit()
            }
        }
    }
    Timer {
        interval: 10000; running: true
        onTriggered: {
            if (!finished) {
                finished = true
                periodic.stop()
                console.log("QT_PERIODIC_TIMEOUT ticks=" + ticks)
                Qt.quit()
            }
        }
    }
    Component.onCompleted: {
        var before = Date.now()
        console.log("QT_PERIODIC_READY text=" + showCounter + " hidden=" + hidden)
        started = Date.now()
        readyLoggingMs = started - before
    }
}
