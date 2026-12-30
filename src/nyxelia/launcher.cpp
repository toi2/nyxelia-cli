#include <qprocess.h>

#include "nyxelia.hpp"

namespace caelestia::cli::nyxelia {

using Qt::StringLiterals::operator""_s;

bool openLauncher(const QString& function) {
    QProcess qs;
    qs.setStandardOutputFile(QProcess::nullDevice());
    qs.setStandardErrorFile(QProcess::nullDevice());
    qs.start(u"qs"_s, { u"-c"_s, u"caelestia"_s, u"ipc"_s, u"call"_s, u"launcher"_s, function });
    return qs.waitForFinished(3000) && qs.exitStatus() == QProcess::NormalExit && qs.exitCode() == 0;
}

} // namespace caelestia::cli::nyxelia
