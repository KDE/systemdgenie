// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.systemdgenie

FormCard.FormCardPage {
    id: root

    required property string file
    required property bool userUnit
    property bool saving: false
    property bool loaded: false
    property string originalText: ""
    property string errorMessage: ""
    signal saved()

    title: i18nc("@title:window", "Editing %1", file.split("/").pop())

    function save(): void {
        if (!saveAction.enabled) {
            return;
        }
        errorMessage = "";
        saving = true;
        if (userUnit) {
            editor.saveUserUnit(file, textArea.text);
        } else {
            editor.save(file, textArea.text, root.Controls.ApplicationWindow.window);
        }
    }

    actions: [
        Kirigami.Action {
            id: saveAction
            text: i18nc("@action:button", "Save")
            icon.name: "document-save"
            shortcut: StandardKey.Save
            enabled: root.loaded && !root.saving && textArea.text !== root.originalText
            onTriggered: root.save()
        },
        Kirigami.Action {
            text: i18nc("@action:button", "Cancel")
            icon.name: "dialog-cancel"
            enabled: !root.saving
            onTriggered: root.Kirigami.PageStack.closeDialog()
        }
    ]

    Editor {
        id: editor
        onLoaded: contents => {
            textArea.text = contents;
            root.originalText = textArea.text;
            root.loaded = true;
            textArea.forceActiveFocus();
        }
        onSaved: {
            root.saved();
            root.Kirigami.PageStack.closeDialog();
        }
        onErrorOccurred: error => {
            root.saving = false;
            root.errorMessage = error;
        }
    }

    Component.onCompleted: editor.load(file)

    FormCard.FormCard {
        FormCard.FormTextDelegate {
            id: pathDelegate
            text: root.file
        }

        Kirigami.InlineMessage {
            id: errorBanner
            Layout.fillWidth: true
            type: Kirigami.MessageType.Error
            visible: root.errorMessage.length > 0
            text: root.errorMessage
        }

        FormCard.FormDelegateSeparator {}

        Controls.ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(Kirigami.Units.gridUnit * 8,
                root.height - pathDelegate.height - errorBanner.height - Kirigami.Units.gridUnit * 2)
            contentWidth: availableWidth

            Controls.TextArea {
                id: textArea
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                font.family: "monospace"
                selectByMouse: true
                readOnly: !root.loaded || root.saving
            }
        }
    }
}
