// SPDX-FileCopyrightText: 2025 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.ki18n
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.systemdgenie

TablePage {
    id: root

    readonly property int currentRow: tableView.currentRow

    model: SessionModel {
        id: sessionModel
        onActionFeedback: message => root.Controls.ApplicationWindow.window.showPassiveNotification(message)
        onErrorOccurred: message => root.Controls.ApplicationWindow.window.showPassiveNotification(message, "long")
    }
    delegate: TableDelegate {
        id: delegate

        required property int index
        required property string displayName
        required selected

        contextMenu: menu
        text: displayName
    }

    Components.ConvergentContextMenu {
        id: menu

        Controls.Action {
            id: sessionStart
            icon.name: 'media-playback-start-symbolic'
            text: KI18n.i18nc("@action", "Activate Session")
            onTriggered: sessionModel.executeAction(root.currentRow, "Activate", root.Controls.ApplicationWindow.window);
            enabled: root.currentRow !== -1
        }

        Controls.Action {
            id: sessionStop
            icon.name: 'media-playback-stop-symbolic'
            text: KI18n.i18nc("@action", "Terminate Session")
            onTriggered: {
                terminateDialog.row = root.currentRow;
                terminateDialog.sessionId = terminateDialog.value(SessionModel.SessionIdColumn);
                terminateDialog.userName = terminateDialog.value(SessionModel.UserNameColumn);
                terminateDialog.open();
            }
            enabled: root.currentRow !== -1
        }

        Controls.Action {
            id: sessionLock
            icon.name: 'lock-symbolic'
            text: KI18n.i18nc("@action", "Lock Session")
            onTriggered: sessionModel.executeAction(root.currentRow, "Lock", root.Controls.ApplicationWindow.window);
            enabled: root.currentRow !== -1 && sessionModel.canLock(root.currentRow);
        }
    }

    Components.MessageDialog {
        id: terminateDialog

        property int row: -1
        property string sessionId: ""
        property string userName: ""

        function value(column: int): string {
            return sessionModel.data(sessionModel.index(row, column), Qt.DisplayRole) ?? "";
        }

        dialogType: Components.MessageDialog.Warning
        title: KI18n.i18nc("@title:window", "Terminate Session")
        subtitle: sessionModel.isCurrentSession(sessionId)
            ? KI18n.i18nc("@info", "This is your current session. You will be logged out, all your programs will be closed and unsaved work will be lost.")
            : KI18n.i18nc("@info %1 is a session id, %2 a user name", "All programs in session %1 of %2 will be closed and unsaved work will be lost.", sessionId, userName)
        standardButtons: Controls.Dialog.Ok | Controls.Dialog.Cancel
        onAboutToShow: {
            const button = standardButton(Controls.Dialog.Ok);
            button.text = KI18n.i18nc("@action:button", "Terminate");
            button.icon.name = "media-playback-stop-symbolic";
        }
        onAccepted: {
            // The rows change when another session ends in the meantime
            if (row < sessionModel.rowCount() && value(SessionModel.SessionIdColumn) === sessionId) {
                sessionModel.executeAction(row, "Terminate", root.Controls.ApplicationWindow.window);
            }
        }
    }
}
