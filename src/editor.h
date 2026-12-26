// SPDX-FileCopyrightText: 2025 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <QObject>
#include <QWindow>
#include <qqmlregistration.h>

class Editor : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString file MEMBER m_file REQUIRED)
    /// Whether the file belongs to the user and can be saved without authentication
    Q_PROPERTY(bool userUnit MEMBER m_userUnit)
    /// Whether the file is a drop-in, which might not exist yet and is removed when saved empty
    Q_PROPERTY(bool isOverride MEMBER m_isOverride)
    /// The contents of the file on disk
    Q_PROPERTY(QString contents READ contents NOTIFY contentsChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY contentsChanged)
    Q_PROPERTY(bool saving READ saving NOTIFY savingChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    explicit Editor(QObject *parent = nullptr);

    [[nodiscard]] QString contents() const;
    [[nodiscard]] bool loaded() const;
    [[nodiscard]] bool saving() const;
    [[nodiscard]] QString errorMessage() const;

    Q_INVOKABLE void load();
    Q_INVOKABLE void save(const QString &contents, QWindow *parentWindow);

Q_SIGNALS:
    void contentsChanged();
    void savingChanged();
    void errorMessageChanged();
    void saved();

private:
    void setSaving(bool saving);
    void setErrorMessage(const QString &errorMessage);

    QString m_file;
    QString m_contents;
    QString m_errorMessage;
    bool m_userUnit = false;
    bool m_isOverride = false;
    bool m_loaded = false;
    bool m_saving = false;
};
