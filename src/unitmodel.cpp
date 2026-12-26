// SPDX-FileCopyrightText: 2016 Ragnar Thomsen <rthomsen6@gmail.com>
// SPDX-FileCopyrightText: 2025 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "unitmodel.h"

#include <KColorScheme>
#include <KLocalizedString>

#include <KAuth/ExecuteJob>
#include <QClipboard>
#include <QColor>
#include <QGuiApplication>
#include <QIcon>
#include <QScopeGuard>
#include <QStandardPaths>

#include <systemd/sd-journal.h>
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
    m_periodicalRefreshTimer->setInterval(10s);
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
        auto removedUnits = QList<SystemdUnit>();
        for (const auto &unit : m_units) {
            auto it = std::ranges::find_if(units, [unit](const auto &existingUnit) {
                return existingUnit.id == unit.id;
            });

            if (it == units.cend()) {
                removedUnits << unit;
            }
        }

        for (auto unit : removedUnits) {
            const size_t row = std::distance(std::begin(m_units), std::ranges::find_if(m_units, [unit](const auto &existingUnit) {
                                                 return existingUnit.id == unit.id;
                                             }));
            beginRemoveRows({}, row, row);
            m_units.removeOne(unit);
            endRemoveRows();
        }

        for (const auto &unit : units) {
            auto it = std::ranges::find_if(m_units, [unit](const auto &existingUnit) {
                return existingUnit.id == unit.id;
            });
            if (it == m_units.cend()) {
                beginInsertRows({}, m_units.count(), m_units.count());
                m_units << unit;
                endInsertRows();
                continue;
            }
            if (it->update(unit)) {
                const size_t row = std::distance(std::begin(m_units), it);
                Q_EMIT dataChanged(index(row, 0), index(row, columnCount() - 1), {});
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
        {Qt::ToolTipRole, "tooltip"},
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
    case Qt::ToolTipRole: {
        const QString selUnit = unit.id;
        const QString selUnitPath = unit.unit_path.path();
        const QString selUnitFile = unit.unit_file;

        QString toolTipText;
        toolTipText.append(QStringLiteral("<FONT>"));
        toolTipText.append(QStringLiteral("<b>%1</b><hr>").arg(selUnit));

        // Create a DBus interface
        QDBusConnection bus(QDBusConnection::systemBus());
        if (!m_userBus.isEmpty()) {
            bus = QDBusConnection::connectToBus(m_userBus, QStringLiteral("org.freedesktop.systemd1"));
        }
        QDBusInterface *iface;

        // Use the DBus interface to get unit properties
        if (!selUnitPath.isEmpty()) {
            // Unit has a valid path

            iface = new QDBusInterface(QStringLiteral("org.freedesktop.systemd1"), selUnitPath, QStringLiteral("org.freedesktop.systemd1.Unit"), bus);
            if (iface->isValid()) {
                // Unit has a valid unit DBus object
                toolTipText.append(i18n("<b>Description: </b>"));
                toolTipText.append(iface->property("Description").toString());

                const QString unitFilePath = iface->property("FragmentPath").toString();
                if (!unitFilePath.isEmpty()) {
                    toolTipText.append(i18n("<br><b>Unit file: </b>%1", unitFilePath));
                    toolTipText.append(i18n("<br><b>Unit file state: </b>"));
                    toolTipText.append(iface->property("UnitFileState").toString());
                }

                const QString sourcePath = iface->property("SourcePath").toString();
                if (!sourcePath.isEmpty()) {
                    toolTipText.append(i18n("<br><b>Source path: </b>%1", sourcePath));
                }

                qulonglong ActiveEnterTimestamp = iface->property("ActiveEnterTimestamp").toULongLong();
                toolTipText.append(i18n("<br><b>Activated: </b>"));
                if (ActiveEnterTimestamp == 0)
                    toolTipText.append(QStringLiteral("n/a"));
                else {
                    QDateTime timeActivated;
                    timeActivated.setMSecsSinceEpoch(ActiveEnterTimestamp / 1000);
                    toolTipText.append(timeActivated.toString());
                }

                qulonglong InactiveEnterTimestamp = iface->property("InactiveEnterTimestamp").toULongLong();
                toolTipText.append(i18n("<br><b>Deactivated: </b>"));
                if (InactiveEnterTimestamp == 0)
                    toolTipText.append(QStringLiteral("n/a"));
                else {
                    QDateTime timeDeactivated;
                    timeDeactivated.setMSecsSinceEpoch(InactiveEnterTimestamp / 1000);
                    toolTipText.append(timeDeactivated.toString());
                }
            }
            delete iface;

        } else {
            // Unit does not have a valid unit DBus object (typically unloaded units).
            // Retrieve UnitFileState from Manager object.

            iface = new QDBusInterface(QStringLiteral("org.freedesktop.systemd1"),
                                       QStringLiteral("/org/freedesktop/systemd1"),
                                       QStringLiteral("org.freedesktop.systemd1.Manager"),
                                       bus);
            QList<QVariant> args;
            args << selUnit;

            toolTipText.append(i18n("<b>Unit file: </b>"));
            if (!selUnitFile.isEmpty()) {
                toolTipText.append(selUnitFile);
            }

            toolTipText.append(i18n("<br><b>Unit file state: </b>"));
            if (!selUnitFile.isEmpty()) {
                toolTipText.append(iface->callWithArgumentList(QDBus::AutoDetect, QStringLiteral("GetUnitFileState"), args).arguments().at(0).toString());
            }

            delete iface;
        }

        // Journal entries for units
        toolTipText.append(i18n("<hr><b>Last log entries:</b>"));
        QStringList log = lastJrnlEntries(selUnit);
        if (log.isEmpty()) {
            toolTipText.append(i18n("<br><i>No log entries found for this unit.</i>"));
        } else {
            for (int i = log.count() - 1; i >= 0; --i) {
                if (!log.at(i).isEmpty())
                    toolTipText.append(QStringLiteral("<br>%1").arg(log.at(i).toHtmlEscaped()));
            }
        }

        toolTipText.append(QStringLiteral("</FONT"));

        return toolTipText;
    }
    default:
        return QVariant();
    }
}

