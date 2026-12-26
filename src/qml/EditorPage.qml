// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.syntaxhighlighting as SyntaxHighlighting
import org.kde.systemdgenie

FormCard.FormCardPage {
    id: root

    required property string file
    property bool userUnit: false

    readonly property bool modified: editor.loaded && textArea.text !== editor.contents

    signal saved()

    title: i18nc("@title:window", "Editing %1", file.split("/").pop())

    Component.onCompleted: {
        editor.load();
        textArea.cursorPosition = 0;
        textArea.forceActiveFocus();
    }

    Editor {
        id: editor

        file: root.file
        userUnit: root.userUnit

        onSaved: {
            root.saved();
            root.Kirigami.PageStack.closeDialog();
        }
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
        text: editor.errorMessage
        visible: text.length > 0
    }

    FormCard.FormHeader {
        id: pathHeader
        title: root.file
    }

    FormCard.FormCard {
        id: card

        Layout.preferredHeight: Math.max(Kirigami.Units.gridUnit * 8,
            root.flickable.height - pathHeader.height - root.topPadding - root.bottomPadding)

        Controls.ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true

            Controls.TextArea {
                id: textArea

                text: editor.contents
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                font: Kirigami.Theme.fixedWidthFont
                readOnly: !editor.loaded || editor.saving
                background: null

                Accessible.name: root.title
            }
        }
    }

    footer: Controls.ToolBar {
        position: Controls.ToolBar.Footer

        contentItem: Controls.DialogButtonBox {
            padding: 0
            background: null

            Controls.Button {
                id: saveButton
                text: i18nc("@action:button", "Save")
                icon.name: "document-save-symbolic"
                enabled: root.modified && !editor.saving
                onClicked: editor.save(textArea.text, root.Window.window)
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.ApplyRole
            }

            Controls.Button {
                text: i18nc("@action:button", "Cancel")
                icon.name: "dialog-cancel-symbolic"
                enabled: !editor.saving
                onClicked: root.Kirigami.PageStack.closeDialog()
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.RejectRole
            }
        }
    }
}
