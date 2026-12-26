// SPDX-FileCopyrightText: 2016 Ragnar Thomsen <rthomsen6@gmail.com>
// SPDX-FileCopyrightText: 2025 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "unitmodel.h"

#include <KColorScheme>
#include <KLocalizedString>

#include <KAuth/ExecuteJob>
#include <QColor>
#include <QIcon>
#include <QSet>
#include <QStandardPaths>

#include <unistd.h>

#include "job/unitsfetchjob.h"
#include "systemd_manager_interface.h"

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

UnitModel::UnitModel(QObject *parent)
    : QAbstractTableModel(parent)
    , m_connection(QDBusConnection::systemBus())
    , m_refreshTimer(new QTimer(this))
    , m_periodicalRefreshTimer(new QTimer(this))
{
    m_refreshTimer->setInterval(1s);
    m_refreshTimer->setSingleShot(true);
    connect(m_refreshTimer, &QTimer::timeout, this, [this]() {
        qDebug() << "Scheduled refresh of units list";
        slotRefreshUnitsList();
    });
    m_periodicalRefreshTimer->setInterval(1min);
    m_periodicalRefreshTimer->setSingleShot(false);
    connect(m_periodicalRefreshTimer, &QTimer::timeout, this, [this]() {
        qDebug() << "Periodical refresh of units list";
        m_refreshTimer->start();
    });
    m_periodicalRefreshTimer->start();
}

const QList<SystemdUnit> &UnitModel::unitsConst() const
{
    return m_units;
}

QList<SystemdUnit> UnitModel::units() const
{
    return m_units;
}

void UnitModel::setUnits(const QList<SystemdUnit> &units)
{
    if (m_units.isEmpty()) {
        beginResetModel();
        m_units = units;
        endResetModel();
    } else {
        QSet<QString> newIds;
        newIds.reserve(units.size());
        for (const auto &unit : units) {
            newIds.insert(unit.id);
        }
        for (int row = m_units.size() - 1; row >= 0; --row) {
            if (!newIds.contains(m_units[row].id)) {
                beginRemoveRows({}, row, row);
                m_units.removeAt(row);
                endRemoveRows();
            }
        }

        QHash<QString, int> rows;
        rows.reserve(m_units.size());
        for (int row = 0; row < m_units.size(); ++row) {
            rows.insert(m_units[row].id, row);
        }
        for (const auto &unit : units) {
            const auto it = rows.constFind(unit.id);
            if (it == rows.cend()) {
                const int row = m_units.size();
                beginInsertRows({}, row, row);
                m_units << unit;
                endInsertRows();
                rows.insert(unit.id, row);
            } else if (m_units[*it].update(unit)) {
                Q_EMIT dataChanged(index(*it, 0), index(*it, columnCount() - 1), {});
            }
        }
    }

    Q_EMIT stateCountsChanged();
    Q_EMIT unitsRefreshed();
}

int UnitModel::rowCount(const QModelIndex &) const
{
    return m_units.size();
}

int UnitModel::columnCount(const QModelIndex &) const
{
    return 5;
}

QVariant UnitModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section == UnitColumn) {
        return i18n("Unit");
    } else if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section == LoadStateColumn) {
        return i18n("Load State");
    } else if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section == ActiveStateColumn) {
        return i18n("Active State");
    } else if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section == UnitStateColumn) {
        return i18n("Unit State");
    } else if (orientation == Qt::Horizontal && role == Qt::DisplayRole && section == DescriptionColumn) {
        return i18n("Description");
    }
    return QVariant();
}

QHash<int, QByteArray> UnitModel::roleNames() const
{
    return {
        {Qt::DisplayRole, "displayName"},
        {IconNameRole, "iconName"},
        {ColorRole, "textColor"},
        {UnitPathRole, "unitPath"},
    };
}

