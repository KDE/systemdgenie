// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.ki18n
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.syntaxhighlighting as SyntaxHighlighting
import org.kde.systemdgenie

Kirigami.Page {
    id: root

    required property string file
    property bool userUnit: false
    /// When set, this drop-in is edited and file is only shown for reference
    property string overrideFile: ""

    readonly property bool isOverride: overrideFile.length > 0
    readonly property string editedFile: isOverride ? overrideFile : file

    readonly property bool modified: editor.loaded && textArea.text !== editor.contents

    property bool closeConfirmed: false

    signal saved()

    function close(): void {
        if (modified && !closeConfirmed) {
            unsavedDialog.open();
        } else {
            Kirigami.PageStack.closeDialog();
        }
    }

    title: KI18n.i18nc("@title:window", "Editing %1", file.split("/").pop())
    padding: 0

    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false

    Component.onCompleted: {
        editor.load();
        if (isOverride) {
            original.load();
        }
        textArea.cursorPosition = 0;
        textArea.forceActiveFocus();
    }

    Editor {
        id: editor

        file: root.editedFile
        userUnit: root.userUnit
        isOverride: root.isOverride

        onSaved: {
            root.saved();
            root.closeConfirmed = true;
            root.close();
        }
    }

    // Also covers Escape and the close button of the window
    Connections {
        target: root.Window.window

        function onClosing(event: var): void {
            if (root.modified && !root.closeConfirmed) {
                event.accepted = false;
                unsavedDialog.open();
            }
        }
    }

    Editor {
        id: original
        file: root.file
    }

    SyntaxHighlighting.SyntaxHighlighter {
        textEdit: originalTextArea
        repository: SyntaxHighlighting.Repository
        definition: "systemd unit"
    }

    SyntaxHighlighting.SyntaxHighlighter {
        textEdit: textArea
        repository: SyntaxHighlighting.Repository
        definition: root.file.endsWith(".conf") ? "INI Files" : "systemd unit"
    }

    Shortcut {
        sequences: [StandardKey.Save]
        enabled: saveButton.enabled
        onActivated: saveButton.clicked()
    }

    header: Kirigami.InlineMessage {
        position: Kirigami.InlineMessage.Position.Header
        type: Kirigami.MessageType.Error
        text: editor.errorMessage || original.errorMessage
        visible: text.length > 0
    }

    Controls.SplitView {
        anchors.fill: parent
        orientation: Qt.Vertical

        ColumnLayout {
            spacing: 0

            Controls.SplitView.fillHeight: !root.isOverride
            Controls.SplitView.preferredHeight: root.height * 0.4
            Controls.SplitView.minimumHeight: Kirigami.Units.gridUnit * 6

            Kirigami.ListSectionHeader {
                Layout.fillWidth: true
                visible: root.isOverride
                text: KI18n.i18nc("@title:group", "Your changes: %1", root.overrideFile)
            }

            Controls.ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: availableWidth

                Controls.TextArea {
                    id: textArea

                    text: editor.contents
                    placeholderText: root.isOverride ? KI18n.i18nc("@info:placeholder", "Only add the settings you want to change, below their section name, for example [Service].") : ""
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.Wrap
                    font: Kirigami.Theme.fixedWidthFont
                    readOnly: !editor.loaded || editor.saving
                    background: null

                    Accessible.name: root.title
                }
            }
        }

        ColumnLayout {
            spacing: 0
            visible: root.isOverride

            Controls.SplitView.fillHeight: root.isOverride
            Controls.SplitView.minimumHeight: Kirigami.Units.gridUnit * 6

            Kirigami.ListSectionHeader {
                id: originalHeader
                Layout.fillWidth: true
                text: KI18n.i18nc("@title:group", "Original (read-only): %1", root.file)
            }

            Controls.ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: availableWidth

                Controls.TextArea {
                    id: originalTextArea

                    text: original.contents
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.Wrap
                    font: Kirigami.Theme.fixedWidthFont
                    readOnly: true
                    background: null

                    Accessible.name: originalHeader.text
                }
            }
        }
    }

    Components.MessageDialog {
        id: unsavedDialog
        dialogType: Components.MessageDialog.Warning
        title: KI18n.i18nc("@title:window", "Unsaved Changes")
        subtitle: KI18n.i18nc("@info", "Do you want to save your changes to %1?", root.editedFile)
        standardButtons: Controls.Dialog.Save | Controls.Dialog.Discard | Controls.Dialog.Cancel
        onAccepted: editor.save(textArea.text, root.Window.window)
        onDiscarded: {
            unsavedDialog.close();
            root.closeConfirmed = true;
            root.close();
        }
    }

    Components.MessageDialog {
        id: revertDialog
        dialogType: Components.MessageDialog.Warning
        title: KI18n.i18nc("@title:window", "Revert to Original")
        subtitle: KI18n.i18nc("@info", "This deletes your changes in %1.", root.overrideFile)
        standardButtons: Controls.Dialog.Ok | Controls.Dialog.Cancel
        onAboutToShow: {
            const button = standardButton(Controls.Dialog.Ok);
            button.text = KI18n.i18nc("@action:button", "Revert");
            button.icon.name = "edit-undo-symbolic";
        }
        onAccepted: editor.save("", root.Window.window)
    }

    footer: Controls.ToolBar {
        position: Controls.ToolBar.Footer

        contentItem: Controls.DialogButtonBox {
            padding: 0
            background: null

            Controls.Button {
                text: KI18n.i18nc("@action:button", "Revert to Original…")
                icon.name: "edit-undo-symbolic"
                visible: root.isOverride && editor.contents.length > 0
                enabled: !editor.saving
                onClicked: revertDialog.open()
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.ResetRole
            }

            Controls.Button {
                id: saveButton
                text: KI18n.i18nc("@action:button", "Save")
                icon.name: "document-save-symbolic"
                enabled: root.modified && !editor.saving
                onClicked: editor.save(textArea.text, root.Window.window)
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.ApplyRole
            }

            Controls.Button {
                text: KI18n.i18nc("@action:button", "Cancel")
                icon.name: "dialog-cancel-symbolic"
                enabled: !editor.saving
                onClicked: root.close()
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.RejectRole
            }
        }
    }
}
