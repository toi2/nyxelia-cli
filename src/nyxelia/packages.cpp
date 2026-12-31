#include <qdir.h>
#include <qelapsedtimer.h>
#include <qfile.h>
#include <qfileinfo.h>
#include <qprocess.h>
#include <qregularexpression.h>
#include <qstandardpaths.h>
#include <qtextstream.h>

#include <algorithm>
#include <optional>
#include <sys/ioctl.h>
#include <unistd.h>

#include "common/ansi.hpp"
#include "common/output.hpp"
#include "nyxelia.hpp"
#include "progress.hpp"

// Keeps the Nyxelia packages up to date from GitHub, or from the AUR if they were installed from there

namespace caelestia::cli::nyxelia {

using Qt::StringLiterals::operator""_s;
namespace output = common::output;

namespace {

constexpr QStringView k_repoUrl = u"https://github.com/toi2/%1.git";
constexpr QStringView k_shellPkg = u"nyxelia-shell";
constexpr QStringView k_cliPkg = u"nyxelia-cli";
constexpr QStringView k_libPkg = u"caelestia-lib";

struct Installed {
    QString name;
    QString version;
};

struct Output {
    int exit = -1;
    QString out;
    QString err;
};

// Runs a command attached to the terminal
bool run(const QString& program, const QStringList& args, const QString& dir = {}) {
    QProcess proc;
    proc.setProcessChannelMode(QProcess::ForwardedChannels);
    proc.setInputChannelMode(QProcess::ForwardedInputChannel);
    if (!dir.isEmpty())
        proc.setWorkingDirectory(dir);

    auto env = QProcessEnvironment::systemEnvironment();
    env.insert(u"PACMAN_AUTH"_s, u"sudo"_s); // Stop makepkg from resetting sudo
    proc.setProcessEnvironment(env);

    proc.start(program, args);
    proc.waitForFinished(-1);
    return proc.exitStatus() == QProcess::NormalExit && proc.error() != QProcess::FailedToStart && proc.exitCode() == 0;
}

int terminalColumns() {
    winsize size{};
    return ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 && size.ws_col > 0 ? size.ws_col : 80;
}

// Replaces the current line of the terminal
void showStatus(const QString& text) {
    QTextStream(stdout) << u"\r\x1b[K"_s
                        << common::ansi::styled(common::ansi::Bold | common::ansi::Blue, u":: "_s) << text;
}

void clearStatus() {
    QTextStream(stdout) << u"\r\x1b[K"_s;
}

// Runs makepkg with everything it prints going to a file, showing how far it is
bool runBuild(const QString& name, const QString& dir, const QString& log) {
    QFile pkgbuild(dir + u"/PKGBUILD"_s);
    static const QRegularExpression k_run(u"^\\s*cmake --build "_s, QRegularExpression::MultilineOption);
    const auto runs =
        pkgbuild.open(QIODevice::ReadOnly) ? QString::fromUtf8(pkgbuild.readAll()).count(k_run) : qsizetype{ 1 };

    const auto times = u"%1/%2-build.times"_s.arg(QFileInfo(log).path(), name);
    BuildProgress progress(static_cast<int>(runs), BuildProgress::load(times));

    QProcess proc;
    proc.setProcessChannelMode(QProcess::MergedChannels);
    proc.setStandardOutputFile(log);
    proc.setStandardInputFile(QProcess::nullDevice());
    proc.setWorkingDirectory(dir);

    QElapsedTimer timer;
    timer.start();
    const auto seconds = [&timer] {
        return static_cast<double>(timer.elapsed()) / 1000;
    };

    const bool terminal = isatty(STDOUT_FILENO) == 1;
    if (!terminal)
        output::info(u"Building %1. This takes a few minutes..."_s.arg(name));

    proc.start(u"makepkg"_s, { u"-f"_s, u"--noconfirm"_s });
    QFile written(log);
    bool finished = false;
    while (!finished) {
        finished = proc.waitForFinished(500) || proc.state() == QProcess::NotRunning;
        if (written.isOpen() || written.open(QIODevice::ReadOnly))
            progress.feed(written.readAll(), seconds());
        if (!terminal || finished)
            continue;

        if (!progress.started())
            showStatus(u"Preparing %1..."_s.arg(name).left(terminalColumns() - 4));
        else if (progress.compiled())
            showStatus(u"Packaging %1..."_s.arg(name).left(terminalColumns() - 4));
        else
            showStatus(progressLine(u"Building %1"_s.arg(name), progress.fraction(seconds()),
                progress.remaining(seconds()), terminalColumns() - 3));
    }
    if (terminal)
        clearStatus();

    if (proc.exitStatus() != QProcess::NormalExit || proc.error() == QProcess::FailedToStart || proc.exitCode() != 0)
        return false;
    BuildProgress::save(times, progress.finish(seconds()));
    output::info(u"Built %1 in %2"_s.arg(name, formatDuration(seconds())));
    return true;
}

QStringList lastLines(const QString& path, qsizetype count) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const auto lines = QString::fromUtf8(file.readAll()).split(u'\n', Qt::SkipEmptyParts);
    return lines.sliced(std::max<qsizetype>(0, lines.size() - count));
}

Output capture(const QString& program, const QStringList& args, const QString& dir = {}) {
    QProcess proc;
    if (!dir.isEmpty())
        proc.setWorkingDirectory(dir);
    proc.start(program, args);
    if (!proc.waitForFinished(-1) || proc.exitStatus() != QProcess::NormalExit)
        return {};
    return {
        .exit = proc.exitCode(),
        .out = QString::fromUtf8(proc.readAllStandardOutput()).trimmed(),
        .err = QString::fromUtf8(proc.readAllStandardError()).trimmed(),
    };
}

bool hasCommand(const QString& name) {
    return !QStandardPaths::findExecutable(name).isEmpty();
}

QString findHelper(const PackageArgs& args) {
    for (const auto& helper : { args.aurHelper, u"paru"_s, u"yay"_s }) {
        if (!helper.isEmpty() && hasCommand(helper))
            return helper;
    }
    return {};
}

QStringList confirmFlag(const PackageArgs& args) {
    return args.noConfirm ? QStringList{ u"--noconfirm"_s } : QStringList{};
}

// The installed version of our own package or its AUR variant
std::optional<Installed> installed(QStringView package) {
    const auto result = capture(u"pacman"_s, { u"-Q"_s, package.toString() });
    const auto name = result.out.section(u' ', 0, 0);
    if (result.exit != 0 || (name != package && name != package + u"-git"_s))
        return std::nullopt;
    return Installed{ .name = name, .version = result.out.section(u' ', 1, 1) };
}

qint64 buildDate(const QString& name, const QString& version) {
    QFile desc(u"/var/lib/pacman/local/%1-%2/desc"_s.arg(name, version));
    if (!desc.open(QIODevice::ReadOnly))
        return 0;
    static const QRegularExpression k_date(u"%BUILDDATE%\\n(\\d+)"_s);
    return k_date.match(QString::fromUtf8(desc.readAll())).captured(1).toLongLong();
}

// The library doesn't promise a stable ABI yet, so a new one needs a rebuild
bool builtBeforeLibrary(const Installed& package) {
    const auto lib = capture(u"pacman"_s, { u"-Q"_s, k_libPkg.toString() }).out;
    return buildDate(lib.section(u' ', 0, 0), lib.section(u' ', 1, 1)) > buildDate(package.name, package.version);
}

// Clones or updates our copy of the package's repo, returning its path if that worked
QString syncRepo(QStringView package) {
    const auto repo = u"%1/nyxelia/%2"_s.arg(
        QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/caelestia"_s, package);
    if (QFileInfo::exists(repo + u"/.git"_s)) {
        if (run(u"git"_s, { u"-C"_s, repo, u"fetch"_s, u"-q"_s, u"--tags"_s, u"origin"_s, u"main"_s }) &&
            run(u"git"_s, { u"-C"_s, repo, u"reset"_s, u"-q"_s, u"--hard"_s, u"FETCH_HEAD"_s }))
            return repo;
        return {};
    }

    QDir().mkpath(QFileInfo(repo).path());
    const auto url = k_repoUrl.toString().arg(package);
    return run(u"git"_s, { u"clone"_s, u"-q"_s, u"--branch"_s, u"main"_s, url, repo }) ? repo : QString();
}

bool needsUpdate(const QString& repo, const Installed& package) {
    static const QRegularExpression k_version(u"\\.r(\\d+)\\.([0-9a-f]{7,})-"_s);
    const auto match = k_version.match(package.version);
    if (!match.hasMatch())
        return true;

    const auto count = capture(u"git"_s, { u"-C"_s, repo, u"rev-list"_s, u"--count"_s, u"HEAD"_s }).out.toInt();
    if (count < match.captured(1).toInt())
        return false; // Never replace a newer local build
    if (builtBeforeLibrary(package))
        return true;

    // Changes to the docs don't affect the built package
    const auto diff = capture(u"git"_s, { u"-C"_s, repo, u"diff"_s, u"--name-only"_s, match.captured(2), u"HEAD"_s,
                                            u"--"_s, u"."_s, u":!*.md"_s, u":!.github"_s, u":!.gitignore"_s });
    return diff.exit != 0 || !diff.out.isEmpty();
}

bool installDependencies(const QString& dir, const PackageArgs& args) {
    const auto srcinfo = capture(u"makepkg"_s, { u"--printsrcinfo"_s }, dir).out;
    static const QRegularExpression k_depend(u"^\\s*(?:make)?depends = (\\S+)"_s, QRegularExpression::MultilineOption);

    QStringList wanted;
    for (const auto& match : k_depend.globalMatch(srcinfo))
        wanted << match.captured(1);
    if (wanted.isEmpty())
        return true;

    const auto missing =
        capture(u"pacman"_s, QStringList{ u"-T"_s, u"--"_s } + wanted).out.split(u'\n', Qt::SkipEmptyParts);
    if (missing.isEmpty())
        return true;

    const auto helper = findHelper(args);
    if (helper.isEmpty()) {
        // Only finds the ones in the repos
        return run(u"sudo"_s,
            QStringList{ u"pacman"_s, u"-S"_s, u"--needed"_s, u"--asdeps"_s } + confirmFlag(args) + missing);
    }
    return run(helper, QStringList{ u"-S"_s, u"--needed"_s, u"--asdeps"_s } + confirmFlag(args) + missing);
}

bool build(const QString& repo, const Installed& package, const PackageArgs& args) {
    if (package.name.endsWith(u"-git")) {
        // AUR helpers don't notice new commits by themselves, so ask for a rebuild
        const auto helper = findHelper(args);
        if (helper.isEmpty()) {
            output::warn(u"No AUR helper found"_s);
            return false;
        }
        return run(helper, QStringList{ u"-S"_s, u"--rebuild"_s } + confirmFlag(args) + QStringList{ package.name });
    }

    const auto dir = repo + u"/packaging"_s;
    const auto log = u"%1/../%2-build.log"_s.arg(repo, package.name);
    const auto old = QDir(dir).entryList({ u"*.pkg.tar*"_s }, QDir::Files);
    for (const auto& file : old)
        QFile::remove(dir + u'/' + file);
    if (!installDependencies(dir, args))
        return false;

    if (!runBuild(package.name, dir, log)) {
        output::warn(u"The build failed. The last lines of %1:"_s.arg(QDir::cleanPath(log)));
        for (const auto& line : lastLines(log, 15))
            output::info(line);
        return false;
    }

    // Nothing to ask here, this is the package the update is for
    QStringList files{ u"pacman"_s, u"-U"_s, u"--noconfirm"_s };
    const auto built = QDir(dir).entryInfoList({ u"*.pkg.tar*"_s }, QDir::Files);
    for (const auto& file : built) {
        if (!file.fileName().contains(u"-debug-"))
            files << file.absoluteFilePath();
    }
    output::info(u"Installing %1..."_s.arg(package.name));
    return run(u"sudo"_s, files);
}

// Whether a package is up to date afterwards. Sets updated if it was built
bool updatePackage(QStringView name, const PackageArgs& args, bool& updated) {
    const auto package = installed(name);
    if (!package) {
        output::info(u"%1 is not installed as a package, skipping"_s.arg(name));
        return true;
    }

    const auto repo = syncRepo(name);
    if (repo.isEmpty()) {
        output::warn(u"Unable to fetch %1, keeping %2"_s.arg(name, package->version));
        return false;
    }

    if (!needsUpdate(repo, *package)) {
        output::info(u"%1 is up to date (%2)"_s.arg(package->name, package->version));
        return true;
    }

    if (!build(repo, *package, args)) {
        output::warn(u"Failed to update %1, keeping %2"_s.arg(package->name, package->version));
        return false;
    }
    updated = true;
    return true;
}

bool repoPackagesUpToDate() {
    // Exits with 1 and prints nothing when there is nothing left to upgrade
    const auto result = capture(u"pacman"_s, { u"-Qun"_s });
    if ((result.exit != 0 && result.exit != 1) || !result.err.isEmpty())
        return false;

    const auto lines = result.out.split(u'\n', Qt::SkipEmptyParts);
    return std::ranges::all_of(lines, [](const QString& line) {
        return line.endsWith(u"[ignored]");
    });
}

} // namespace

bool updateSystem(const PackageArgs& args) {
    if (!hasCommand(u"pacman"_s))
        return true;

    output::log(u"Updating the system..."_s);
    const auto helper = findHelper(args);
    const auto flags = QStringList{ u"-Syu"_s } + confirmFlag(args);
    if (helper.isEmpty())
        return run(u"sudo"_s, QStringList{ u"pacman"_s } + flags);
    if (run(helper, flags))
        return true;

    // A single broken AUR package also fails the whole command. Only stop when the repo packages were not
    // updated, as building on top of that is a partial upgrade.
    if (!repoPackagesUpToDate())
        return false;
    output::warn(u"Some AUR packages failed to update, see the messages above. Continuing without them"_s);
    return true;
}

bool updatePackages(const PackageArgs& args) {
    output::log(u"Updating Nyxelia..."_s);
    if (!hasCommand(u"pacman"_s) || !hasCommand(u"makepkg"_s)) {
        output::info(u"Skipping the Nyxelia packages (not on Arch)"_s);
        return true;
    }

    bool ignored = false;
    bool shellUpdated = false;
    const auto cliOk = updatePackage(k_cliPkg, args, ignored);
    const auto shellOk = updatePackage(k_shellPkg, args, shellUpdated);

    if (shellUpdated) {
        output::info(u"Restarting the shell..."_s);
        // Through the installed binary, as this one may have just been replaced
        QProcess restart;
        restart.setStandardOutputFile(QProcess::nullDevice());
        restart.setStandardErrorFile(QProcess::nullDevice());
        restart.start(u"caelestia"_s, { u"shell"_s, u"restart"_s, u"-d"_s });
        restart.waitForFinished(-1);
    }
    return cliOk && shellOk;
}

} // namespace caelestia::cli::nyxelia