QVariant UnitModel::data(const QModelIndex &index, int role) const
{
    Q_ASSERT(checkIndex(index, QAbstractItemModel::CheckIndexOption::IndexIsValid));

    const auto &unit = m_units.at(index.row());

    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case UnitColumn:
            return unit.id;
        case LoadStateColumn:
            return unit.load_state;
        case ActiveStateColumn:
            return unit.active_state;
        case UnitStateColumn:
            return unit.sub_state;
        case DescriptionColumn:
            return unit.description;
        default:
            return {};
        }
    case UnitPathRole:
        // Transient units vanish when stopped and masked units have nothing to edit
        if (unit.unit_file.contains("/transient/"_L1) || unit.unit_file_status.startsWith("masked"_L1)) {
            return QString();
        }
        return unit.unit_file;
    case Qt::ForegroundRole: {
        const KColorScheme scheme(QPalette::Normal);
        if (unit.active_state == QLatin1String("active"))
            return scheme.foreground(KColorScheme::PositiveText);
        else if (unit.active_state == QLatin1String("failed"))
            return scheme.foreground(KColorScheme::NegativeText);
        else if (unit.active_state == QLatin1String("-"))
            return scheme.foreground(KColorScheme::InactiveText);
        return QVariant();
    }
    case ColorRole: {
        const KColorScheme scheme(QPalette::Normal);
        if (unit.active_state == QLatin1String("active"))
            return scheme.foreground(KColorScheme::PositiveText).color();
        else if (unit.active_state == QLatin1String("failed"))
            return scheme.foreground(KColorScheme::NegativeText).color();
        else if (unit.active_state == QLatin1String("-"))
            return scheme.foreground(KColorScheme::InactiveText).color();
        return scheme.foreground(KColorScheme::NormalText).color();
    }
    case Qt::DecorationRole:
        if (index.column() == 0) {
            if (unit.active_state == QLatin1String("active")) {
                return QIcon::fromTheme(QStringLiteral("emblem-success"));
            } else if (unit.active_state == QLatin1String("inactive")) {
                return QIcon::fromTheme(QStringLiteral("emblem-pause"));
            } else if (unit.active_state == QLatin1String("failed")) {
                return QIcon::fromTheme(QStringLiteral("emblem-error"));
            } else if (unit.active_state == QLatin1String("-")) {
                return QIcon::fromTheme(QStringLiteral("emblem-unavailable"));
            }
            return QVariant();
        }
    case IconNameRole:
        if (index.column() == 0) {
            if (unit.active_state == QLatin1String("active")) {
                return QStringLiteral("emblem-success");
            } else if (unit.active_state == QLatin1String("inactive")) {
                return QStringLiteral("emblem-pause");
            } else if (unit.active_state == QLatin1String("failed")) {
                return QStringLiteral("emblem-error");
            } else if (unit.active_state == QLatin1String("-")) {
                return QStringLiteral("emblem-unavailable");
            }
            return QString{};
        } else {
            return QString{};
        }
    default:
        return QVariant();
    }
}

void UnitModel::restartService(const QString &unit)
{
    const auto it = std::ranges::find(m_units, unit, &SystemdUnit::id);
    if (it != m_units.cend()) {
        executeUnitAction(it - m_units.begin(), u"RestartUnit"_s);
    }
}

void UnitModel::refreshServiceStatus(const QString &unit)
{
    const auto it = std::ranges::find(m_units, unit, &SystemdUnit::id);
    if (it == m_units.cend() || it->unit_path.path().isEmpty() || !unit.endsWith(".service"_L1)) {
        return;
    }
    auto message = QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, it->unit_path.path(), u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    message << u"org.freedesktop.systemd1.Service"_s;
    auto watcher = new QDBusPendingCallWatcher(m_connection.asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, unit](QDBusPendingCallWatcher *call) {
        const QDBusPendingReply<QVariantMap> reply = *call;
        call->deleteLater();
        if (reply.isError()) {
            Q_EMIT errorOccurred(i18n("Unable to read %1: %2", unit, reply.error().message()));
            return;
        }
        Q_EMIT serviceStatusChanged(unit, reply.value());
    });
}

