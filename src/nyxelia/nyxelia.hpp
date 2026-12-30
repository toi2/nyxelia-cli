#pragma once

#include <qstring.h>
#include <qstringlist.h>

#include "parser/node.hpp"

namespace caelestia::cli::nyxelia {

// Translates the syntax of the 1.x (Python) CLI, so existing keybinds and scripts keep working
[[nodiscard]] QStringList translateLegacyArgs(QStringList args);

// Creates config.json from the settings of the 1.x CLI and dotfiles, if there is no usable one yet
void migrateLegacyConfig();

// Opens a page of the shell's launcher, returning whether that worked
bool openLauncher(const QString& function);

struct PackageArgs {
    QString aurHelper;
    bool noConfirm = false;
};

// Both return whether everything went well
bool updateSystem(const PackageArgs& args);
bool updatePackages(const PackageArgs& args);

[[nodiscard]] parser::NodePtr searchNode();
[[nodiscard]] parser::NodePtr updateNode();

} // namespace caelestia::cli::nyxelia
