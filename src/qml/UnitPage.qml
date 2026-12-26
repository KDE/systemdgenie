// SPDX-FileCopyrightText: 2025 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.ki18n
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
    readonly property string activeState: unitObject?.ActiveState ?? ""
    property var serviceStatus: ({})

    function refresh(): void {
        if (unitId.length === 0) {
            return;
        }
        model.refreshServiceStatus(unitId)
    }

    Component.onCompleted: refresh()
    onActiveStateChanged: refresh()

    Connections {
        target: root.model

        function onServiceStatusChanged(unit: string, status: var): void {
            if (unit === root.unitId) {
                root.serviceStatus = status
            }
        }
    }

    actions: [
        Kirigami.Action {
            text: KI18n.i18nc("@action:intoolbar", "Restart")
            icon.name: "view-refresh"
            visible: root.unitId.endsWith(".service")
            enabled: root.unitObject?.CanRestart ?? false
            onTriggered: root.model.restartService(root.unitId)
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action:intoolbar", "Refresh")
            icon.name: "view-refresh"
            onTriggered: root.refresh()
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action:intoolbar", "Close")
            icon.name: 'dialog-close-symbolic'
            displayHint: Kirigami.DisplayHint.IconOnly

            onTriggered: root.Controls.ApplicationWindow.window.pageStack.pop()
        }
    ]

    FormCard.FormHeader {
        title: KI18n.i18nc("@title:group", "Information")
    }

    FormCard.FormCard {
        autoSeparators: true

        FormCard.FormTextDelegate {
            text: KI18n.i18nc("@label", "Description:")
            description: unitObject?.Description ?? ''
            visible: description.length > 0
        }

        FormCard.FormTextDelegate {
            text: KI18n.i18nc("@label", "Unit file:")
            description: unitObject?.FragmentPath ?? root.unitFile
            visible: description.length > 0
        }

        FormCard.FormTextDelegate {
            text: KI18n.i18nc("@label", "Source path:")
            description: unitObject?.SourcePath ?? ''
            visible: description.length > 0
        }

        FormCard.FormTextDelegate {
            readonly property double enterTimestamp: unitObject ? unitObject.ActiveEnterTimestamp : 0
            text: KI18n.i18nc("@label", "Activated:")
            description: enterTimestamp === 0 ? KI18n.i18nc("invalid", "n/a") : new Date(enterTimestamp / 1000).toLocaleString()
        }

        FormCard.FormTextDelegate {
            readonly property double timestamp: unitObject ? unitObject.InactiveEnterTimestamp : 0
            text: KI18n.i18nc("@label", "Deactivated:")
            description: timestamp === 0 ? KI18n.i18nc("invalid", "n/a") : new Date(timestamp / 1000).toLocaleString()
        }
    }

    FormCard.FormHeader {
        title: KI18n.i18nc("@title:group", "Service status")
        visible: root.unitId.endsWith(".service")
    }

    FormCard.FormCard {
        visible: root.unitId.endsWith(".service")
        autoSeparators: true

        FormCard.FormTextDelegate {
            text: KI18n.i18nc("@label", "State:")
            description: root.unitObject?.ActiveState ?? ""
        }

        FormCard.FormTextDelegate {
            text: KI18n.i18nc("@label", "Result:")
            description: root.serviceStatus.Result ?? ""
            visible: description.length > 0
        }

        FormCard.FormTextDelegate {
            text: KI18n.i18nc("@label", "Main process exit status:")
            visible: root.serviceStatus.ExecMainCode > 0
            description: String(root.serviceStatus.ExecMainStatus ?? "")
        }
    }

    FormCard.FormHeader {
        title: KI18n.i18nc("@title:group", "Last log entries")
    }

    FormCard.FormCard {
        Repeater {
            model: LogModel {
                id: logModel
                unit: root.unitId
                userUnit: root.model.type === UnitModel.UserUnits
                maximumCount: 5
            }

            LogEntryLabel {
                Layout.fillWidth: true
                leftPadding: Kirigami.Units.largeSpacing
                rightPadding: Kirigami.Units.largeSpacing
                topPadding: Kirigami.Units.smallSpacing
                bottomPadding: Kirigami.Units.smallSpacing
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: logModel.count === 0
            padding: Kirigami.Units.largeSpacing
            wrapMode: Text.Wrap
            text: logModel.loading ? KI18n.i18nc("@info:placeholder", "Loading…")
                                   : logModel.errorMessage || KI18n.i18nc("@info:placeholder", "No log entries found")
        }

        FormCard.FormDelegateSeparator {}

        FormCard.FormButtonDelegate {
            text: KI18n.i18nc("@action:button", "View Logs")
            icon.name: "view-list-text-symbolic"
            onClicked: root.Controls.ApplicationWindow.window.pageStack.pushDialogLayer(Qt.resolvedUrl("LogPage.qml"), {
                unit: root.unitId,
                userUnit: root.model.type === UnitModel.UserUnits
            })
        }
    }
}
