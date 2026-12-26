// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "journalreader.h"

#include <QAbstractListModel>
#include <QPointer>
#include <QQmlParserStatus>
#include <QThread>
#include <qqmlregistration.h>

/// The latest log entries of a unit, oldest first and updated live.
class LogModel : public QAbstractListModel, public QQmlParserStatus
{
    Q_OBJECT
    QML_ELEMENT
    Q_INTERFACES(QQmlParserStatus)

    Q_PROPERTY(QString unit MEMBER m_unit REQUIRED)
    Q_PROPERTY(bool userUnit MEMBER m_userUnit)
    Q_PROPERTY(int maximumCount MEMBER m_maximumCount)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY loadingChanged)

public:
    enum Roles {
        TimeRole = Qt::UserRole + 1,
        MessageRole,
        PriorityRole,
    };
    Q_ENUM(Roles)

    explicit LogModel(QObject *parent = nullptr);
    ~LogModel() override;

    void classBegin() override;
    void componentComplete() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] bool loading() const;
    [[nodiscard]] QString errorMessage() const;

    Q_INVOKABLE void copy() const;

Q_SIGNALS:
    void countChanged();
    void loadingChanged();

private:
    void append(QList<LogEntry> entries);
    void finishLoading(const QString &errorMessage);

    QString m_unit;
    bool m_userUnit = false;
    int m_maximumCount = 1000;
    bool m_loading = true;
    QString m_errorMessage;
    QList<LogEntry> m_entries;
    QPointer<QThread> m_thread;
};
