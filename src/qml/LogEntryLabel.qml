// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

Controls.Label {
    required property string time
    required property string message
    required property int priority

    text: `${time}: ${message}`
    textFormat: Text.PlainText
    wrapMode: Text.Wrap
    // Syslog levels: 3 and below are errors, 4 is a warning and 7 is debug output
    color: {
        if (priority <= 3) {
            return Kirigami.Theme.negativeTextColor;
        }
        if (priority === 4) {
            return Kirigami.Theme.neutralTextColor;
        }
        return priority === 7 ? Kirigami.Theme.disabledTextColor : Kirigami.Theme.textColor;
    }
}
