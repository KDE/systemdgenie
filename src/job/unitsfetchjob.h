// SPDX-FileCopyrightText: 2025 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "systemd_manager_interface.h"
#include "systemdunit.h"
#include <KJob>
#include <optional>

class UnitsFetchJob : public KJob
{
    Q_OBJECT

public:
    /// Listing the unit files blocks systemd for seconds, so pass the known @p unitFiles unless they changed.
    explicit UnitsFetchJob(OrgFreedesktopSystemd1ManagerInterface *systemdManagerInterface,
                           const std::optional<QList<UnitFile>> &unitFiles,
                           QObject *parent = nullptr);

    void start() override;

    QVector<SystemdUnit> units() const;
    QList<UnitFile> unitFiles() const;

private:
    void slotListUnitsFinished(QDBusPendingCallWatcher *call);
    void slotListUnitFilesFinished(QDBusPendingCallWatcher *call);

    void mergeUnitFiles();

    QVector<SystemdUnit> m_units;
    std::optional<QList<UnitFile>> m_unitFiles;
    OrgFreedesktopSystemd1ManagerInterface *const m_systemdManagerInterface;
};
