// SPDX-FileCopyrightText: 2016 Ragnar Thomsen <rthomsen6@gmail.com>                     *
// SPDX-FileCopyrightText: 2025 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "unitsfetchjob.h"

#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QFileInfo>
#include <QHash>

UnitsFetchJob::UnitsFetchJob(OrgFreedesktopSystemd1ManagerInterface *systemdManagerInterface, const std::optional<QList<UnitFile>> &unitFiles, QObject *parent)
    : KJob(parent)
    , m_unitFiles(unitFiles)
    , m_systemdManagerInterface(systemdManagerInterface)
{
    Q_ASSERT(systemdManagerInterface);
}

void UnitsFetchJob::start()
{
    auto reply = m_systemdManagerInterface->ListUnits();
    QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(reply, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, &UnitsFetchJob::slotListUnitsFinished);
}

void UnitsFetchJob::slotListUnitsFinished(QDBusPendingCallWatcher *call)
{
    QDBusPendingReply<QList<SystemdUnit>> reply = *call;
    if (reply.isError()) {
        setErrorText(reply.error().message());
        setError(KJob::UserDefinedError);
        Q_EMIT emitResult();
        call->deleteLater();
        return;
    } else {
        m_units = reply.value();
    }
    call->deleteLater();

    if (m_unitFiles) {
        mergeUnitFiles();
        Q_EMIT emitResult();
        return;
    }

    auto replyFile = m_systemdManagerInterface->ListUnitFiles();
    QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(replyFile, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, &UnitsFetchJob::slotListUnitFilesFinished);
}

void UnitsFetchJob::slotListUnitFilesFinished(QDBusPendingCallWatcher *call)
{
    QDBusPendingReply<QList<UnitFile>> reply = *call;
    if (reply.isError()) {
        qWarning() << "Error fetching units from dbus" << reply.error();
        setErrorText(reply.error().message());
        setError(KJob::UserDefinedError);
        Q_EMIT emitResult();
        call->deleteLater();
        return;
    }

    call->deleteLater();

    m_unitFiles = reply.value();
    mergeUnitFiles();
    Q_EMIT emitResult();
}

void UnitsFetchJob::mergeUnitFiles()
{
    QHash<QString, qsizetype> rows;
    rows.reserve(m_units.size());
    for (qsizetype i = 0; i < m_units.size(); ++i) {
        rows.insert(m_units[i].id, i);
    }

    for (const auto &unitFile : std::as_const(*m_unitFiles)) {
        const QString id = unitFile.name.section(QLatin1Char('/'), -1);
        const auto row = rows.constFind(id);
        if (row != rows.cend()) {
            // The unit was already in the list, add unit file and its status
            m_units[*row].unit_file = unitFile.name;
            m_units[*row].unit_file_status = unitFile.status;
        } else if (const QFileInfo info(unitFile.name); info.exists() && !info.isSymLink()) {
            // Unit not in the list, add it. Transient units might be gone already.
            SystemdUnit unit;
            unit.id = id;
            unit.load_state = QStringLiteral("unloaded");
            unit.active_state = QLatin1Char('-');
            unit.sub_state = QLatin1Char('-');
            unit.unit_file = unitFile.name;
            unit.unit_file_status = unitFile.status;
            rows.insert(id, m_units.size());
            m_units.append(unit);
        }
    }
}

QList<UnitFile> UnitsFetchJob::unitFiles() const
{
    return m_unitFiles.value_or(QList<UnitFile>{});
}

QList<SystemdUnit> UnitsFetchJob::units() const
{
    return m_units;
}

#include "moc_unitsfetchjob.cpp"
