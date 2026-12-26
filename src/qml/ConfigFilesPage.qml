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

    model: ConfigFileModel {
        id: configFileModel
    }

    delegate: TableDelegate {
        id: delegate

        required property int index
        required property string displayName
        required property string iconName
        required selected

        text: displayName
        icon.name: iconName
        contextMenu: menu
    }

    titleDelegate: RowLayout {
        spacing: Kirigami.Units.smallSpacing

        Controls.ToolButton {
            text: KI18n.i18nc("@action:intoolbar", "Open Configuration")
            action: openConf
        }

        Controls.ToolButton {
            text: KI18n.i18nc("@action:intoolbar", "Open Manual")
            action: openManual
        }
    }

    Components.ConvergentContextMenu {
        id: menu

        Controls.Action {
            id: openManual
            icon.name: "help-contents-symbolic"
            text: KI18n.i18n("Open Man Page")
            onTriggered: configFileModel.openManPage(root.tableView.currentRow)
            enabled: root.tableView.currentRow !== -1
        }

        Controls.Action {
            id: openConf
            readonly property string confFile: root.tableView.currentRow === -1 ? '' : configFileModel.index(root.tableView.currentRow, ConfigFileModel.FileColumn).data()
            icon.name: 'document-edit-symbolic'
            text: KI18n.i18nc("@action", "Open Configuration")
            enabled: confFile.length > 0
            onTriggered: root.Controls.ApplicationWindow.window.openEditor(confFile, false, "")
        }
    }
}
