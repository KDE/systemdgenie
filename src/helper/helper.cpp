/*
    SPDX-FileCopyrightText: 2016 Ragnar Thomsen <rthomsen6@gmail.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "helper.h"
#include "../unitfile.h"

#include <QFileInfo>
#include <QtDBus>

#include <KAuth/HelperSupport>

using namespace Qt::StringLiterals;

static bool isUnitName(const QString &name)
{
    static const QRegularExpression pattern(uR"(\A[a-zA-Z0-9:_.@\\-]+\.(service|socket|device|mount|automount|swap|target|path|timer|slice|scope)\z)"_s);
    return name.size() <= 255 && pattern.match(name).hasMatch();
}

static bool isSupportedFile(const QString &path)
{
    const QFileInfo file(path);
    if (!file.isFile() || file.canonicalFilePath() != path || file.ownerId() != 0) {
        return false;
    }

    static const QStringList configs{u"coredump.conf"_s,
                                     u"journal-upload.conf"_s,
                                     u"journald.conf"_s,
                                     u"logind.conf"_s,
                                     u"resolved.conf"_s,
                                     u"system.conf"_s,
                                     u"timesyncd.conf"_s,
                                     u"user.conf"_s};
    if (file.absolutePath() == "/etc/systemd"_L1) {
        return configs.contains(file.fileName());
    }
    return file.absolutePath() == "/etc/systemd/system"_L1 && isUnitName(file.fileName());
}

static bool isSupportedOverride(const QString &path)
{
    static const QRegularExpression pattern(uR"(\A(/etc/systemd/system/([^/]+)\.d)/override\.conf\z)"_s);
    const auto match = pattern.match(path);
    if (!match.hasMatch() || !isUnitName(match.captured(2))) {
        return false;
    }
    const QFileInfo directory(match.captured(1));
    const QFileInfo file(path);
    return !directory.isSymLink() && (!directory.exists() || directory.isDir()) && !file.isSymLink() && (!file.exists() || file.isFile());
}

ActionReply Helper::saveunitfile(const QVariantMap &args)
{
    const QString path = args.value(u"file"_s).toString();
    const bool isOverride = isSupportedOverride(path);
    if ((!isOverride && !isSupportedFile(path)) || args.value(u"contents"_s).metaType().id() != QMetaType::QString) {
        return ActionReply::HelperErrorReply();
    }
    const QString contents = args.value(u"contents"_s).toString();
    const QString error = isOverride ? UnitFileUtils::writeOverride(path, contents) : UnitFileUtils::write(path, contents);
    if (!error.isEmpty()) {
        auto reply = ActionReply::HelperErrorReply();
        reply.setErrorDescription(error);
        return reply;
    }
    return ActionReply::SuccessReply();
}

static bool isSupportedCall(const QString &service, const QString &path, const QString &interface, const QString &method, const QVariantList &args)
{
    if (service == "org.freedesktop.login1"_L1 && interface == "org.freedesktop.login1.Session"_L1) {
        static const QRegularExpression sessionPath(uR"(\A/org/freedesktop/login1/session/[a-zA-Z0-9_]+\z)"_s);
        return sessionPath.match(path).hasMatch() && args.isEmpty() && (method == "Activate"_L1 || method == "Terminate"_L1 || method == "Lock"_L1);
    }
    if (service != "org.freedesktop.systemd1"_L1 || path != "/org/freedesktop/systemd1"_L1 || interface != "org.freedesktop.systemd1.Manager"_L1) {
        return false;
    }
    if (method == "Reload"_L1 || method == "Reexecute"_L1) {
        return args.isEmpty();
    }
    if (method == "StartUnit"_L1 || method == "StopUnit"_L1 || method == "RestartUnit"_L1 || method == "ReloadUnit"_L1) {
        return args.size() == 2 && args[0].metaType().id() == QMetaType::QString && isUnitName(args[0].toString())
            && args[1].metaType().id() == QMetaType::QString && args[1].toString() == "replace"_L1;
    }

    const bool force = method == "EnableUnitFiles"_L1 || method == "MaskUnitFiles"_L1;
    if (!force && method != "DisableUnitFiles"_L1 && method != "UnmaskUnitFiles"_L1) {
        return false;
    }
    if (args.size() != (force ? 3 : 2) || args[0].metaType().id() != QMetaType::QStringList) {
        return false;
    }
    const auto units = args[0].toStringList();
    return units.size() == 1 && isUnitName(units.first()) && args[1].metaType().id() == QMetaType::Bool && !args[1].toBool()
        && (!force || (args[2].metaType().id() == QMetaType::Bool && args[2].toBool()));
}

ActionReply Helper::dbusaction(const QVariantMap &args)
{
    const QString service = args.value(u"service"_s).toString();
    const QString path = args.value(u"path"_s).toString();
    const QString interface = args.value(u"interface"_s).toString();
    const QString method = args.value(u"method"_s).toString();
    const QVariantList arguments = args.value(u"argsForCall"_s).toList();
    if (!isSupportedCall(service, path, interface, method, arguments)) {
        return ActionReply::HelperErrorReply();
    }

    QDBusInterface iface(service, path, interface, QDBusConnection::systemBus());
    if (!iface.isValid()) {
        return ActionReply::HelperErrorReply();
    }
    auto result = iface.callWithArgumentList(QDBus::AutoDetect, method, arguments);
    if (result.type() == QDBusMessage::ReplyMessage && method.endsWith("UnitFiles"_L1)) {
        result = iface.call(QDBus::AutoDetect, u"Reload"_s);
    }
    if (result.type() == QDBusMessage::ErrorMessage && method != "Reexecute"_L1) {
        auto reply = ActionReply::HelperErrorReply();
        reply.setErrorDescription(result.errorMessage());
        return reply;
    }
    auto reply = ActionReply::SuccessReply();
    // Starting, stopping, restarting and reloading a unit return the queued job
    if (const auto job = result.arguments().value(0); job.metaType() == QMetaType::fromType<QDBusObjectPath>()) {
        reply.addData(u"job"_s, job.value<QDBusObjectPath>().path());
    }
    return reply;
}

KAUTH_HELPER_MAIN("org.kde.kcontrol.systemdgenie", Helper)

#include "moc_helper.cpp"