static QString progressText(const QString &method, const QString &unit)
{
    if (method == "StartUnit"_L1) {
        return i18nc("@info", "Starting %1…", unit);
    }
    if (method == "StopUnit"_L1) {
        return i18nc("@info", "Stopping %1…", unit);
    }
    if (method == "RestartUnit"_L1) {
        return i18nc("@info", "Restarting %1…", unit);
    }
    if (method == "ReloadUnit"_L1) {
        return i18nc("@info", "Reloading %1…", unit);
    }
    if (method == "EnableUnitFiles"_L1) {
        return i18nc("@info", "Enabling %1…", unit);
    }
    if (method == "DisableUnitFiles"_L1) {
        return i18nc("@info", "Disabling %1…", unit);
    }
    if (method == "MaskUnitFiles"_L1) {
        return i18nc("@info", "Masking %1…", unit);
    }
    if (method == "UnmaskUnitFiles"_L1) {
        return i18nc("@info", "Unmasking %1…", unit);
    }
    Q_UNREACHABLE_RETURN({});
}

static QString successText(const QString &method, const QString &unit)
{
    if (method == "StartUnit"_L1) {
        return i18nc("@info", "%1 started", unit);
    }
    if (method == "StopUnit"_L1) {
        return i18nc("@info", "%1 stopped", unit);
    }
    if (method == "RestartUnit"_L1) {
        return i18nc("@info", "%1 restarted", unit);
    }
    if (method == "ReloadUnit"_L1) {
        return i18nc("@info", "%1 reloaded", unit);
    }
    if (method == "EnableUnitFiles"_L1) {
        return i18nc("@info", "%1 enabled", unit);
    }
    if (method == "DisableUnitFiles"_L1) {
        return i18nc("@info", "%1 disabled", unit);
    }
    if (method == "MaskUnitFiles"_L1) {
        return i18nc("@info", "%1 masked", unit);
    }
    if (method == "UnmaskUnitFiles"_L1) {
        return i18nc("@info", "%1 unmasked", unit);
    }
    Q_UNREACHABLE_RETURN({});
}

static QString failureText(const QString &method, const QString &unit)
{
    if (method == "StartUnit"_L1) {
        return i18nc("@info", "Unable to start %1", unit);
    }
    if (method == "StopUnit"_L1) {
        return i18nc("@info", "Unable to stop %1", unit);
    }
    if (method == "RestartUnit"_L1) {
        return i18nc("@info", "Unable to restart %1", unit);
    }
    if (method == "ReloadUnit"_L1) {
        return i18nc("@info", "Unable to reload %1", unit);
    }
    if (method == "EnableUnitFiles"_L1) {
        return i18nc("@info", "Unable to enable %1", unit);
    }
    if (method == "DisableUnitFiles"_L1) {
        return i18nc("@info", "Unable to disable %1", unit);
    }
    if (method == "MaskUnitFiles"_L1) {
        return i18nc("@info", "Unable to mask %1", unit);
    }
    if (method == "UnmaskUnitFiles"_L1) {
        return i18nc("@info", "Unable to unmask %1", unit);
    }
    Q_UNREACHABLE_RETURN({});
}

