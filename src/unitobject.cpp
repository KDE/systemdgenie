// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "unitobject.h"

#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

using namespace Qt::StringLiterals;

UnitObject::UnitObject(const QString &id, const QString &path, const QDBusConnection &connection, const QVariantMap &properties)
    : m_id(id)
    , m_path(path)
    , m_connection(connection)
    , m_properties(properties)
{
    reload();
}

void UnitObject::reload()
{
    auto message = QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, m_path, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    message << u"org.freedesktop.systemd1.Unit"_s;
    auto watcher = new QDBusPendingCallWatcher(m_connection.asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *call;
        if (reply.isError()) {
            qWarning() << "Unable to read" << m_id << reply.error().message();
            return;
        }
        update(reply.value());
    });
}

void UnitObject::update(const QVariantMap &properties)
{
    m_properties.insert(properties);
    Q_EMIT changed();
}

QString UnitObject::path() const
{
    return m_path;
}

QString UnitObject::id() const
{
    return m_id;
}

QString UnitObject::description() const
{
    return m_properties.value(u"Description"_s).toString();
}

QString UnitObject::activeState() const
{
    return m_properties.value(u"ActiveState"_s).toString();
}

QString UnitObject::unitFileState() const
{
    return m_properties.value(u"UnitFileState"_s).toString();
}

QString UnitObject::fragmentPath() const
{
    return m_properties.value(u"FragmentPath"_s).toString();
}

QString UnitObject::sourcePath() const
{
    return m_properties.value(u"SourcePath"_s).toString();
}

qulonglong UnitObject::activeEnterTimestamp() const
{
    return m_properties.value(u"ActiveEnterTimestamp"_s).toULongLong();
}

qulonglong UnitObject::inactiveEnterTimestamp() const
{
    return m_properties.value(u"InactiveEnterTimestamp"_s).toULongLong();
}

bool UnitObject::canStart() const
{
    return m_properties.value(u"CanStart"_s).toBool();
}

bool UnitObject::canStop() const
{
    return m_properties.value(u"CanStop"_s).toBool();
}

bool UnitObject::canRestart() const
{
    return m_properties.value(u"CanRestart"_s).toBool();
}

bool UnitObject::canReload() const
{
    return m_properties.value(u"CanReload"_s).toBool();
}

#include "moc_unitobject.cpp"
