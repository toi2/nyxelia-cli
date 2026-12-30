#include <qdir.h>
#include <qfile.h>
#include <qjsonarray.h>
#include <qjsondocument.h>
#include <qjsonobject.h>
#include <qprocess.h>
#include <qregularexpression.h>
#include <qsavefile.h>

#include <caelestia/config/config.hpp>

#include <optional>

#include "common/output.hpp"
#include "nyxelia.hpp"

namespace caelestia::cli::nyxelia {

using Qt::StringLiterals::operator""_s;

namespace {

std::optional<QJsonObject> readObject(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;

    const auto doc = QJsonDocument::fromJson(file.readAll());
    return doc.isObject() ? std::optional(doc.object()) : std::nullopt;
}

QJsonObject migrateTheme(const QJsonObject& old) {
    QJsonObject theme;
    QJsonObject targets;
    for (auto it = old.begin(); it != old.end(); ++it) {
        // enableHypr -> targets.hypr
        if (it.key().startsWith(u"enable") && it.key().size() > 6 && it->isBool())
            targets.insert(it.key().at(6).toLower() + it.key().mid(7), it.value());
        else
            theme.insert(it.key(), it.value());
    }
    if (!targets.isEmpty())
        theme.insert(u"targets"_s, targets);
    return theme;
}

// The dotfiles used to take the default apps from hypr-vars.lua
QJsonObject migrateApps() {
    QFile file(config::Config::configDir() + u"/hypr-vars.lua"_s);
    if (!file.open(QIODevice::ReadOnly))
        return {};

    static const QRegularExpression k_app(
        u"^\\s*(terminal|browser|editor|fileExplorer|audioSettings)\\s*=\\s*\"([^\"]+)\""_s,
        QRegularExpression::MultilineOption);
    const auto content = QString::fromUtf8(file.readAll());

    QJsonObject apps;
    for (const auto& match : k_app.globalMatch(content))
        apps.insert(match.captured(1), QJsonArray::fromStringList(QProcess::splitCommand(match.captured(2))));
    return apps;
}

QJsonObject migrate(const QJsonObject& cli, const QJsonObject& shell) {
    QJsonObject root;

    auto theme = migrateTheme(cli.value(u"theme").toObject());
    // Setting a wallpaper only runs the theme hook now
    if (const auto hook = cli.value(u"wallpaper").toObject().value(u"postHook"); !theme.contains(u"postHook"))
        if (hook.isString())
            theme.insert(u"postHook"_s, hook);
    if (!theme.isEmpty())
        root.insert(u"theme"_s, theme);

    if (const auto apps = migrateApps(); !apps.isEmpty())
        root.insert(u"apps"_s, apps);

    if (const auto record = cli.value(u"record"); record.isObject())
        root.insert(u"record"_s, record);

    if (const auto dir = shell.value(u"paths").toObject().value(u"wallpaperDir"); dir.isString())
        root.insert(u"paths"_s, QJsonObject{ { u"wallpapersDir"_s, dir } });

    if (const auto smart = shell.value(u"services").toObject().value(u"smartScheme"); smart.isBool())
        root.insert(
            u"scheme"_s, QJsonObject{ { u"smart"_s, QJsonObject{ { u"mode"_s, smart }, { u"flavour"_s, smart } } } });

    return root;
}

} // namespace

void migrateLegacyConfig() {
    using config::Config;

    const auto path = Config::configPath();
    if (readObject(path))
        return;
    const auto cli = readObject(Config::configDir() + u"/cli.json"_s).value_or(QJsonObject());
    const auto shell = readObject(Config::configDir() + u"/shell.json"_s).value_or(QJsonObject());
    const auto root = migrate(cli, shell);
    if (root.isEmpty())
        return;

    // Keep a file that isn't valid JSON, as it can't be read anyway
    if (QFile::exists(path) && !QFile::rename(path, path + u".invalid"_s))
        return;

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(root).toJson()) < 0 || !file.commit()) {
        common::output::warn(u"Unable to create %1: %2"_s.arg(path, file.errorString()));
        return;
    }

    Config::instance().reload();
}

} // namespace caelestia::cli::nyxelia
