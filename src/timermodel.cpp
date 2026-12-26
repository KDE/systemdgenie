// SPDX-FileCopyrightText: 2016 Ragnar Thomsen <rthomsen6@gmail.com>
// SPDX-FileCopyrightText: 2025 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "timermodel.h"

#include <KLocalizedString>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QIcon>
#include <qlocale.h>

#include <algorithm>
#include <ctime>
#include <limits>
#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

TimerModel::TimerModel(QObject *parent)
    : QAbstractTableModel(parent)
{
    auto timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &TimerModel::refresh);
    timer->setInterval(1min);
    timer->start();
}

TimerModel::~TimerModel() = default;

int TimerModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_timers.size();
}

int TimerModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant TimerModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Vertical || role != Qt::DisplayRole) {
        return {};
    }

    switch (section) {
    case TimerColumn:
        return i18nc("@title:column (name of the timer)", "Timer");
    case NextColumn:
        return i18nc("@title:column (date of the next timer's activation)", "Next");
    case LeftColumn:
        return i18nc("@title:column (time left to the next timer's activation)", "Left");
    case LastColumn:
        return i18nc("@title:column (date of the previous timer's activation)", "Last");
    case PassedColumn:
        return i18nc("@title:column (time passed since the previous timer's activation)", "Passed");
    case ActivatesColumn:
        return i18nc("@title:column (name of the service activated by the timer)", "Activates");
    default:
        return {};
    }
}

QVariant TimerModel::data(const QModelIndex &idx, int role) const
{
    Q_ASSERT(checkIndex(idx, QAbstractItemModel::CheckIndexOption::IndexIsValid));

    const auto &timer = m_timers.at(idx.row());

    switch (role) {
    case Qt::DisplayRole:
        switch (idx.column()) {
        case TimerColumn:
            return timer.id;
        case NextColumn:
            if (!timer.next.isValid()) {
                return i18nc("invalid", "n/a");
            }
            return QLocale().toString(timer.next, QLocale::ShortFormat);
        case LastColumn:
            if (!timer.last.isValid()) {
                return i18nc("invalid", "n/a");
            }
            return QLocale().toString(timer.last, QLocale::ShortFormat);
        case LeftColumn: {
            if (!timer.next.isValid()) {
                return i18nc("invalid", "n/a");
            }
            const QDateTime current = QDateTime().currentDateTime();
            const qlonglong leftSecs = current.secsTo(timer.next);

            // todo port to kformat
            if (leftSecs >= 31536000)
                return QStringLiteral("%1 years").arg(leftSecs / 31536000);
            else if (leftSecs >= 604800)
                return QStringLiteral("%1 weeks").arg(leftSecs / 604800);
            else if (leftSecs >= 86400)
                return QStringLiteral("%1 days").arg(leftSecs / 86400);
            else if (leftSecs >= 3600)
                return QStringLiteral("%1 hr").arg(leftSecs / 3600);
            else if (leftSecs >= 60)
                return QStringLiteral("%1 min").arg(leftSecs / 60);
            else if (leftSecs < 0)
                return QStringLiteral("0 s");
            else
                return QStringLiteral("%1 s").arg(leftSecs);
        }
        case PassedColumn: {
            if (!timer.last.isValid()) {
                return i18nc("invalid", "n/a");
            }
            const QDateTime current = QDateTime().currentDateTime();
            const qlonglong passedSecs = timer.last.secsTo(current);
            if (passedSecs >= 31536000)
                return QStringLiteral("%1 years").arg(passedSecs / 31536000);
            else if (passedSecs >= 604800)
                return QStringLiteral("%1 weeks").arg(passedSecs / 604800);
            else if (passedSecs >= 86400)
                return QStringLiteral("%1 days").arg(passedSecs / 86400);
            else if (passedSecs >= 3600)
                return QStringLiteral("%1 hr").arg(passedSecs / 3600);
            else if (passedSecs >= 60)
                return QStringLiteral("%1 min").arg(passedSecs / 60);
            else if (passedSecs < 0)
                return QStringLiteral("0 s");
            else
                return QStringLiteral("%1 s").arg(passedSecs);
        }
        case ActivatesColumn:
            return timer.unitToActivate;
        default:
            return {};
        }
    case Qt::DecorationRole:
        if (idx.column() == TimerColumn) {
            return timer.system ? QIcon::fromTheme(u"applications-system-symbolic"_s) : QIcon::fromTheme(u"user-identity-symbolic"_s);
        }
        return {};

    case IconNameRole:
        if (idx.column() == TimerColumn) {
            return timer.system ? u"applications-system-symbolic"_s : u"user-identity-symbolic"_s;
        }
        return {};
    default:
        return {};
    }
}

