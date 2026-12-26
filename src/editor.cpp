// SPDX-FileCopyrightText: 2025 Thomas Duckworth <tduck@filotimoproject.org>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "editor.h"
#include "unitfile.h"

#include <KAuth/Action>
#include <KAuth/ExecuteJob>
#include <KLocalizedString>

#include <QFile>

using namespace Qt::StringLiterals;

Editor::Editor(QObject *parent)
    : QObject(parent)
{
}

QString Editor::contents() const
{
    return m_contents;
}

bool Editor::loaded() const
{
    return m_loaded;
}

bool Editor::saving() const
{
    return m_saving;
}

QString Editor::errorMessage() const
{
    return m_errorMessage;
}

void Editor::setSaving(bool saving)
{
    if (m_saving == saving) {
        return;
    }
    m_saving = saving;
    Q_EMIT savingChanged();
}

void Editor::setErrorMessage(const QString &errorMessage)
{
    if (m_errorMessage == errorMessage) {
        return;
    }
    m_errorMessage = errorMessage;
    Q_EMIT errorMessageChanged();
}

void Editor::load()
{
    QFile file(m_file);
    if (m_isOverride && !file.exists()) {
        m_loaded = true;
        Q_EMIT contentsChanged();
        return;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        setErrorMessage(i18n("Unable to open %1: %2", m_file, file.errorString()));
        return;
    }
    const QByteArray data = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        setErrorMessage(i18n("Unable to read %1: %2", m_file, file.errorString()));
        return;
    }

    m_contents = QString::fromUtf8(data);
    m_loaded = true;
    Q_EMIT contentsChanged();
}

void Editor::save(const QString &contents, QWindow *parentWindow)
{
    if (!m_loaded || m_saving) {
        return;
    }
    setErrorMessage({});

    if (m_userUnit) {
        const QString error = m_isOverride ? UnitFileUtils::writeOverride(m_file, contents) : UnitFileUtils::write(m_file, contents);
        if (!error.isEmpty()) {
            setErrorMessage(i18n("Unable to save %1: %2", m_file, error));
            return;
        }
        Q_EMIT saved();
        return;
    }

    KAuth::Action action(u"org.kde.kcontrol.systemdgenie.saveunitfile"_s);
    action.setHelperId(u"org.kde.kcontrol.systemdgenie"_s);
    action.setParentWindow(parentWindow);
    action.setArguments({{u"file"_s, m_file}, {u"contents"_s, contents}});

    setSaving(true);
    auto job = action.execute();
    connect(job, &KJob::result, this, [this](KJob *job) {
        setSaving(false);
        if (job->error()) {
            setErrorMessage(i18n("Unable to save %1: %2", m_file, job->errorString()));
            return;
        }
        Q_EMIT saved();
    });
    job->start();
}

#include "moc_editor.cpp"
