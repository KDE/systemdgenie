// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "logmodel.h"

#include <KFormat>

#include <QClipboard>
#include <QGuiApplication>
#include <QLocale>

using namespace Qt::StringLiterals;

static QString formatTime(const LogEntry &entry)
{
    // The short time format has no seconds
    return QLocale().toString(entry.time.date(), QLocale::ShortFormat) + ' '_L1 + KFormat().formatTime(entry.time, QLocale::LongFormat);
}

LogModel::LogModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

LogModel::~LogModel()
{
    // Not waiting for the thread, as it might be in the middle of a slow read. It deletes itself.
    if (m_thread) {
        m_thread->requestInterruption();
        m_thread->quit();
    }
}

void LogModel::classBegin()
{
}

void LogModel::componentComplete()
{
    m_thread = new QThread;
    m_thread->setObjectName("JournalReader"_L1);
    auto reader = new JournalReader(m_unit, m_userUnit, m_maximumCount);
    reader->moveToThread(m_thread);
    connect(m_thread, &QThread::started, reader, &JournalReader::start);
    connect(m_thread, &QThread::finished, reader, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);
    connect(reader, &JournalReader::entriesRead, this, &LogModel::append);
    connect(reader, &JournalReader::historyRead, this, [this] {
        finishLoading({});
    });
    connect(reader, &JournalReader::errorOccurred, this, &LogModel::finishLoading);
    m_thread->start(QThread::LowPriority);
}

void LogModel::append(QList<LogEntry> entries)
{
    if (entries.size() > m_maximumCount) {
        entries.remove(0, entries.size() - m_maximumCount);
    }
    if (const auto excess = m_entries.size() + entries.size() - m_maximumCount; excess > 0) {
        beginRemoveRows({}, 0, excess - 1);
        m_entries.remove(0, excess);
        endRemoveRows();
    }
    beginInsertRows({}, m_entries.size(), m_entries.size() + entries.size() - 1);
    m_entries << entries;
    endInsertRows();
    Q_EMIT countChanged();
}

void LogModel::finishLoading(const QString &errorMessage)
{
    m_loading = false;
    m_errorMessage = errorMessage;
    Q_EMIT loadingChanged();
}

int LogModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

QVariant LogModel::data(const QModelIndex &index, int role) const
{
    Q_ASSERT(checkIndex(index, CheckIndexOption::IndexIsValid));

    const auto &entry = m_entries.at(index.row());
    switch (role) {
    case TimeRole:
        return formatTime(entry);
    case Qt::DisplayRole:
    case MessageRole:
        return entry.message;
    case PriorityRole:
        return entry.priority;
    default:
        return {};
    }
}

QHash<int, QByteArray> LogModel::roleNames() const
{
    return {
        {TimeRole, "time"},
        {MessageRole, "message"},
        {PriorityRole, "priority"},
    };
}

bool LogModel::loading() const
{
    return m_loading;
}

QString LogModel::errorMessage() const
{
    return m_errorMessage;
}

void LogModel::copy() const
{
    QStringList lines;
    lines.reserve(m_entries.size());
    for (const auto &entry : m_entries) {
        lines << formatTime(entry) + ": "_L1 + entry.message;
    }
    QGuiApplication::clipboard()->setText(lines.join('\n'_L1));
}

#include "moc_logmodel.cpp"
