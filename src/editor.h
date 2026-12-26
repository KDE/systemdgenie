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

public:
    explicit Editor(QObject *parent = nullptr);

    Q_INVOKABLE void load(const QString &file);
    Q_INVOKABLE void saveUserUnit(const QString &file, const QString &contents);
    Q_INVOKABLE void save(const QString &file, const QString &contents, QWindow *parentWindow);

Q_SIGNALS:
    void loaded(const QString &contents);
    void saved();
    void errorOccurred(const QString &error);
};
