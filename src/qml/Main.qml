// SPDX-FileCopyrightText: 2025 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.ki18n
import org.kde.coreaddons as Core
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.delegates as Delegates
import org.kde.kirigamiaddons.components as Components
import org.kde.systemdgenie

Kirigami.ApplicationWindow {
    id: root

    readonly property bool wideMode: root.width >= Kirigami.Units.gridUnit * 50

    minimumWidth: Kirigami.Settings.isMobile ? 0 : Kirigami.Units.gridUnit * 22
    minimumHeight: Kirigami.Settings.isMobile ? 0 : Kirigami.Units.gridUnit * 20
    title: pageButtonGroup.checkedButton?.text ?? ''

    pageStack {
        globalToolBar {
            canContainHandles: true
            style: Kirigami.ApplicationHeaderStyle.ToolBar
            showNavigationButtons: if (root.pageStack.currentIndex > 0
                || root.pageStack.currentIndex > 0) {
                Kirigami.ApplicationHeaderStyle.ShowBackButton
            } else {
                0
            }
        }

        columnView.columnResizeMode: wideMode ? Kirigami.ColumnView.DynamicColumns : Kirigami.ColumnView.SingleColumn

        initialPage: Kirigami.Page {} // just so that it can be replaced
    }

    Component.onCompleted: systemUnitsAction.trigger();

    function openEditor(file: string, userUnit: bool, overrideFile: string): void {
        const page = pageStack.pushDialogLayer(Qt.resolvedUrl("EditorPage.qml"), {
            file: file,
            userUnit: userUnit,
            overrideFile: overrideFile
        })
        if (page && !file.endsWith(".conf")) {
            page.saved.connect(() => root.showPassiveNotification(
                KI18n.i18nc("@info", "Unit saved. Reload systemd to apply the new definition. Running services may also need a restart."),
                "long",
                KI18n.i18nc("@action:button", "Reload systemd"),
                () => userUnit ? Controller.executeUserDaemonAction("Reload") : Controller.executeSystemDaemonAction("Reload")
            ))
        }
    }

    function showUnitFailure(unit: string, message: string, userUnit: bool): void {
        root.showPassiveNotification(message, "long", KI18n.i18nc("@action:button", "View Logs"), () => {
            pageStack.pushDialogLayer(Qt.resolvedUrl("LogPage.qml"), {
                unit: unit,
                userUnit: userUnit
            });
        });
    }

    Connections {
        target: Controller

        function onActionFeedback(message: string): void {
            root.showPassiveNotification(message)
        }

        function onErrorOccurred(message: string): void {
            root.showPassiveNotification(message, "long")
        }
    }

    UnitModel {
        id: systemUnitModel
        onActionFeedback: message => root.showPassiveNotification(message)
        onErrorOccurred: message => root.showPassiveNotification(message, "long")
        onUnitActionFailed: (unit, message) => root.showUnitFailure(unit, message, false)
        type: UnitModel.SystemUnits
    }

    UnitModel {
        id: userUnitModel
        onActionFeedback: message => root.showPassiveNotification(message)
        onErrorOccurred: message => root.showPassiveNotification(message, "long")
        onUnitActionFailed: (unit, message) => root.showUnitFailure(unit, message, true)
        type: UnitModel.UserUnits
    }

    TimerModel {
        id: timerModel
        userModel: userUnitModel
        systemModel: systemUnitModel
    }

    Kirigami.Action {
        id: systemUnitsAction

        icon.name: 'emblem-system-symbolic'
        text: KI18n.i18nc("@action:button", "System Units")
        onTriggered: {
            root.pageStack.clear();
            root.pageStack.push(Qt.resolvedUrl('./UnitsPage.qml'), {
                unitModel: systemUnitModel,
            });
        }
    }

    Kirigami.Action {
        id: userUnitsAction

        icon.name: 'user-symbolic'
        text: KI18n.i18nc("@action:button", "User Units")
        onTriggered: {
            root.pageStack.clear();
            root.pageStack.push(Qt.resolvedUrl('./UnitsPage.qml'), {
                unitModel: userUnitModel,
            });
        }
    }

    Kirigami.Action {
        id: configFilesAction

        icon.name: 'configure-symbolic'
        text: KI18n.i18nc("@action:button", "Config Files")
        onTriggered: {
            root.pageStack.clear();
            root.pageStack.push(Qt.resolvedUrl('./ConfigFilesPage.qml'));
        }
    }

    Kirigami.Action {
        id: sessionsAction

        icon.name: 'system-users-symbolic'
        text: KI18n.i18nc("@action:button", "Sessions")
        onTriggered: {
            root.pageStack.clear();
            root.pageStack.push(Qt.resolvedUrl('./SessionsPage.qml'));
        }
    }

    Kirigami.Action {
        id: timersAction

        text: KI18n.i18nc("@action:button", "Timers")
        icon.name: 'player-time-symbolic'
        onTriggered: {
            root.pageStack.clear();
            root.pageStack.push(Qt.resolvedUrl('./TimersPage.qml'), {
                model: timerModel,
            });
        }
    }

    globalDrawer: Kirigami.OverlayDrawer {
        id: drawer

        enabled: true
        edge: Qt.application.layoutDirection === Qt.RightToLeft ? Qt.RightEdge : Qt.LeftEdge
        modal: !root.wideMode || !enabled
        z: modal ? Math.round(position * 10000000) : 100
        width: Kirigami.Units.gridUnit * 14
        Kirigami.Theme.colorSet: Kirigami.Theme.Window
        Kirigami.Theme.inherit: false

        handleVisible: modal && enabled
        onModalChanged: drawerOpen = !modal

        leftPadding: 0
        rightPadding: 0
        topPadding: 0
        bottomPadding: 0

        Behavior on width {
            NumberAnimation {
                duration: Kirigami.Units.longDuration
                easing.type: Easing.InOutQuad
            }
        }

        contentItem: ColumnLayout {
            spacing: 0

            Controls.ToolBar {
                Layout.fillWidth: true
                Layout.preferredHeight: pageStack.globalToolBar.preferredHeight

                leftPadding: Kirigami.Units.largeSpacing
                rightPadding: Kirigami.Units.smallSpacing
                topPadding: 0
                bottomPadding: 0

                visible: !drawer.shouldCollapse

                contentItem: RowLayout {
                    spacing: Kirigami.Units.smallSpacing

                    Kirigami.Heading {
                        text: Core.AboutData.displayName
                        Layout.fillWidth: true
                    }

                    Controls.ToolButton {
                        icon.name: 'overflow-menu-symbolic'
                        onClicked: menu.popup()
                        checkable: true
                        checked: menu.opened
                        text: KI18n.i18nc("@action:button", "Open Menu")
                        display: Controls.ToolButton.IconOnly

                        Components.ConvergentContextMenu {
                            id: menu

                            Controls.Action {
                                text: KI18n.i18nc("@action:inmenu", "Reload systemd")
                                icon.name: 'applications-system-symbolic'
                                onTriggered: Controller.executeSystemDaemonAction("Reload")
                            }

                            Controls.Action {
                                text: KI18n.i18nc("@action:inmenu", "Re-execute systemd")
                                icon.name: 'applications-system-symbolic'
                                onTriggered: Controller.executeSystemDaemonAction("Reexecute")
                            }

                            Controls.Action {
                                text: KI18n.i18nc("@action:inmenu", "Reload user systemd")
                                icon.name: 'user-identity-symbolic'
                                enabled: Controller.userDaemonAvailable
                                onTriggered: Controller.executeUserDaemonAction("Reload")
                            }

                            Controls.Action {
                                text: KI18n.i18nc("@action:inmenu", "Re-execute user systemd")
                                icon.name: 'user-identity-symbolic'
                                enabled: Controller.userDaemonAvailable
                                onTriggered: Controller.executeUserDaemonAction("Reexecute")
                            }

                            Controls.Action {
                                text: KI18n.i18nc("@action:inmenu", "View Logs")
                                icon.name: "folder-log-symbolic"
                                onTriggered: Controller.viewLogs()
                                enabled: Controller.canViewLogs
                            }

                            Kirigami.Action {
                                separator: true
                            }

                            Controls.Action {
                                text: KI18n.i18nc("@action:inmenu", "About %1", Core.AboutData.displayName)
                                icon.name: 'preferences-system-services-symbolic'
                                onTriggered: root.pageStack.pushDialogLayer(Qt.createComponent("org.kde.kirigamiaddons.formcard", "AboutPage"))
                            }

                            Controls.Action {
                                text: KI18n.i18nc("@action:inmenu", "About KDE")
                                icon.name: 'kde-symbolic'
                                onTriggered: root.pageStack.pushDialogLayer(Qt.createComponent("org.kde.kirigamiaddons.formcard", "AboutKDEPage"))
                            }
                        }
                    }
                }
            }

            Controls.ScrollView {
                id: scrollView

                contentWidth: availableWidth
                topPadding: Math.round(Kirigami.Units.smallSpacing / 2)
                bottomPadding: Math.round(Kirigami.Units.smallSpacing / 2)

                Controls.ScrollBar.vertical.interactive: false

                Layout.fillWidth: true
                Layout.fillHeight: true

                ColumnLayout {
                    spacing: 0

                    width: scrollView.contentWidth
                    height: Math.max(scrollView.availableHeight, implicitHeight)

                    Controls.ButtonGroup {
                        id: pageButtonGroup
                    }

                    Repeater {
                        id: actionsRepeater

                        model: [systemUnitsAction, userUnitsAction, configFilesAction, sessionsAction, timersAction]

                        delegate: Delegates.RoundedItemDelegate {
                            required property var modelData

                            Controls.ButtonGroup.group: pageButtonGroup
                            padding: Kirigami.Units.largeSpacing
                            Layout.fillWidth: true
                            activeFocusOnTab: true

                            action: modelData
                            visible: modelData.visible
                            checkable: true
                            onClicked: checked = true;
                        }
                    }

                    Item {
                        Layout.fillHeight: true
                    }
                }
            }
        }
    }
}
