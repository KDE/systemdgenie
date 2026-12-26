// SPDX-FileCopyrightText: 2025 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.kirigamiaddons.delegates as Delegates
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.systemdgenie

FormCard.FormCardPage {
    id: root

    required property UnitInterface unitObject
    required property string unitFile
    required property string unitFileStatus
    required property UnitModel model

    implicitWidth: Kirigami.Units.gridUnit * 20

    title: unitObject?.Id

    Kirigami.ColumnView.fillWidth: false

    readonly property string unitId: unitObject?.Id ?? ""
    property var serviceStatus: ({})
    property string logText: ""

    function refresh(): void {
        if (unitId.length === 0) {
            return;
        }
        model.fetchLog(unitId)
        model.refreshServiceStatus(unitId)
    }

    Component.onCompleted: refresh()

    Connections {
        target: root.model

        function onLogFetched(unit: string, entries: list<string>): void {
            if (unit === root.unitId) {
                root.logText = entries.join("\n")
            }
        }

        function onServiceStatusChanged(unit: string, status: var): void {
            if (unit === root.unitId) {
                root.serviceStatus = status
            }
        }
    }

    actions: [
        Kirigami.Action {
            text: i18nc("@action:intoolbar", "Restart")
            icon.name: "view-refresh"
            visible: root.unitId.endsWith(".service")
            enabled: root.unitObject?.CanRestart ?? false
            onTriggered: root.model.restartService(root.unitId)
        },
        Kirigami.Action {
            text: i18nc("@action:intoolbar", "Refresh")
            icon.name: "view-refresh"
            onTriggered: root.refresh()
        },
        Kirigami.Action {
            text: i18nc("@action:intoolbar", "Copy logs")
            icon.name: "edit-copy"
            enabled: root.logText.length > 0
            onTriggered: root.model.copyLog(root.logText)
        },
        Kirigami.Action {
            text: i18nc("@action:intoolbar", "Close")
            icon.name: 'dialog-close-symbolic'
            displayHint: Kirigami.DisplayHint.IconOnly

            onTriggered: root.Controls.ApplicationWindow.window.pageStack.pop()
        }
    ]

    FormCard.FormHeader {
        title: i18nc("@title:group", "Information")
    }

    FormCard.FormCard {
        FormCard.FormTextDelegate {
            id: descriptionDelegate
            text: i18nc("@label", "Description:")
            description: unitObject?.Description ?? ''
            visible: description.length > 0
        }

        FormCard.FormDelegateSeparator {
            visible: descriptionDelegate.visible
        }

        FormCard.FormTextDelegate {
            id: unitFileDelegate
            text: i18nc("@label", "Unit file:")
            description: unitObject?.FragmentPath ?? root.unitFile
            visible: description.length > 0
        }

        FormCard.FormDelegateSeparator {
            visible: unitFileDelegate.visible
        }

        FormCard.FormTextDelegate {
            id: sourcePathDelegate
            text: i18nc("@label", "Source path:")
            description: unitObject?.SourcePath ?? ''
            visible: description.length > 0
        }

        FormCard.FormDelegateSeparator {
            visible: sourcePathDelegate.visible
        }

        FormCard.FormTextDelegate {
            readonly property double enterTimestamp: unitObject ? unitObject.ActiveEnterTimestamp : 0
            text: i18nc("@label", "Activated:")
            description: enterTimestamp === 0 ? i18nc("invalid", "n/a") : new Date(enterTimestamp / 1000).toLocaleString()
        }

        FormCard.FormDelegateSeparator {}

        FormCard.FormTextDelegate {
            readonly property double timestamp: unitObject ? unitObject.InactiveEnterTimestamp : 0
            text: i18nc("@label", "Deactivated:")
            description: timestamp === 0 ? i18nc("invalid", "n/a") : new Date(timestamp / 1000).toLocaleString()
        }
    }

    FormCard.FormHeader {
        title: i18nc("@title:group", "Service status")
        visible: root.unitId.endsWith(".service")
    }

    FormCard.FormCard {
        visible: root.unitId.endsWith(".service")

        FormCard.FormTextDelegate {
            text: i18nc("@label", "State:")
            description: root.unitObject?.ActiveState ?? ""
        }

        FormCard.FormTextDelegate {
            text: i18nc("@label", "Result:")
            description: root.serviceStatus.Result ?? ""
            visible: description.length > 0
        }

        FormCard.FormTextDelegate {
            text: i18nc("@label", "Main process exit status:")
            visible: root.serviceStatus.ExecMainCode > 0
            description: String(root.serviceStatus.ExecMainStatus ?? "")
        }
    }

    FormCard.FormHeader {
        title: i18nc("@title:group", "Last log entries")
    }

    FormCard.FormCard {
        Controls.Label {
            Layout.fillWidth: true
            padding: Kirigami.Units.largeSpacing
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: root.logText || i18nc("@info:placeholder", "No log entries found")
        }
    }
}