QHash<int, QByteArray> TimerModel::roleNames() const
{
    return {
        {Qt::DisplayRole, "displayName"},
        {IconNameRole, "iconName"},
    };
}

UnitModel *TimerModel::systemModel() const
{
    return m_systemModel;
}

void TimerModel::setSystemModel(UnitModel *model)
{
    if (m_systemModel == model) {
        return;
    }
    m_systemModel = model;
    Q_EMIT systemModelChanged();

    connect(m_systemModel, &UnitModel::unitsRefreshed, this, &TimerModel::refresh);
}

UnitModel *TimerModel::userModel() const
{
    return m_userModel;
}

void TimerModel::setUserModel(UnitModel *model)
{
    if (m_userModel == model) {
        return;
    }
    m_userModel = model;
    Q_EMIT userModelChanged();

    connect(m_userModel, &UnitModel::unitsRefreshed, this, &TimerModel::refresh);
}

static void readProperties(TimerModel::Timer &timer, const QVariantMap &properties)
{
    // systemd uses both 0 and the maximum value for unset times
    const auto msecs = [&properties](const QString &name) -> qint64 {
        const qulonglong usecs = properties.value(name).toULongLong();
        return usecs == std::numeric_limits<qulonglong>::max() ? 0 : usecs / 1000;
    };

    timer.unitToActivate = properties.value(u"Unit"_s).toString();

    const qint64 last = msecs(u"LastTriggerUSec"_s);
    timer.last = last == 0 ? QDateTime() : QDateTime::fromMSecsSinceEpoch(last);

    const qint64 nextRealtime = msecs(u"NextElapseUSecRealtime"_s);
    timer.next = nextRealtime == 0 ? QDateTime() : QDateTime::fromMSecsSinceEpoch(nextRealtime);

    const qint64 nextMonotonic = msecs(u"NextElapseUSecMonotonic"_s);
    if (nextMonotonic == 0) {
        return;
    }
    timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        qWarning() << "Failed to get the monotonic system clock";
        return;
    }
    const auto next = QDateTime::currentDateTime().addMSecs(nextMonotonic - (now.tv_sec * 1000LL + now.tv_nsec / 1000000));
    // A timer can have both, the earliest one triggers first
    if (!timer.next.isValid() || next < timer.next) {
        timer.next = next;
    }
}

void TimerModel::refresh()
{
    struct Request {
        QList<Timer> timers;
        qsizetype pending = 0;
    };
    auto request = std::make_shared<Request>();
    const int id = ++m_refreshId;

    for (const auto model : {m_systemModel, m_userModel}) {
        if (!model) {
            continue;
        }
        for (const SystemdUnit &unit : model->unitsConst()) {
            if (unit.id.endsWith(".timer"_L1) && unit.load_state != "unloaded"_L1) {
                request->timers.append(
                    {.id = unit.id, .path = unit.unit_path.path(), .unitToActivate = {}, .system = model == m_systemModel, .last = {}, .next = {}});
            }
        }
    }

    request->pending = request->timers.size();
    if (request->pending == 0) {
        setTimers({});
        return;
    }

    for (qsizetype i = 0; i < request->timers.size(); ++i) {
        const auto &timer = request->timers.at(i);
        // An empty interface returns the properties of both the unit and the timer
        auto message = QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, timer.path, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
        message << QString();
        const auto connection = (timer.system ? m_systemModel : m_userModel)->connection();
        auto watcher = new QDBusPendingCallWatcher(connection.asyncCall(message), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, request, id, i](QDBusPendingCallWatcher *call) {
            call->deleteLater();
            const QDBusPendingReply<QVariantMap> reply = *call;
            if (reply.isError()) {
                qWarning() << "Unable to read" << request->timers.at(i).id << reply.error().message();
            } else {
                readProperties(request->timers[i], reply.value());
            }
            if (--request->pending == 0 && id == m_refreshId) {
                setTimers(request->timers);
            }
        });
    }
}

void TimerModel::setTimers(const QList<Timer> &timers)
{
    const bool sameRows = std::ranges::equal(timers, m_timers, [](const Timer &left, const Timer &right) {
        return left.path == right.path && left.system == right.system;
    });
    if (!sameRows) {
        beginResetModel();
        m_timers = timers;
        endResetModel();
    } else if (!timers.isEmpty()) {
        m_timers = timers;
        Q_EMIT dataChanged(index(0, 0), index(rowCount() - 1, ColumnCount - 1));
    }
}

#include "moc_timermodel.cpp"
