// SPDX-FileCopyrightText: 2016 Ragnar Thomsen <rthomsen6@gmail.com>
// SPDX-FileCopyrightText: 2025 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef UNITMODEL_H
#define UNITMODEL_H

#include "systemdunit.h"
#include "unitobject.h"

#include <QAbstractTableModel>
#include <QDBusConnection>
#include <QDBusContext>
#include <QPointer>
#include <QTimer>
#include <optional>
#include <qqmlintegration.h>

class OrgFreedesktopSystemd1ManagerInterface;

class UnitModel : public QAbstractTableModel, protected QDBusContext
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Type type READ type WRITE setType NOTIFY typeChanged)
    Q_PROPERTY(int activeUnitsCount READ activeUnitsCount NOTIFY stateCountsChanged)
    Q_PROPERTY(int failedUnitsCount READ failedUnitsCount NOTIFY stateCountsChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY unitsRefreshed)

public:
    enum Type {
        Unknown,
        SystemUnits,
        UserUnits,
    };
    Q_ENUM(Type);

    enum ExtraRoles {
        ColorRole = Qt::UserRole + 1,
        IconNameRole,
        UnitPathRole,
    };
    Q_ENUM(ExtraRoles);

    enum Columns {
        UnitColumn,
        LoadStateColumn,
        ActiveStateColumn,
        UnitStateColumn,
        DescriptionColumn
    };

    explicit UnitModel(QObject *parent = nullptr);
    explicit UnitModel(QString userBusPath, QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    const QList<SystemdUnit> &unitsConst() const;
    QList<SystemdUnit> units() const;

    Type type() const;
    void setType(Type type);

    QDBusConnection connection() const;

    int activeUnitsCount() const;
    int failedUnitsCount() const;
    bool loading() const;

    /// Caller take ownership of the returned UnitObject
    Q_INVOKABLE UnitObject *unitObject(int row);

    Q_INVOKABLE void refreshServiceStatus(const QString &unit);
    Q_INVOKABLE void restartService(const QString &unit);
    Q_INVOKABLE void copyLog(const QString &text) const;
    /// Reads the last log entries in the background and emits logFetched
    Q_INVOKABLE void fetchLog(const QString &unit);
    Q_INVOKABLE QString unitFile(int row) const;
    Q_INVOKABLE QString unitFileStatus(int row) const;
    /// The drop-in to edit instead of the unit file, or an empty string if the unit file belongs to the administrator or user
    Q_INVOKABLE QString overrideFile(int row) const;

public Q_SLOTS:
    void executeUnitAction(int row, const QString &method);
    void slotRefreshUnitsList();

Q_SIGNALS:
    void serviceStatusChanged(const QString &unit, const QVariantMap &status);
    void logFetched(const QString &unit, const QStringList &entries);
    void actionFeedback(const QString &message);
    void typeChanged();
    void unitsRefreshed();
    void stateCountsChanged();
    void loadingChanged();
    void errorOccurred(const QString &message);

private:
    void setUnits(const QList<SystemdUnit> &units);
    void slotUnitFilesChanged();
    void invalidateUnitFiles();
    Q_SLOT void slotPropertiesChanged(const QString &iface, const QVariantMap &changedProps, const QStringList &invalidatedProps);
    void slotReloading(bool status);
    void slotUnitNew(const QString &id, const QDBusObjectPath &unit);
    void slotUnitRemoved(const QString &id, const QDBusObjectPath &unit);

    QDBusConnection m_connection;
    QTimer *const m_refreshTimer;
    QTimer *const m_periodicalRefreshTimer;
    QVector<SystemdUnit> m_units;
    QString m_userBus;
    Type m_type = Unknown;
    OrgFreedesktopSystemd1ManagerInterface *m_managerIface = nullptr;
    QPointer<UnitObject> m_selectedUnit;
    /// Reset when systemd reports that the unit files changed
    std::optional<QList<UnitFile>> m_unitFiles;
    int m_unitFilesRevision = 0;
    bool m_loading = true;
    bool m_refreshing = false;
    bool m_refreshAgain = false;
};

#endif // UNITMODEL_H
