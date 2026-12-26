// SPDX-FileCopyrightText: 2016 Ragnar Thomsen <rthomsen6@gmail.com>
// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "journalreader.h"

#include <QRegularExpression>
#include <QSocketNotifier>
#include <QThread>

#include <systemd/sd-journal.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

JournalReader::JournalReader(const QString &unit, bool userUnit, int history)
    : m_unit(unit)
    , m_userUnit(userUnit)
    , m_history(history)
{
}

JournalReader::~JournalReader()
{
    sd_journal_close(m_journal);
}

void JournalReader::start()
{
    if (const int result = open(); result < 0) {
        Q_EMIT errorOccurred(qt_error_string(-result));
        return;
    }
    readNewEntries();
    Q_EMIT historyRead();

    const int fd = sd_journal_get_fd(m_journal);
    if (fd < 0) {
        qWarning() << "Unable to follow the journal" << qt_error_string(-fd);
        return;
    }
    auto notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
    connect(notifier, &QSocketNotifier::activated, this, [this] {
        if (sd_journal_process(m_journal) != SD_JOURNAL_NOP) {
            readNewEntries();
        }
    });
    // Entries written before the journal was watched
    readNewEntries();
}

int JournalReader::open()
{
    int result = sd_journal_open(&m_journal, SD_JOURNAL_LOCAL_ONLY | (m_userUnit ? SD_JOURNAL_CURRENT_USER : SD_JOURNAL_SYSTEM));
    if (result < 0) {
        return result;
    }
    if (result = addMatches(); result < 0) {
        return result;
    }
    if (result = sd_journal_seek_tail(m_journal); result < 0) {
        return result;
    }
    // One more than needed, as reading starts with the entry after the current one
    result = sd_journal_previous_skip(m_journal, m_history + 1);
    if (result < 0) {
        return result;
    }
    return result <= m_history ? sd_journal_seek_head(m_journal) : 0;
}

int JournalReader::addMatches()
{
    // The same matches as journalctl --unit and --user-unit
    const QByteArray unit = m_unit.toUtf8();
    const QByteArray uid = "_UID=" + QByteArray::number(getuid());
    const QList<QByteArrayList> alternatives = m_userUnit //
        ? QList<QByteArrayList>{
              {"_SYSTEMD_USER_UNIT=" + unit, uid},
              {"USER_UNIT=" + unit, uid},
              {"COREDUMP_USER_UNIT=" + unit, uid},
          }
        : QList<QByteArrayList>{
              {"_SYSTEMD_UNIT=" + unit},
              {"UNIT=" + unit, "_PID=1"},
              {"OBJECT_SYSTEMD_UNIT=" + unit, "_UID=0"},
              {"COREDUMP_UNIT=" + unit, "_UID=0"},
          };

    for (const auto &matches : alternatives) {
        for (const auto &match : matches) {
            if (const int result = sd_journal_add_match(m_journal, match.constData(), match.size()); result < 0) {
                return result;
            }
        }
        if (const int result = sd_journal_add_disjunction(m_journal); result < 0) {
            return result;
        }
    }
    return 0;
}

QByteArray JournalReader::field(const char *name) const
{
    const void *data = nullptr;
    size_t length = 0;
    if (sd_journal_get_data(m_journal, name, &data, &length) < 0) {
        return {};
    }
    const auto value = QByteArrayView(static_cast<const char *>(data), length);
    return value.sliced(value.indexOf('=') + 1).toByteArray();
}

void JournalReader::readNewEntries()
{
    static const QRegularExpression escapeSequence(uR"(\x1b\[[0-9;]*[A-Za-z])"_s);

    QList<LogEntry> entries;
    while (!QThread::currentThread()->isInterruptionRequested() && sd_journal_next(m_journal) > 0) {
        LogEntry entry;
        entry.message = QString::fromUtf8(field("MESSAGE")).remove(escapeSequence).trimmed();
        if (entry.message.isEmpty()) {
            continue;
        }
        uint64_t time = 0;
        if (sd_journal_get_realtime_usec(m_journal, &time) >= 0) {
            entry.time = QDateTime::fromMSecsSinceEpoch(time / 1000);
        }
        bool ok = false;
        if (const int priority = field("PRIORITY").toInt(&ok); ok) {
            entry.priority = priority;
        }
        entries << entry;
    }
    if (!entries.isEmpty()) {
        Q_EMIT entriesRead(entries);
    }
}

#include "moc_journalreader.cpp"
