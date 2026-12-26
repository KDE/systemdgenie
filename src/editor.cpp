// SPDX-FileCopyrightText: 2025 Thomas Duckworth <tduck@filotimoproject.org>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "editor.h"

#include <KAuth/Action>
#include <KAuth/ExecuteJob>
#include <KLocalizedString>
#include <QFile>
#include <QSaveFile>

Editor::Editor(QObject *parent)
    : QObject(parent)
{
}

void Editor::load(const QString &file)
{
    QFile input(file);
    if (!input.open(QIODevice::ReadOnly | QIODevice::Text)) {
        Q_EMIT errorOccurred(i18n("Unable to open %1: %2", file, input.errorString()));
        return;
    }
    const auto contents = input.readAll();
    if (input.error() != QFileDevice::NoError) {
        Q_EMIT errorOccurred(i18n("Unable to read %1: %2", file, input.errorString()));
        return;
    }
    Q_EMIT loaded(QString::fromUtf8(contents));
}

void Editor::saveUserUnit(const QString &file, const QString &contents)
{
    QSaveFile output(file);
    const auto bytes = contents.toUtf8();
    if (!output.open(QIODevice::WriteOnly) || output.write(bytes) != bytes.size() || !output.commit()) {
        Q_EMIT errorOccurred(i18n("Unable to save %1: %2", file, output.errorString()));
        return;
    }
    Q_EMIT saved();
}

void Editor::save(const QString &file, const QString &contents, QWindow *parentWindow)
{
    KAuth::Action action(QStringLiteral("org.kde.kcontrol.systemdgenie.saveunitfile"));
    action.setHelperId(QStringLiteral("org.kde.kcontrol.systemdgenie"));
    action.setParentWindow(parentWindow);
    action.setArguments({{QStringLiteral("file"), file}, {QStringLiteral("contents"), contents}});

    auto job = action.execute();
    connect(job, &KJob::result, this, [this, file](KJob *result) {
        if (result->error()) {
            Q_EMIT errorOccurred(i18n("Unable to save %1: %2", file, result->errorString()));
            return;
        }
        Q_EMIT saved();
    });
    job->start();
}

#include "moc_editor.cpp"
