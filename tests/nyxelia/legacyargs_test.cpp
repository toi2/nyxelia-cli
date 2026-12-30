#include <qtest.h>

#include "nyxelia/nyxelia.hpp"

using namespace caelestia::cli;

class LegacyArgsTest : public QObject {
    Q_OBJECT

private slots:
    void translate_data();
    void translate();
};

void LegacyArgsTest::translate_data() {
    QTest::addColumn<QString>("before");
    QTest::addColumn<QString>("after");

    const std::pair<const char*, const char*> cases[] = {
        { "shell", "shell start" },
        { "shell -d", "shell start -d" },
        { "shell -r -d", "shell restart -d" },
        { "shell -rd", "shell restart -d" },
        { "shell -k", "shell stop" },
        { "shell -l", "shell log" },
        { "shell -s", "shell ipc show" },
        { "shell -d --log-rules a=b", "shell start -d --log-rules a=b" },
        { "shell toaster error A B", "shell ipc toaster error A B" },
        { "shell wallpaper set -x", "shell ipc wallpaper set -x" },
        { "shell start -d", "shell start -d" },
        { "shell --help", "shell --help" },
        { "screenshot", "screenshot screen -c" },
        { "screenshot -r", "screenshot region -e" },
        { "screenshot -r -f", "screenshot region -e" },
        { "screenshot -r slurp -c", "screenshot region -c" },
        { "screenshot -r 1x1+2+3", "screenshot region -g 1x1+2+3 -e" },
        { "screenshot --action copy", "screenshot screen -c" },
        { "screenshot screen -c", "screenshot screen -c" },
        { "screenshot region -e", "screenshot region -e" },
        { "screenshot -s /tmp/a.png", "screenshot -s /tmp/a.png" },
        { "record", "record toggle screen" },
        { "record -s", "record toggle screen -s" },
        { "record -r", "record toggle region" },
        { "record -r -s -f 60", "record toggle region -s -f 60" },
        { "record -p", "record toggle-pause" },
        { "record stop", "record stop" },
        { "clipboard", "clipboard pick" },
        { "clipboard -d", "clipboard delete" },
        { "clipboard pick", "clipboard pick" },
        { "emoji", "emoji pick" },
        { "emoji -p", "emoji pick" },
        { "emoji --print", "emoji list" },
        { "emoji list", "emoji list" },
        { "wallpaper", "wallpaper get" },
        { "wallpaper -f /a.png", "wallpaper set /a.png" },
        { "wallpaper -f /a.png --no-smart", "wallpaper set --no-smart /a.png" },
        { "wallpaper -r /walls -n -t 0.5", "wallpaper random /walls" },
        { "wallpaper set /a.png", "wallpaper set /a.png" },
        { "scheme set -r", "scheme random" },
        { "scheme set -n dynamic -v tonalspot --notify", "scheme set -n dynamic -f tonalspot" },
        { "scheme get", "scheme get" },
        { "toggle music", "toggle music" },
        { "-v", "-v" },
    };
    for (const auto& [before, after] : cases)
        QTest::newRow(before) << before << after;
}

void LegacyArgsTest::translate() {
    QFETCH(QString, before);
    QFETCH(QString, after);
    QCOMPARE(nyxelia::translateLegacyArgs(before.split(u' ')), after.split(u' '));
}

QTEST_GUILESS_MAIN(LegacyArgsTest)
#include "legacyargs_test.moc"
