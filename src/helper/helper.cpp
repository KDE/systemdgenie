/*
    SPDX-FileCopyrightText: 2016 Ragnar Thomsen <rthomsen6@gmail.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "helper.h"

#include <QSaveFile>
#include <QtDBus>

#include <KAuth/HelperSupport>

ActionReply Helper::saveunitfile(const QVariantMap &args)
{
    QSaveFile file(args[QStringLiteral("file")].toString());
    const QByteArray contents = args[QStringLiteral("contents")].toString().toUtf8();
    if (!file.open(QIODevice::WriteOnly) || file.write(contents) != contents.size() || !file.commit()) {
        auto reply = ActionReply::HelperErrorReply();
        reply.setErrorDescription(file.errorString());
        return reply;
    }
    return ActionReply::SuccessReply();
}

ActionReply Helper::dbusaction(const QVariantMap &args)
{
    ActionReply reply;
    QDBusMessage dbusreply;

    // Get arguments to method call
    QString service = args[QStringLiteral("service")].toString();
    QString path = args[QStringLiteral("path")].toString();
    QString interface = args[QStringLiteral("interface")].toString();
    QString method = args[QStringLiteral("method")].toString();
    QList<QVariant> argsForCall = args[QStringLiteral("argsForCall")].toList();

    QDBusInterface *iface = new QDBusInterface(service, path, interface, QDBusConnection::systemBus(), this);
    if (iface->isValid())
        dbusreply = iface->callWithArgumentList(QDBus::AutoDetect, method, argsForCall);
    delete iface;

    // Error handling
    if (method != QLatin1String("Reexecute")) {
        if (dbusreply.type() == QDBusMessage::ErrorMessage) {
            reply.setErrorCode(ActionReply::DBusError);
            reply.setErrorDescription(dbusreply.errorMessage());
        }
    }

    // Reload systemd daemon to update the enabled/disabled status
    QRegularExpression rxMethods(QStringLiteral("EnableUnitFiles|DisableUnitFiles|MaskUnitFiles|UnmaskUnitFiles"));
    if (rxMethods.match(method).hasMatch()) {
        // systemd does not update properties when these methods are called so we
        // need to reload the systemd daemon.
        iface = new QDBusInterface(QStringLiteral("org.freedesktop.systemd1"),
                                   QStringLiteral("/org/freedesktop/systemd1"),
                                   QStringLiteral("org.freedesktop.systemd1.Manager"),
                                   QDBusConnection::systemBus(),
                                   this);
        dbusreply = iface->call(QDBus::AutoDetect, QStringLiteral("Reload"));
        delete iface;
    }
    return reply;
}

KAUTH_HELPER_MAIN("org.kde.kcontrol.systemdgenie", Helper)

#include "moc_helper.cpp"
