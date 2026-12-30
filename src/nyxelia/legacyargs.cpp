#include <qdatetime.h>
#include <qregularexpression.h>

#include <caelestia/config/config.hpp>

#include <algorithm>
#include <optional>

#include "nyxelia.hpp"

namespace caelestia::cli::nyxelia {

using Qt::StringLiterals::operator""_s;

namespace {

bool isAny(const QString& arg, const QStringList& names) {
    return names.contains(arg);
}

// Whether the subcommand's arguments are already in the new syntax
bool isNew(const QStringList& args, const QStringList& commands) {
    return !args.isEmpty() && isAny(args.first(), commands + QStringList{ u"-h"_s, u"--help"_s, u"-j"_s, u"--json"_s });
}

// The value of an option that may be left out
std::optional<QString> optionalValue(const QStringList& args, qsizetype& i) {
    if (i + 1 < args.size() && !args[i + 1].startsWith(u'-'))
        return args[++i];
    return std::nullopt;
}

QStringList shell(const QStringList& args) {
    if (isNew(args, { u"start"_s, u"restart"_s, u"stop"_s, u"log"_s, u"ipc"_s }))
        return args;

    QString command = u"start"_s;
    QStringList options;
    QStringList message;
    for (qsizetype i = 0; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (!message.isEmpty() || !arg.startsWith(u'-'))
            message << arg;
        else if (isAny(arg, { u"-k"_s, u"--kill"_s }))
            command = u"stop"_s;
        else if (isAny(arg, { u"-r"_s, u"--restart"_s }))
            command = u"restart"_s;
        else if (isAny(arg, { u"-l"_s, u"--log"_s }))
            command = u"log"_s;
        else if (isAny(arg, { u"-s"_s, u"--show"_s }))
            return { u"ipc"_s, u"show"_s };
        else if (arg == u"-rd" || arg == u"-dr")
            command = u"restart"_s, options << u"-d"_s;
        else
            options << arg;
    }

    if (!message.isEmpty() && command == u"start") {
        // The value of --log-rules looks like a message
        const auto rules = options.indexOf(u"--log-rules"_s);
        if (rules != -1)
            return QStringList{ command } + options + message;
        return QStringList{ u"ipc"_s } + message;
    }
    if (command == u"stop")
        options.clear();
    return QStringList{ command } + options + message;
}

QStringList screenshot(const QStringList& args) {
    // Used to copy by default
    if (args.isEmpty())
        return { u"screen"_s, u"-c"_s };

    static const QStringList k_legacy{ u"-r"_s, u"--region"_s, u"-f"_s, u"--freeze"_s, u"-n"_s, u"--notify"_s, u"-a"_s,
        u"--app"_s, u"--action"_s, u"--copy"_s, u"--open"_s };
    const auto trailingSave = isAny(args.last(), { u"-s"_s, u"--save"_s });
    if (!trailingSave && std::ranges::none_of(args, [](const QString& arg) {
            return k_legacy.contains(arg.section(u'=', 0, 0));
        }))
        return args;

    QStringList out;
    bool region = false;
    QString action;
    for (qsizetype i = 0; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (isAny(arg, { u"-r"_s, u"--region"_s })) {
            region = true;
            if (const auto geometry = optionalValue(args, i); geometry && *geometry != u"slurp")
                out << u"-g"_s << *geometry;
        } else if (isAny(arg, { u"-f"_s, u"--freeze"_s })) {
            continue; // Always frozen now
        } else if (isAny(arg, { u"-a"_s, u"--app"_s })) {
            ++i; // The editor is part of the shell now
        } else if (arg == u"--action") {
            action = optionalValue(args, i).value_or(QString());
        } else if (isAny(arg, { u"-c"_s, u"--copy"_s, u"--clipboard"_s })) {
            action = u"copy"_s;
        } else if (isAny(arg, { u"-s"_s, u"--save"_s })) {
            action = u"save"_s;
        } else if (isAny(arg, { u"-e"_s, u"--edit"_s, u"--open"_s })) {
            action = u"edit"_s;
        } else if (isAny(arg, { u"-n"_s, u"--notify"_s })) {
            action = u"notify"_s;
        } else {
            out << arg;
        }
    }

    if (action.isEmpty())
        action = region ? u"edit"_s : u"notify"_s;
    if (action == u"edit" || action == u"open")
        out << u"-e"_s;
    else
        out << u"-c"_s;
    if (action == u"save")
        out << u"-s"_s
            << u"%1/%2.png"_s.arg(config::Config::instance().paths().screenshotsDir(),
                   QDateTime::currentDateTime().toString(u"yyyyMMddHHmmss"));

    return QStringList{ region ? u"region"_s : u"screen"_s } + out;
}

QStringList record(const QStringList& args) {
    if (isNew(args, { u"start"_s, u"toggle"_s, u"stop"_s, u"pause"_s, u"resume"_s, u"toggle-pause"_s }))
        return args;

    QStringList out;
    bool region = false;
    for (qsizetype i = 0; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (isAny(arg, { u"-p"_s, u"--pause"_s }))
            return { u"toggle-pause"_s };

        if (isAny(arg, { u"-r"_s, u"--region"_s })) {
            region = true;
            if (const auto geometry = optionalValue(args, i); geometry && *geometry != u"slurp")
                out << u"-g"_s << *geometry;
        } else {
            out << arg;
        }
    }
    return QStringList{ u"toggle"_s, region ? u"region"_s : u"screen"_s } + out;
}

QStringList clipboard(const QStringList& args) {
    if (args.isEmpty())
        return { u"pick"_s };
    return isAny(args.first(), { u"-d"_s, u"--delete"_s }) ? QStringList{ u"delete"_s } : args;
}

QStringList emoji(const QStringList& args) {
    if (args.isEmpty() || isAny(args.first(), { u"-p"_s, u"--picker"_s }))
        return { u"pick"_s };
    return args.first() == u"--print" ? QStringList{ u"list"_s } : args;
}

QStringList wallpaper(const QStringList& args) {
    if (isNew(args, { u"get"_s, u"set"_s, u"random"_s }))
        return args;

    QStringList command{ u"get"_s };
    QStringList options;
    for (qsizetype i = 0; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (isAny(arg, { u"-f"_s, u"--file"_s })) {
            command = { u"set"_s };
            if (i + 1 < args.size())
                command << args[++i];
        } else if (isAny(arg, { u"-r"_s, u"--random"_s })) {
            command = { u"random"_s };
            if (const auto dir = optionalValue(args, i))
                command << *dir;
        } else if (isAny(arg, { u"-N"_s, u"--no-smart"_s })) {
            options << u"--no-smart"_s;
        } else if (isAny(arg, { u"-t"_s, u"--threshold"_s })) {
            ++i; // No longer filters by size
        } else if (!isAny(arg, { u"-n"_s, u"--no-filter"_s })) {
            options << arg;
        }
    }
    return command.first() == u"get" ? command + options : command.mid(0, 1) + options + command.mid(1);
}

QStringList scheme(const QStringList& args) {
    if (args.isEmpty())
        return args;

    // Variants of the dynamic scheme are its flavours now
    auto out = args;
    out.replaceInStrings(QRegularExpression(u"^(-v|--variants?)$"_s), u"-f"_s);
    out.removeAll(u"--notify"_s);
    if (out.first() == u"set" && (out.contains(u"-r") || out.contains(u"--random")))
        return { u"random"_s };
    return out;
}

} // namespace

QStringList translateLegacyArgs(QStringList args) {
    if (args.isEmpty())
        return args;

    const auto command = args.takeFirst();
    if (command == u"shell")
        args = shell(args);
    else if (command == u"screenshot")
        args = screenshot(args);
    else if (command == u"record")
        args = record(args);
    else if (command == u"clipboard")
        args = clipboard(args);
    else if (command == u"emoji")
        args = emoji(args);
    else if (command == u"wallpaper")
        args = wallpaper(args);
    else if (command == u"scheme")
        args = scheme(args);

    return QStringList{ command } + args;
}

} // namespace caelestia::cli::nyxelia
