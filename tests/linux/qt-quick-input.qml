// SPDX-License-Identifier: MIT
// Copyright (c) 2026 John Knipper
import QtQuick 2.15
import QtQuick.Window 2.15

Window {
    width: 640; height: 360; color: "#203a52"
    visible: true; title: "AROS Qt Quick input"
    objectName: "AROS Qt Quick input"
    Text { x: 30; y: 25; text: "Qt Quick: local rendering and input"; color: "white"; font.pixelSize: 24 }
    Text { x: 30; y: 80; text: "Click the field, type aros, then click Check."; color: "white"; font.pixelSize: 18 }
    Rectangle {
        x: 30; y: 125; width: 400; height: 45; color: "#102030"; border.color: "#c0d0e0"
        TextInput {
            id: entry; objectName: "entry"; anchors.fill: parent; anchors.margins: 8
            color: "white"; font.pixelSize: 22; focus: true; selectByMouse: true; clip: true
            onActiveFocusChanged: console.log("QT_PROBE_FOCUS " + activeFocus)
            onTextEdited: console.log("QT_PROBE_EDIT length=" + text.length)
        }
    }
    Rectangle {
        x: 30; y: 195; width: 150; height: 48; color: "#4b6c88"
        Text { anchors.centerIn: parent; text: "Check"; color: "white"; font.pixelSize: 20 }
        MouseArea {
            anchors.fill: parent
            onClicked: {
                var ok = entry.text === "aros"
                result.text = ok ? "Input verified" : "Please type aros."
                console.log(ok ? "QT_PROBE_INPUT_OK" : "QT_PROBE_CHECK_EMPTY_OR_DIFFERENT")
                if (ok) closeAfterSuccess.start()
            }
        }
    }
    Text { id: result; x: 30; y: 275; text: "Waiting for real input"; color: "#d0e8ff"; font.pixelSize: 20 }
    Timer { interval: 600000; running: true; onTriggered: { console.log("QT_PROBE_DEADLINE"); Qt.quit() } }
    Timer { id: closeAfterSuccess; interval: 1500; onTriggered: Qt.quit() }
    Component.onCompleted: console.log("QT_PROBE_READY platform=" + Qt.platform.os)
}
