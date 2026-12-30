#include <qjsonarray.h>
#include <qjsondocument.h>
#include <qjsonobject.h>
#include <qprocess.h>
#include <qurl.h>

#include <caelestia/ipc/client.hpp>

#include <variant>

#include "common/error.hpp"
#include "common/notify.hpp"
#include "nyxelia.hpp"

namespace caelestia::cli::nyxelia {

using Qt::StringLiterals::operator""_s;

namespace {

int fail(const QString& msg, const parser::Context& context) {
    common::notify::send({
        .summary = u"Image search failed"_s,
        .body = msg,
        .image = {},
        .actions = {},
        .hints = {},
        .urgency = common::notify::Urgency::Critical,
    });
    return common::printError(msg, context.json);
}

// Google Lens needs a public URL, so the image goes through a temporary file host
QString upload(const QString& path) {
    QProcess curl;
    curl.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    curl.start(u"curl"_s, { u"-sSf"_s, u"--connect-timeout"_s, u"5"_s, u"--max-time"_s, u"15"_s, u"-F"_s,
                              u"files[]=@%1"_s.arg(path), u"https://uguu.se/upload"_s });
    curl.waitForFinished(-1);
    if (curl.exitStatus() != QProcess::NormalExit || curl.exitCode() != 0)
        return {};

    const auto files = QJsonDocument::fromJson(curl.readAllStandardOutput()).object().value(u"files").toArray();
    return files.isEmpty() ? QString() : files.first().toObject().value(u"url").toString();
}

int run(const parser::NoArgs&, const parser::Context& context) {
    const auto result = ipc::screenshot(false);
    if (const auto* err = std::get_if<ipc::Error>(&result)) {
        if (*err == ipc::Error::Cancelled)
            return 0;
        return fail(common::messageForError(*err), context);
    }

    const auto url = upload(std::get<ipc::SaveResult>(result).file);
    if (url.isEmpty())
        return fail(u"Unable to upload the image"_s, context);

    const auto query = QString::fromLatin1(QUrl::toPercentEncoding(url));
    if (!QProcess::startDetached(u"xdg-open"_s, { u"https://lens.google.com/uploadbyurl?url="_s + query }))
        return fail(u"Unable to open the browser"_s, context);
    return 0;
}

} // namespace

parser::NodePtr searchNode() {
    return parser::leaf<parser::NoArgs>({
        .name = u"search"_s,
        .help = u"search the web with a region of the screen"_s,
        .run = run,
    });
}

} // namespace caelestia::cli::nyxelia
