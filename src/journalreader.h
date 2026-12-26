// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>

struct sd_journal;

struct LogEntry {
    QDateTime time;
    QString message;
    int priority = 6;
};

/// Reads and then follows the journal of a unit. Lives in its own thread, as reading can take seconds.
class JournalReader : public QObject
{
    Q_OBJECT

public:
    JournalReader(const QString &unit, bool userUnit, int history);
    ~JournalReader() override;

    void start();

Q_SIGNALS:
    void entriesRead(const QList<LogEntry> &entries);
    /// The existing entries were read, only new ones follow
    void historyRead();
    void errorOccurred(const QString &error);

private:
    [[nodiscard]] int open();
    [[nodiscard]] int addMatches();
    void readNewEntries();
    [[nodiscard]] QByteArray field(const char *name) const;

    const QString m_unit;
    const bool m_userUnit;
    const int m_history;
    sd_journal *m_journal = nullptr;
};