void UnitModel::executeUnitAction(int row, const QString &method)
{
    const auto idx = index(row, 0);
    if (!idx.isValid()) {
        qWarning() << "invalid index" << row;
        return;
    }
    const QString unit = idx.data().toString();

    QVariantList args;
    if (method == QLatin1String("EnableUnitFiles") || method == QLatin1String("MaskUnitFiles")) {
        args << QVariant(QStringList{unit}) << false << true;
    } else if (method == QLatin1String("DisableUnitFiles") || method == QLatin1String("UnmaskUnitFiles")) {
        args << QVariant(QStringList{unit}) << false;
    } else {
        args = QVariantList{unit, QStringLiteral("replace")};
    }

    const UnitAction action{unit, method};
    Q_EMIT actionFeedback(progressText(method, unit));
    ++m_pendingReplies;

    if (m_type == UserUnits) {
        auto watcher = new QDBusPendingCallWatcher(m_managerIface->asyncCallWithArgumentList(method, args), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, action](QDBusPendingCallWatcher *call) {
            call->deleteLater();
            const auto reply = call->reply();
            const auto job = reply.arguments().value(0);
            handleActionReply(action,
                              job.metaType() == QMetaType::fromType<QDBusObjectPath>() ? job.value<QDBusObjectPath>().path() : QString(),
                              call->isError() ? call->error().message() : QString());
        });
        return;
    }

    QVariantMap helperArgs;
    helperArgs[QStringLiteral("service")] = m_managerIface->service();
    helperArgs[QStringLiteral("path")] = m_managerIface->path();
    helperArgs[QStringLiteral("interface")] = m_managerIface->interface();
    helperArgs[QStringLiteral("method")] = method;
    helperArgs[QStringLiteral("argsForCall")] = args;

    // Call the helper. This call causes the debug output: "QDBusArgument: read from a write-only object"
    KAuth::Action serviceAction(QStringLiteral("org.kde.kcontrol.systemdgenie.dbusaction"));
    serviceAction.setHelperId(QStringLiteral("org.kde.kcontrol.systemdgenie"));
    serviceAction.setArguments(helperArgs);

    auto job = serviceAction.execute();
    connect(job, &KJob::result, this, [this, action, job] {
        QString error;
        if (job->error()) {
            error = job->errorString().isEmpty() ? i18n("Unknown error") : job->errorString();
        }
        handleActionReply(action, job->data().value(u"job"_s).toString(), error);
    });
    job->start();
}

void UnitModel::handleActionReply(const UnitAction &action, const QString &job, const QString &error)
{
    --m_pendingReplies;

    const bool isJob = !action.method.endsWith("UnitFiles"_L1);
    if (!error.isEmpty()) {
        Q_EMIT errorOccurred(i18nc("@info %1 is a message like 'Unable to start foo.service'", "%1: %2", failureText(action.method, action.unit), error));
    } else if (!isJob) {
        Q_EMIT actionFeedback(successText(action.method, action.unit));
    } else if (const auto result = m_finishedJobs.constFind(job); result != m_finishedJobs.cend()) {
        reportJobResult(action, *result);
    } else if (!job.isEmpty()) {
        m_runningJobs.insert(job, action);
    }

    if (m_pendingReplies == 0) {
        m_finishedJobs.clear();
    }
}

void UnitModel::slotJobRemoved(uint id, const QDBusObjectPath &job, const QString &unit, const QString &result)
{
    Q_UNUSED(id)
    Q_UNUSED(unit)

    if (const auto it = m_runningJobs.constFind(job.path()); it != m_runningJobs.cend()) {
        const auto action = *it;
        m_runningJobs.erase(it);
        reportJobResult(action, result);
    } else if (m_pendingReplies > 0) {
        m_finishedJobs.insert(job.path(), result);
    }
}

void UnitModel::reportJobResult(const UnitAction &action, const QString &result)
{
    if (result == "done"_L1) {
        Q_EMIT actionFeedback(successText(action.method, action.unit));
        return;
    }

    const QString failure = failureText(action.method, action.unit);
    if (result == "canceled"_L1) {
        Q_EMIT actionFeedback(i18nc("@info %1 is a message like 'Unable to start foo.service'", "%1: replaced by another action", failure));
    } else if (result == "skipped"_L1) {
        Q_EMIT actionFeedback(i18nc("@info %1 is a message like 'Unable to start foo.service'", "%1: not possible in its current state", failure));
    } else if (result == "timeout"_L1) {
        Q_EMIT unitActionFailed(action.unit, i18nc("@info %1 is a message like 'Unable to start foo.service'", "%1: it took too long", failure));
    } else if (result == "dependency"_L1) {
        Q_EMIT unitActionFailed(action.unit, i18nc("@info %1 is a message like 'Unable to start foo.service'", "%1: a unit it depends on failed", failure));
    } else {
        Q_EMIT unitActionFailed(action.unit, failure);
    }
}

UnitModel::Type UnitModel::type() const
{
    return m_type;
}

