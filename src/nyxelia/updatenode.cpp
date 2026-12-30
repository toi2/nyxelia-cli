#include <caelestia/config/config.hpp>
#include <caelestia/dots/config.hpp>
#include <caelestia/dots/legacy.hpp>

#include <optional>

#include "common/error.hpp"
#include "common/output.hpp"
#include "dots/dots.hpp"
#include "nyxelia.hpp"

namespace caelestia::cli::nyxelia {

using Qt::StringLiterals::operator""_s;
namespace output = common::output;

namespace {

struct Args {
    std::optional<QString> source;
    std::optional<QString> branch;
    std::optional<QString> aurHelper;
    bool noUpgrade = false;
    bool noDots = false;
    bool noConfirm = false;
};

bool dotsInstalled() {
    return caelestia::dots::loadConfig() || caelestia::dots::legacy::detectState();
}

int run(const Args& args, const parser::Context&) {
    migrateLegacyConfig();
    const PackageArgs packages{ .aurHelper = args.aurHelper.value_or(QString()), .noConfirm = args.noConfirm };

    // System first, so Nyxelia is built against the new libraries
    if (!args.noUpgrade && !updateSystem(packages))
        return common::printError(u"Failed to update the system"_s, false);

    const auto ok = updatePackages(packages);

    int exit = 0;
    if (!args.noDots) {
        output::log(u"Updating the Caelestia dotfiles..."_s);
        if (dotsInstalled())
            exit = dots::run(dots::Command::Update, {
                                                        .config = {},
                                                        .source = args.source,
                                                        .branch = args.branch,
                                                        .noUpgrade = true,
                                                        .noConfirm = args.noConfirm,
                                                    });
        else
            output::info(u"The Caelestia dotfiles are not installed, skipping them"_s);
    }

    if (!ok)
        return common::printError(u"Nyxelia could not be fully updated, see the messages above"_s, false);
    return exit;
}

} // namespace

parser::NodePtr updateNode() {
    return parser::leaf<Args>({
        .name = u"update"_s,
        .help = u"update the system, Nyxelia and the Caelestia dotfiles"_s,
        .options = {
            parser::value(&Args::source, {}, u"source"_s, u"URL"_s, u"move to another dots source"_s),
            parser::value(&Args::branch, {}, u"branch"_s, u"NAME"_s, u"move to another dots branch"_s),
            parser::value(&Args::aurHelper, {}, u"aur-helper"_s, u"NAME"_s, u"the AUR helper to use"_s),
            parser::flag(&Args::noUpgrade, {}, u"no-upgrade"_s, u"do not upgrade system packages"_s),
            parser::flag(&Args::noDots, {}, u"no-dots"_s, u"do not update the dotfiles"_s),
            parser::flag(&Args::noConfirm, {}, u"noconfirm"_s, u"use defaults for all prompts"_s),
        },
        .run = run,
    });
}

} // namespace caelestia::cli::nyxelia
