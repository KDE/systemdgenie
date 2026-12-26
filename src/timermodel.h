// SPDX-FileCopyrightText: 2025 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QAbstractTableModel>
#include <QDateTime>
#include <qqmlregistration.h>

#include "unitmodel.h"

class TimerModel : public QAbstractTableModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(UnitModel *systemModel READ systemModel WRITE setSystemModel NOTIFY systemModelChanged)
    Q_PROPERTY(UnitModel *userModel READ userModel WRITE setUserModel NOTIFY userModelChanged)

public:
    enum ExtraRoles {
        ColorRole = Qt::UserRole + 1,
        IconNameRole,
        UnitPathRole,
    };
    Q_ENUM(ExtraRoles);

    enum Columns {
        TimerColumn,
        NextColumn,
        LeftColumn,
        LastColumn,
        PassedColumn,
        ActivatesColumn,
        ColumnCount,
    };

    explicit TimerModel(QObject *parent = nullptr);
    ~TimerModel() override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    UnitModel *systemModel() const;
    void setSystemModel(UnitModel *model);

    UnitModel *userModel() const;
    void setUserModel(UnitModel *model);

    struct Timer {
        QString id;
        QString path;
        QString unitToActivate;
        bool system = false;
        QDateTime last;
        QDateTime next;
    };

Q_SIGNALS:
    void systemModelChanged();
    void userModelChanged();

private:
    void refresh();
    void setTimers(const QList<Timer> &timers);

    UnitModel *m_systemModel = nullptr;
    UnitModel *m_userModel = nullptr;
    QList<Timer> m_timers;
    /// Identifies the latest refresh, so that older replies are ignored
    int m_refreshId = 0;
};