void UnitModel::setType(Type type)
{
    if (m_type == type) {
        return;
    }
    m_type = type;
    Q_EMIT typeChanged();

    if (m_type == UnitModel::SystemUnits) {
        m_connection = QDBusConnection::systemBus();
        m_managerIface = new OrgFreedesktopSystemd1ManagerInterface(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, m_connection, this);
        m_userBus.clear();
    } else {
        if (QFileInfo::exists(QStringLiteral("/run/user/%1/bus").arg(QString::number(getuid())))) {
            m_userBus = QStringLiteral("unix:path=/run/user/%1/bus").arg(QString::number(getuid()));
        } else if (QFileInfo::exists(QStringLiteral("/run/user/%1/dbus/user_bus_socket").arg(QString::number(getuid())))) {
            m_userBus = QStringLiteral("unix:path=/run/user/%1/dbus/user_bus_socket").arg(QString::number(getuid()));
        }

        if (!m_userBus.isEmpty()) {
            m_connection = QDBusConnection::connectToBus(m_userBus, u"org.freedesktop.systemd1"_s);
            m_managerIface = new OrgFreedesktopSystemd1ManagerInterface(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, m_connection, this);
        }
    }

    if (!m_managerIface) {
        m_loading = false;
        Q_EMIT loadingChanged();
        return;
    }
    m_managerIface->Subscribe();
    connect(m_managerIface, &OrgFreedesktopSystemd1ManagerInterface::Reloading, this, &UnitModel::slotReloading);
    connect(m_managerIface, &OrgFreedesktopSystemd1ManagerInterface::UnitFilesChanged, this, &UnitModel::slotUnitFilesChanged);
    connect(m_managerIface, &OrgFreedesktopSystemd1ManagerInterface::JobRemoved, this, &UnitModel::slotJobRemoved);
    connect(m_managerIface, &OrgFreedesktopSystemd1ManagerInterface::UnitNew, this, &UnitModel::slotUnitNew);
    connect(m_managerIface, &OrgFreedesktopSystemd1ManagerInterface::UnitRemoved, this, &UnitModel::slotUnitRemoved);
    auto connected = m_managerIface->connection().connect(u"org.freedesktop.systemd1"_s,
                                                          {},
                                                          u"org.freedesktop.DBus.Properties"_s,
                                                          u"PropertiesChanged"_s,
                                                          this,
                                                          SLOT(slotPropertiesChanged(QString, QVariantMap, QStringList)));
    Q_ASSERT(connected);

    m_refreshTimer->start();
}

void UnitModel::slotRefreshUnitsList()
{
    if (!m_managerIface) {
        return;
    }
    if (m_refreshing) {
        m_refreshAgain = true;
        return;
    }

    m_refreshing = true;
    const int revision = m_unitFilesRevision;
    auto job = new UnitsFetchJob(m_managerIface, m_unitFiles);
    connect(job, &UnitsFetchJob::finished, this, [this, job, revision](KJob *) {
        m_refreshing = false;
        if (m_loading) {
            m_loading = false;
            Q_EMIT loadingChanged();
        }
        if (job->error()) {
            Q_EMIT errorOccurred(i18n("Unable to fetch units: %1", job->errorString()));
        } else {
            if (revision == m_unitFilesRevision) {
                m_unitFiles = job->unitFiles();
            }
            setUnits(job->units());
        }
        if (m_refreshAgain) {
            m_refreshAgain = false;
            m_refreshTimer->start();
        }
    });
    job->start();
}

void UnitModel::invalidateUnitFiles()
{
    m_unitFiles.reset();
    ++m_unitFilesRevision;
}

void UnitModel::slotReloading(bool status)
{
    qDebug() << "SystemD Signal: Reloading" << status;
    if (!status) {
        invalidateUnitFiles();
        m_refreshTimer->start();
        if (m_selectedUnit) {
            m_selectedUnit->reload();
        }
    }
}

