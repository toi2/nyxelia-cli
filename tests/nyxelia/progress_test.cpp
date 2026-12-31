#include <qtemporarydir.h>
#include <qtest.h>

#include "nyxelia/progress.hpp"

using namespace caelestia::cli::nyxelia;
using Qt::StringLiterals::operator""_s;

class ProgressTest : public QObject {
    Q_OBJECT

private slots:
    void steps();
    void splitLines();
    void severalRuns();
    void history();
    void smallRebuild();
    void saveAndLoad();
    void brokenFile();
    void line();
};

namespace {

QByteArray stepLine(int done, int total) {
    return "[" + QByteArray::number(done) + "/" + QByteArray::number(total) + "] Building\n";
}

// The first half takes 10 seconds, the second half 90
BuildProgress::History slowEnd() {
    return { .steps = 100, .samples = { { .done = 0.5, .seconds = 10 }, { .done = 1, .seconds = 100 } } };
}

} // namespace

void ProgressTest::steps() {
    BuildProgress progress;
    progress.feed("-- Configuring [1/2] things\n", 1);
    QVERIFY(!progress.started());
    QVERIFY(!progress.remaining(1));

    progress.feed(stepLine(10, 100), 2);
    QVERIFY(progress.started());
    QCOMPARE(progress.fraction(2), 0.1);
    QVERIFY(!progress.remaining(2)); // Too early to tell

    progress.feed(stepLine(50, 100), 60);
    QCOMPARE(progress.fraction(60), 0.5);
    QCOMPARE(*progress.remaining(60), 60.0);

    progress.feed(stepLine(100, 100), 120);
    QVERIFY(progress.compiled());
    QCOMPARE(progress.fraction(120), 0.99);
}

void ProgressTest::splitLines() {
    BuildProgress progress;
    progress.feed("[5", 1);
    QVERIFY(!progress.started());
    progress.feed("0/100] Buil", 1);
    progress.feed("ding\n", 1);
    QCOMPARE(progress.fraction(1), 0.5);
}

void ProgressTest::severalRuns() {
    BuildProgress progress(2);
    progress.feed(stepLine(40, 40), 5);
    QVERIFY(!progress.compiled());
    QCOMPARE(progress.fraction(5), 0.5);
    progress.feed(stepLine(1, 100), 6);
    QCOMPARE(progress.fraction(6), 0.505);
    progress.feed(stepLine(100, 100), 20);
    QVERIFY(progress.compiled());
    QCOMPARE(progress.finish(20).steps, 140);
}

void ProgressTest::history() {
    BuildProgress progress(1, slowEnd());
    progress.feed(stepLine(50, 100), 10);
    QCOMPARE(*progress.remaining(10), 90.0);
    QCOMPARE(progress.fraction(10), 0.1);
    QCOMPARE(*progress.remaining(15), 85.0); // Counts down during a long step

    // Twice as slow this time
    progress.feed(stepLine(75, 100), 110);
    QCOMPARE(*progress.remaining(110), 90.0);
}

void ProgressTest::smallRebuild() {
    BuildProgress progress(1, slowEnd());
    progress.feed(stepLine(5, 10), 6);
    QCOMPARE(progress.fraction(6), 0.5);
    QCOMPARE(*progress.remaining(6), 6.0);
    progress.feed(stepLine(10, 10), 12);
    QCOMPARE(progress.finish(13).steps, 100);
}

void ProgressTest::saveAndLoad() {
    const QTemporaryDir dir;
    const auto path = dir.filePath(u"times"_s);
    BuildProgress progress;
    progress.feed(stepLine(1, 3), 1);
    progress.feed(stepLine(3, 3), 8);
    BuildProgress::save(path, progress.finish(10));

    const auto loaded = BuildProgress::load(path);
    QCOMPARE(loaded.steps, 3);
    QCOMPARE(loaded.samples.last().done, 1.0);
    QCOMPARE(loaded.samples.last().seconds, 10.0);
}

void ProgressTest::brokenFile() {
    const QTemporaryDir dir;
    const auto path = dir.filePath(u"times"_s);
    QVERIFY(BuildProgress::load(path).samples.isEmpty());
    for (const auto* content : { "", "5\n", "x\n1 2\n", "5\n0.5 9\n1 2\n", "5\n0.5 2\n", "5\nnan nan\n1 5\n" }) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(content);
        file.close();
        QVERIFY2(BuildProgress::load(path).samples.isEmpty(), content);
    }
}

void ProgressTest::line() {
    QCOMPARE(formatDuration(45), u"45 s"_s);
    QCOMPARE(formatDuration(120), u"2 min"_s);
    QCOMPARE(formatDuration(125), u"2 min 5 s"_s);

    const auto wide = progressLine(u"Building nyxelia-shell"_s, 0.5, 125, 100);
    QVERIFY(wide.startsWith(u"Building nyxelia-shell "));
    QVERIFY(wide.endsWith(u" 50%  ~2 min left"));
    for (int columns = 1; columns < 120; ++columns)
        QVERIFY(progressLine(u"Building nyxelia-shell"_s, 0.5, 125, columns).size() < std::max(columns, 1));
}

QTEST_GUILESS_MAIN(ProgressTest)
#include "progress_test.moc"
