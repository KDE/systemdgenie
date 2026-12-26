// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "unitfile.h"

#include <QDir>
#include <QFileInfo>
#include <QSaveFile>

#include <cerrno>

QString UnitFileUtils::write(const QString &path, const QString &contents)
{
    const bool isNew = !QFileInfo::exists(path);
    const QByteArray data = contents.toUtf8();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return file.errorString();
    }
    if (isNew) {
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
    }
    if (file.write(data) != data.size() || !file.commit()) {
        return file.errorString();
    }
    return {};
}

QString UnitFileUtils::writeOverride(const QString &path, const QString &contents)
{
    const QString directory = QFileInfo(path).path();

    if (contents.trimmed().isEmpty()) {
        QFile file(path);
        if (file.exists() && !file.remove()) {
            return file.errorString();
        }
        // Only succeeds when there are no other drop-ins
        QDir().rmdir(directory);
        return {};
    }

    if (!QFileInfo(directory).isDir() && !QDir().mkpath(directory)) {
        return qt_error_string(errno);
    }
    return write(path, contents.endsWith(QLatin1Char('\n')) ? contents : contents + QLatin1Char('\n'));
}