void UnitModel::slotPropertiesChanged(const QString &iface, const QVariantMap &changedProps, const QStringList &invalidatedProps)
{
    Q_UNUSED(invalidatedProps)

    const QString pathFull = message().path();

    if (iface != "org.freedesktop.systemd1.Unit"_L1) {
        return;
    }

    if (m_selectedUnit && m_selectedUnit->path() == pathFull) {
        m_selectedUnit->update(changedProps);
    }

    auto it = std::ranges::find_if(m_units, [pathFull](const auto &unitObject) {
        return unitObject.unit_path.path() == pathFull;
    });

    if (it == m_units.cend()) {
        return;
    }

    bool changed = false;
    if (changedProps.contains("ActiveState"_L1)) {
        it->active_state = changedProps["ActiveState"_L1].toString();
        changed = true;
    }

    if (changedProps.contains("SubState"_L1)) {
        it->sub_state = changedProps["SubState"_L1].toString();
        changed = true;
    }

    if (changedProps.contains("LoadState"_L1)) {
        it->load_state = changedProps["LoadState"_L1].toString();
        changed = true;
    }

    if (changed) {
        Q_EMIT stateCountsChanged();
        const size_t row = std::distance(std::begin(m_units), it);
        Q_EMIT dataChanged(index(row, 0), index(row, columnCount() - 1), {});
    }
}

void UnitModel::slotUnitFilesChanged()
{
    qDebug() << "SystemD Signal: Unit files changed";
    invalidateUnitFiles();
    m_refreshTimer->start();
}

int UnitModel::activeUnitsCount() const
{
    return std::ranges::count(m_units, "active"_L1, &SystemdUnit::active_state);
}

int UnitModel::failedUnitsCount() const
{
    return std::ranges::count(m_units, "failed"_L1, &SystemdUnit::active_state);
}

bool UnitModel::loading() const
{
    return m_loading;
}

UnitObject *UnitModel::unitObject(int row)
{
    if (row < 0 || row >= m_units.size() || m_units[row].unit_path.path().isEmpty()) {
        return nullptr;
    }

    const auto &unit = m_units[row];
    m_selectedUnit = new UnitObject(unit.id,
                                    unit.unit_path.path(),
                                    m_connection,
                                    {
                                        {u"Description"_s, unit.description},
                                        {u"ActiveState"_s, unit.active_state},
                                        {u"UnitFileState"_s, unit.unit_file_status},
                                        {u"FragmentPath"_s, unit.unit_file},
                                    });
    return m_selectedUnit;
}

QString UnitModel::unitFile(int row) const
{
    if (row < 0) {
        return {};
    }
    auto &unit = m_units[row];
    return unit.unit_file;
}

QString UnitModel::overrideFile(int row) const
{
    if (row < 0 || row >= m_units.size()) {
        return {};
    }
    const auto &unit = m_units[row];
    const QFileInfo file(unit.unit_file);

    QString directory;
    bool isEditable = false;
    if (m_type == UserUnits) {
        directory = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/systemd/user"_L1;
        isEditable = file.isWritable();
    } else {
        directory = u"/etc/systemd/system"_s;
        isEditable = !file.isSymLink();
    }
    if (file.absolutePath() == directory && isEditable) {
        return {};
    }
    return directory + '/'_L1 + unit.id + ".d/override.conf"_L1;
}

QString UnitModel::unitFileStatus(int row) const
{
    if (row < 0) {
        return {};
    }
    auto &unit = m_units[row];
    return unit.unit_file_status;
}

void UnitModel::slotUnitNew(const QString &id, const QDBusObjectPath &unit)
{
    Q_UNUSED(id);
    Q_UNUSED(unit);
    qDebug() << "SystemD Signal: New unit" << id;
    m_refreshTimer->start();
}

void UnitModel::slotUnitRemoved(const QString &id, const QDBusObjectPath &unit)
{
    Q_UNUSED(unit);
    qDebug() << "SystemD Signal: Removed unit" << id;
    m_refreshTimer->start();
}

QDBusConnection UnitModel::connection() const
{
    return m_connection;
}

#include "moc_unitmodel.cpp"
