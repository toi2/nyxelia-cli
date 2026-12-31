#pragma once

#include <qbytearray.h>
#include <qlist.h>
#include <qstring.h>

#include <optional>

namespace caelestia::cli::nyxelia {

// Follows a build through the [done/total] lines ninja prints
class BuildProgress {
public:
    // How far the build was after some time
    struct Sample {
        double done;
        double seconds;
    };

    // The timings of an earlier build
    struct History {
        int steps = 0;
        QList<Sample> samples;
    };

    // runs is how many times the package calls ninja
    explicit BuildProgress(int runs = 1);
    BuildProgress(int runs, History history);

    void feed(const QByteArray& output, double seconds);

    [[nodiscard]] bool started() const;
    // Everything is compiled, only the package is left to make
    [[nodiscard]] bool compiled() const;

    // Both are guesses based on the earlier build if it was similar, or on the steps otherwise
    [[nodiscard]] double fraction(double seconds) const;
    [[nodiscard]] std::optional<double> remaining(double seconds) const;

    // The timings to use for the next build. Small rebuilds don't replace those of a full one
    [[nodiscard]] History finish(double seconds) const;

    [[nodiscard]] static History load(const QString& path);
    static void save(const QString& path, const History& history);

private:
    void step(int done, int total, double seconds);
    [[nodiscard]] double stepFraction() const;
    [[nodiscard]] int steps() const;
    [[nodiscard]] bool similar() const;

    int m_runs;
    History m_history;
    QByteArray m_partial;
    int m_run = 0;
    int m_done = 0;
    int m_total = 0;
    int m_earlierSteps = 0;
    double m_furthest = 0;
    QList<Sample> m_samples;
};

// "2 min 5 s"
[[nodiscard]] QString formatDuration(double seconds);

// A line that fits in the given number of columns
[[nodiscard]] QString progressLine(
    const QString& label, double fraction, std::optional<double> remaining, int columns);

} // namespace caelestia::cli::nyxelia
