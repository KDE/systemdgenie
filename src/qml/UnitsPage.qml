// SPDX-FileCopyrightText: 2025 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.ki18n
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.kirigamiaddons.delegates as Delegates
import org.kde.systemdgenie

TablePage {
    id: root

    readonly property int currentRow: {
        if (tableView.currentRow === -1) {
            return -1;
        }
        return sortFilter.mapToSource(tableView.selectionModel.currentIndex).row;
    }

    readonly property UnitInterface unitObject: currentRow === -1 ? null : unitModel.unitObject(currentRow)
    property alias unitModel: sortFilter.sourceModel

    Kirigami.ColumnView.fillWidth: true

    model: SortFilterUnitModel {
        id: sortFilter

        function updateFilter(): void {
            addFilterRegExp(SortFilterUnitModel.ActiveState, failedUnits.checked ? "^failed$" : checkInactiveUnits.checked ? "^active$" : "");
            addFilterRegExp(SortFilterUnitModel.LoadState, checkUnloadedUnits.checked ? "^(?!unloaded$)" : "");
            invalidate();
        }
    }

    actions: [
        Kirigami.Action {
            id: failedUnits
            checkable: true
            icon.name: "emblem-error"
            text: KI18n.i18nc("@action:button", "Failed (%1)", root.unitModel.failedUnitsCount)
            onCheckedChanged: sortFilter.updateFilter()
        },
        Kirigami.Action {
            id: checkInactiveUnits
            enabled: !failedUnits.checked
            checkable: true
            text: KI18n.i18nc("@option:check", "Hide inactive")
            displayHint: Kirigami.DisplayHint.AlwaysHide
            onCheckedChanged: sortFilter.updateFilter();
        },
        Kirigami.Action {
            id: checkUnloadedUnits
            checkable: true
            text: KI18n.i18nc("@option:check", "Hide unloaded")
            enabled: !failedUnits.checked && !checkInactiveUnits.checked
            onCheckedChanged: sortFilter.updateFilter();
            displayHint: Kirigami.DisplayHint.AlwaysHide
        },
        Kirigami.Action {
            displayComponent: Controls.ComboBox {
                model: [
                    KI18n.i18nc("@item:inlistbox", "All"),
                    KI18n.i18nc("@item:inlistbox", "Services"),
                    KI18n.i18nc("@item:inlistbox", "Automounts"),
                    KI18n.i18nc("@item:inlistbox", "Devices"),
                    KI18n.i18nc("@item:inlistbox", "Mounts"),
                    KI18n.i18nc("@item:inlistbox", "Paths"),
                    KI18n.i18nc("@item:inlistbox", "Scopes"),
                    KI18n.i18nc("@item:inlistbox", "Slices"),
                    KI18n.i18nc("@item:inlistbox", "Sockets"),
                    KI18n.i18nc("@item:inlistbox", "Swaps"),
                    KI18n.i18nc("@item:inlistbox", "Targets"),
                    KI18n.i18nc("@item:inlistbox", "Timers")
                ]

                onActivated: (index) => {
                    const data = ['', '.service', '.automount', '.device', '.mount', '.path', '.scope', '.slice', '.socket', '.swap', '.target', '.timer'];
                    sortFilter.addFilterRegExp(SortFilterUnitModel.UnitType, `(${data[index]})$`);
                    sortFilter.invalidate();
                }
            }
        },
        Kirigami.Action {
            displayComponent: Kirigami.SearchField {
                onAccepted: {
                    sortFilter.addFilterRegExp(SortFilterUnitModel.UnitNameOrDescription, text);
                    sortFilter.invalidate();
                }
            }
        }
    ]

    titleDelegate: RowLayout {
        spacing: Kirigami.Units.smallSpacing

        Controls.ToolButton {
            text: KI18n.i18nc("@action:intoolbar", "Start")
            action: unitStart
        }

        Controls.ToolButton {
            text: KI18n.i18nc("@action:intoolbar", "Stop")
            action: unitStop
        }

        Controls.ToolButton {
            text: KI18n.i18nc("@action:intoolbar", "Reload")
            action: unitReload
        }
    }

    footer: Controls.ToolBar {
        leftPadding: Kirigami.Units.smallSpacing
        rightPadding: Kirigami.Units.smallSpacing
        topPadding: Kirigami.Units.smallSpacing
        bottomPadding: Kirigami.Units.smallSpacing
        background.implicitHeight: 0
        contentItem: Controls.Label {
            text: {
                const units = KI18n.i18ncp("First part of 'Total: %1, %2, %3'", "1 unit", "%1 units", unitModel.count);
                const active = KI18n.i18ncp("Second part of 'Total: %1, %2, %3'", "1 active", "%1 active", unitModel.activeUnitsCount);
                const displayed = KI18n.i18ncp("Third part of 'Total: %1, %2, %3'", "1 displayed", "%1 displayed", root.tableView.count);
                return KI18n.i18nc("%1 is '%1 units' and %2 is '%2 active' and %3 is '%3 displayed'", "Total: %1, %2, %3", units, active, displayed);
            }
        }
    }

    delegate: TableDelegate {
        id: delegate

        required property int index
        required property string displayName
        required property string iconName
        required property color textColor
        required property var model
        required selected
        required current

        text: displayName
        contextMenu: menu
        icon.name: iconName
        contentItem: Delegates.DefaultContentItem {
            itemDelegate: delegate
            labelItem.color: delegate.textColor
        }

        onClicked: root.Controls.ApplicationWindow.window.pageStack.push(Qt.resolvedUrl("./UnitPage.qml"), {
            unitObject: root.unitObject,
            model: root.unitModel,
            unitFile: root.unitModel.unitFile(sortFilter.mapToSource(sortFilter.index(index, 0)).row),
            unitFileStatus: root.unitModel.unitFileStatus(sortFilter.mapToSource(sortFilter.index(index, 0)).row),
        })
    }

    Components.ConvergentContextMenu {
        id: menu

        Controls.Action {
            id: unitStart
            icon.name: 'media-playback-start-symbolic'
            text: KI18n.i18nc("@action", "Start Unit")
            onTriggered: unitModel.executeUnitAction(root.currentRow, 'StartUnit')
            enabled: root.unitObject?.CanStart ?? root.currentRow >= 0
        }

        Controls.Action {
            id: unitStop
            icon.name: 'media-playback-stop-symbolic'
            text: KI18n.i18nc("@action", "Stop Unit")
            onTriggered: unitModel.executeUnitAction(root.currentRow, 'StopUnit')
            enabled: (root.unitObject?.CanStop && root.unitObject.ActiveState !== 'inactive' && root.unitObject.ActiveState !== 'failed') ?? false
        }

        Controls.Action {
            id: unitRestart
            icon.name: 'start-over-symbolic'
            text: KI18n.i18nc("@action", "Restart Unit")
            onTriggered: unitModel.executeUnitAction(root.currentRow, 'RestartUnit')
            enabled: (root.unitObject?.CanRestart && root.unitObject.ActiveState !== 'inactive' && root.unitObject.ActiveState !== 'failed') ?? false
        }

        Controls.Action {
            id: unitReload
            icon.name: 'view-refresh-symbolic'
            text: KI18n.i18nc("@action", "Reload Unit")
            onTriggered: unitModel.executeUnitAction(root.currentRow, 'ReloadUnit')
            enabled: (root.unitObject?.CanReload && root.unitObject.ActiveState !== 'inactive' && root.unitObject.ActiveState !== 'failed') ?? false
        }

        Kirigami.Action {
            separator: true
        }

        Kirigami.Action {
            id: unitEnable
            icon.name: 'archive-insert-symbolic'
            text: KI18n.i18nc("@action", "Enable Unit")
            onTriggered: unitModel.executeUnitAction(root.currentRow, 'EnableUnitFiles')
            enabled: root.unitObject?.UnitFileState === 'disabled' ?? false
            visible: root.unitObject?.UnitFileState.length > 0 ?? false
        }

        Kirigami.Action {
            id: unitDisable
            icon.name: 'document-close-symbolic'
            text: KI18n.i18nc("@action", "Disable Unit")
            onTriggered: unitModel.executeUnitAction(root.currentRow, 'DisableUnitFiles')
            enabled: root.unitObject?.UnitFileState === 'enabled' ?? false
            visible: root.unitObject?.UnitFileState.length > 0 ?? 0
        }

        Kirigami.Action {
            separator: true
            visible: unitDisable.visible
        }

        Controls.Action {
            id: unitUnmask
            icon.name: 'password-show-off-symbolic'
            text: KI18n.i18nc("@action", "Mask Unit")
            onTriggered: unitModel.executeUnitAction(root.currentRow, 'MaskUnitFiles')
        }

        Controls.Action {
            id: unitMask
            icon.name: 'password-show-on-symbolic'
            text: KI18n.i18nc("@action", "Unmask Unit")
            onTriggered: unitModel.executeUnitAction(root.currentRow, 'UnmaskUnitFiles')
        }

        Kirigami.Action {
            separator: true
        }

        Controls.Action {
            id: editUnit
            readonly property string unitFile: root.currentRow === -1 ? '' : unitModel.data(unitModel.index(root.currentRow, 0), UnitModel.UnitPathRole)
            icon.name: 'document-edit-symbolic'
            text: KI18n.i18nc("@action", "Edit Unit…")
            enabled: unitFile.length > 0
            onTriggered: root.Controls.ApplicationWindow.window.openEditor(unitFile, unitModel.type === UnitModel.UserUnits, unitModel.overrideFile(root.currentRow))
        }
    }

    Kirigami.PlaceholderMessage {
        parent: root.tableView
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        text: root.unitModel.loading ? KI18n.i18nc("@info:placeholder", "Loading…")
                                    : KI18n.i18nc("@info:placeholder", "No matching units")
        visible: root.tableView.rows === 0
    }
}