void UnitModel::copyLog(const QString &text) const
{
    QGuiApplication::clipboard()->setText(text);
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

QStringList UnitModel::lastJrnlEntries(const QString &unit) const
{
    QString match1, match2;
    int r, jflags;
    QStringList reply;
    const void *data;
    size_t length;
    uint64_t time;
    sd_journal *journal = nullptr;

    if (!m_userBus.isEmpty()) {
        match1 = QStringLiteral("USER_UNIT=%1").arg(unit);
        jflags = (SD_JOURNAL_LOCAL_ONLY | SD_JOURNAL_CURRENT_USER);
    } else {
        match1 = QStringLiteral("_SYSTEMD_UNIT=%1").arg(unit);
        match2 = QStringLiteral("UNIT=%1").arg(unit);
        jflags = (SD_JOURNAL_LOCAL_ONLY | SD_JOURNAL_SYSTEM);
    }

    r = sd_journal_open(&journal, jflags);
    if (r != 0) {
        qDebug() << "Failed to open journal";
        return reply;
    }

    // Ensure the journal is closed on all exit paths.
    const auto closeJournal = qScopeGuard([journal]() {
        sd_journal_close(journal);
    });

    sd_journal_flush_matches(journal);

    r = sd_journal_add_match(journal, match1.toUtf8().constData(), 0);
    if (r != 0)
        return reply;

    if (!match2.isEmpty()) {
        sd_journal_add_disjunction(journal);
        r = sd_journal_add_match(journal, match2.toUtf8().constData(), 0);
        if (r != 0)
            return reply;
    }

    r = sd_journal_seek_tail(journal);
    if (r != 0)
        return reply;

    // Fetch the last 5 entries
    for (int i = 0; i < 5; ++i) {
        r = sd_journal_previous(journal);
        if (r == 1) {
            QString line;

            // Get the date and time
            r = sd_journal_get_realtime_usec(journal, &time);
            if (r == 0) {
                QDateTime date;
                date.setMSecsSinceEpoch(time / 1000);
                line.append(date.toString(QStringLiteral("yyyy.MM.dd hh:mm")));
            }

            // Get the message itself
            r = sd_journal_get_data(journal, "MESSAGE", &data, &length);
            if (r == 0) {
                line.append(QStringLiteral(": %1").arg(QString::fromUtf8((const char *)data, length).section(QLatin1Char('='), 1)));
                reply << line;
            }
        } else // previous failed, no more entries
            return reply;
    }

    return reply;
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

    if (m_type == UserUnits) {
        Q_EMIT actionFeedback(i18n("Sending %1 to %2…", method, unit));
        auto pendingReply = m_managerIface->asyncCallWithArgumentList(method, args);
        QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(pendingReply, this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, pendingReply, method, unit](QDBusPendingCallWatcher *) {
            if (pendingReply.isError()) {
                Q_EMIT errorOccurred(i18n("%1 on %2 failed: %3", method, unit, pendingReply.error().message()));
            } else {
                Q_EMIT actionFeedback(i18n("%1 accepted for %2", method, unit));
            }
            watcher->deleteLater();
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

    const QString target = unit;
    Q_EMIT actionFeedback(i18n("Sending %1 to %2…", method, target));
    auto job = serviceAction.execute();
    connect(job, &KJob::result, this, [this, target, method](KJob *result) {
        if (result->error()) {
            Q_EMIT errorOccurred(i18n("%1 on %2 failed: %3", method, target, result->errorString()));
            return;
        }
        Q_EMIT actionFeedback(i18n("%1 accepted for %2", method, target));
    });
    job->start();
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
    if (!m_managerIface || m_refreshing) {
        return;
    }

    m_refreshing = true;
    auto job = new UnitsFetchJob(m_managerIface);
    connect(job, &UnitsFetchJob::finished, this, [this, job](KJob *) {
        m_refreshing = false;
        if (m_loading) {
            m_loading = false;
            Q_EMIT loadingChanged();
        }
        if (job->error()) {
            Q_EMIT errorOccurred(i18n("Unable to fetch units: %1", job->errorString()));
            return;
        }
        setUnits(job->units());
    });
    job->start();
}

void UnitModel::slotReloading(bool status)
{
    qDebug() << "SystemD Signal: Reloading" << status;
    if (!status) {
        m_refreshTimer->start();
    }
}

void UnitModel::slotPropertiesChanged(const QString &iface, const QVariantMap &changedProps, const QStringList &invalidatedProps)
{
    Q_UNUSED(changedProps)
    Q_UNUSED(invalidatedProps)
    Q_UNUSED(iface)

    const QString pathFull = message().path();

    if (m_selectedUnit && m_selectedUnit->path() == pathFull) {
        m_selectedUnit->handlePropertiesChanged(iface, changedProps, invalidatedProps);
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

void UnitModel::slotRefreshUnit(const QString &unit)
{
    const auto getUnit = [this](const QString &unit) {
        return std::ranges::find_if(m_units, [unit](const auto &unitObject) {
            return unitObject.id == unit;
        });
    };

    const auto unitIt = getUnit(unit);
    if (unitIt == std::cend(m_units)) {
        qWarning() << "unit refreshed not found";
        return;
    }

    auto reply = m_managerIface->GetUnit(unit);
    QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(reply, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [reply, watcher, unit, getUnit, this](QDBusPendingCallWatcher *) {
        watcher->deleteLater();
        if (reply.isError()) {
            qWarning() << reply.error().message();
            return;
        }

        const auto unitIt = getUnit(unit);
        if (unitIt == std::cend(m_units)) {
            qWarning() << "unit refreshed not found";
            return;
        }

        OrgFreedesktopSystemd1UnitInterface interface(u"org.freedesktop.systemd1"_s, reply.value().path(), m_connection, nullptr);

        unitIt->load_state = interface.loadState();
        unitIt->active_state = interface.activeState();
        Q_EMIT stateCountsChanged();
        unitIt->unit_file_status = interface.unitFileState();
        const size_t row = std::distance(std::begin(m_units), unitIt);
        Q_EMIT dataChanged(index(row, 0), index(row, columnCount() - 1), {});
    });
}

void UnitModel::slotUnitFilesChanged()
{
    qDebug() << "SystemD Signal: Unit files changed";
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

OrgFreedesktopSystemd1UnitInterface *UnitModel::unitObject(int row)
{
    auto &unit = m_units[row];
    const auto &path = unit.unit_path;

    if (path.path().isEmpty()) {
        return nullptr;
    }

    auto interface = new OrgFreedesktopSystemd1UnitInterface(u"org.freedesktop.systemd1"_s, path.path(), m_connection, nullptr);

    unit.load_state = interface->loadState();
    unit.active_state = interface->activeState();
    Q_EMIT stateCountsChanged();
    unit.unit_file_status = interface->unitFileState();
    Q_EMIT dataChanged(index(row, 0), index(row, columnCount() - 1), {});

    m_selectedUnit = interface;

    return interface;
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
