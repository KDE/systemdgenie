// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QDBusConnection>
#include <QObject>
#include <QVariantMap>
#include <qqmlregistration.h>

/// Cached properties of a systemd unit, fetched without blocking the UI.
class UnitObject : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(UnitInterface)
    QML_UNCREATABLE("Provided by UnitModel")

    Q_PROPERTY(QString Id READ id CONSTANT)
    Q_PROPERTY(QString Description READ description NOTIFY changed)
    Q_PROPERTY(QString ActiveState READ activeState NOTIFY changed)
    Q_PROPERTY(QString UnitFileState READ unitFileState NOTIFY changed)
    Q_PROPERTY(QString FragmentPath READ fragmentPath NOTIFY changed)
    Q_PROPERTY(QString SourcePath READ sourcePath NOTIFY changed)
    Q_PROPERTY(qulonglong ActiveEnterTimestamp READ activeEnterTimestamp NOTIFY changed)
    Q_PROPERTY(qulonglong InactiveEnterTimestamp READ inactiveEnterTimestamp NOTIFY changed)
    Q_PROPERTY(bool CanStart READ canStart NOTIFY changed)
    Q_PROPERTY(bool CanStop READ canStop NOTIFY changed)
    Q_PROPERTY(bool CanRestart READ canRestart NOTIFY changed)
    Q_PROPERTY(bool CanReload READ canReload NOTIFY changed)

public:
    /// @p properties are the values already known, shown until the others are fetched
    UnitObject(const QString &id, const QString &path, const QDBusConnection &connection, const QVariantMap &properties);

    [[nodiscard]] QString path() const;
    [[nodiscard]] QString id() const;
    [[nodiscard]] QString description() const;
    [[nodiscard]] QString activeState() const;
    [[nodiscard]] QString unitFileState() const;
    [[nodiscard]] QString fragmentPath() const;
    [[nodiscard]] QString sourcePath() const;
    [[nodiscard]] qulonglong activeEnterTimestamp() const;
    [[nodiscard]] qulonglong inactiveEnterTimestamp() const;
    [[nodiscard]] bool canStart() const;
    [[nodiscard]] bool canStop() const;
    [[nodiscard]] bool canRestart() const;
    [[nodiscard]] bool canReload() const;

    void reload();
    void update(const QVariantMap &properties);

Q_SIGNALS:
    void changed();

private:
    const QString m_id;
    const QString m_path;
    QDBusConnection m_connection;
    QVariantMap m_properties;
};
