// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

import QtQuick
import QtQuick.Controls as Controls
import org.kde.ki18n
import org.kde.kirigami as Kirigami
import org.kde.systemdgenie

Kirigami.ScrollablePage {
    id: root

    required property string unit
    required property bool userUnit

    title: KI18n.i18nc("@title:window", "Logs of %1", unit)

    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false

    actions: Kirigami.Action {
        text: KI18n.i18nc("@action:intoolbar", "Copy Logs")
        icon.name: "edit-copy-symbolic"
        enabled: logModel.count > 0
        onTriggered: logModel.copy()
    }

    ListView {
        id: view

        // Follow new entries until the user scrolls up
        property bool following: true
        property bool positioning: false

        function scrollToEnd(): void {
            positioning = true;
            positionViewAtEnd();
            positioning = false;
        }

        onContentYChanged: if (!positioning) {
            // Not atYEnd, which includes the margin below the last entry
            following = contentY + height >= originY + contentHeight - Kirigami.Units.gridUnit;
        }
        onCountChanged: if (following) {
            Qt.callLater(scrollToEnd);
        }

        reuseItems: true
        model: LogModel {
            id: logModel
            unit: root.unit
            userUnit: root.userUnit
        }

        delegate: LogEntryLabel {
            width: ListView.view.width
            leftPadding: Kirigami.Units.largeSpacing
            rightPadding: Kirigami.Units.largeSpacing
            topPadding: Kirigami.Units.smallSpacing / 2
            bottomPadding: Kirigami.Units.smallSpacing / 2
            font: Kirigami.Theme.fixedWidthFont
        }

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 4
            visible: view.count === 0
            text: logModel.loading ? KI18n.i18nc("@info:placeholder", "Loading…") : KI18n.i18nc("@info:placeholder", "No log entries found")
            explanation: logModel.errorMessage
        }
    }
}
