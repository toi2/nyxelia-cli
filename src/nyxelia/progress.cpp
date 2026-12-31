#include "progress.hpp"

#include <qfile.h>
#include <qregularexpression.h>
#include <qsavefile.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace caelestia::cli::nyxelia {

using Qt::StringLiterals::operator""_s;

namespace {

// Time spent when an earlier build was this far
double timeAt(const QList<BuildProgress::Sample>& samples, double done) {
    BuildProgress::Sample before{ .done = 0, .seconds = 0 };
    for (const auto& sample : samples) {
        if (sample.done >= done) {
            const auto span = sample.done - before.done;
            const auto part = span > 0 ? (done - before.done) / span : 1;
            return before.seconds + (sample.seconds - before.seconds) * part;
        }
        before = sample;
    }
    return before.seconds;
}

} // namespace

BuildProgress::BuildProgress(int runs)
    : BuildProgress(runs, History{}) {}

BuildProgress::BuildProgress(int runs, History history)
    : m_runs(std::max(1, runs))
    , m_history(std::move(history)) {}

void BuildProgress::feed(const QByteArray& output, double seconds) {
    static const QRegularExpression k_step(u"^\\[(\\d+)/(\\d+)\\] "_s);

    m_partial += output;
    qsizetype start = 0;
    for (auto end = m_partial.indexOf('\n'); end >= 0; end = m_partial.indexOf('\n', start)) {
        const auto match = k_step.match(QString::fromUtf8(m_partial.sliced(start, end - start)));
        if (match.hasMatch())
            step(match.captured(1).toInt(), match.captured(2).toInt(), seconds);
        start = end + 1;
    }
    m_partial.remove(0, start);
}

void BuildProgress::step(int done, int total, double seconds) {
    if (total <= 0)
        return;
    if (done < m_done && m_run < m_runs - 1) {
        ++m_run;
        m_earlierSteps += m_total;
    }
    m_done = done;
    m_total = total;

    const auto now = stepFraction();
    if (m_samples.isEmpty() || now > m_samples.last().done)
        m_samples.append({ .done = now, .seconds = seconds });
}

bool BuildProgress::started() const {
    return m_total > 0;
}

bool BuildProgress::compiled() const {
    return started() && m_run == m_runs - 1 && m_done >= m_total;
}

double BuildProgress::stepFraction() const {
    return started() ? (m_run + std::min(1.0, static_cast<double>(m_done) / m_total)) / m_runs : 0;
}

int BuildProgress::steps() const {
    return m_earlierSteps + m_total;
}

bool BuildProgress::similar() const {
    // The steps of later runs aren't known yet, so only a build with a single run can be compared early
    if (m_history.samples.isEmpty() || !started())
        return false;
    if (m_run < m_runs - 1)
        return true;
    return std::abs(steps() - m_history.steps) <= m_history.steps / 4;
}

std::optional<double> BuildProgress::remaining(double seconds) const {
    if (!started())
        return std::nullopt;

    const auto done = stepFraction();
    if (similar()) {
        const auto total = m_history.samples.last().seconds;
        const auto then = timeAt(m_history.samples, done);
        // Follow the speed of this build once there is enough of it to tell
        const auto reached = m_samples.isEmpty() ? seconds : m_samples.last().seconds;
        const auto pace = then >= 20 ? std::clamp(reached / then, 0.5, 3.0) : 1.0;
        // A long step counts down as well
        return std::max(0.0, (total - then) * pace - (seconds - reached));
    }

    // The first steps are much quicker than the rest
    if (done < 0.2 || seconds < 5)
        return std::nullopt;
    return seconds / done * (1 - done);
}

double BuildProgress::fraction(double seconds) const {
    const auto left = similar() ? remaining(seconds) : std::nullopt;
    const auto now = left && seconds > 0 ? seconds / (seconds + *left) : stepFraction();
    return std::min(now, 0.99);
}

BuildProgress::History BuildProgress::finish(double seconds) const {
    if (!started() || steps() < m_history.steps * 3 / 4)
        return m_history;
    auto samples = m_samples;
    samples.append({ .done = 1, .seconds = seconds });
    return { .steps = steps(), .samples = samples };
}

BuildProgress::History BuildProgress::load(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};

    History history;
    history.steps = file.readLine().trimmed().toInt();
    Sample last{ .done = 0, .seconds = 0 };
    while (!file.atEnd()) {
        const auto parts = file.readLine().trimmed().split(' ');
        bool doneOk = false;
        bool secondsOk = false;
        const Sample sample{ .done = parts.value(0).toDouble(&doneOk), .seconds = parts.value(1).toDouble(&secondsOk) };
        if (!doneOk || !secondsOk || !(sample.done >= last.done && sample.done <= 1) || !(sample.seconds >= last.seconds) ||
            !std::isfinite(sample.seconds))
            return {};
        history.samples.append(sample);
        last = sample;
    }
    if (history.steps <= 0 || last.done < 1)
        return {};
    return history;
}

void BuildProgress::save(const QString& path, const History& history) {
    if (history.samples.isEmpty())
        return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QByteArray::number(history.steps) + '\n');
    for (const auto& sample : history.samples)
        file.write(QByteArray::number(sample.done, 'f', 4) + ' ' + QByteArray::number(sample.seconds, 'f', 1) + '\n');
    file.commit();
}

QString formatDuration(double seconds) {
    const auto total = std::max(0, static_cast<int>(std::lround(seconds)));
    if (total < 60)
        return u"%1 s"_s.arg(total);
    return total % 60 == 0 ? u"%1 min"_s.arg(total / 60) : u"%1 min %2 s"_s.arg(total / 60).arg(total % 60);
}

QString progressLine(const QString& label, double fraction, std::optional<double> remaining, int columns) {
    constexpr int k_minBar = 8;
    constexpr int k_maxBar = 30;

    const auto percent = u"%1%"_s.arg(static_cast<int>(fraction * 100), 3);
    QString time;
    if (remaining) {
        // Rounded, as it is only a guess
        const auto left = *remaining;
        if (left < 10)
            time = u"almost done"_s;
        else if (left < 60)
            time = u"~%1 s left"_s.arg(static_cast<int>(std::ceil(left / 10)) * 10);
        else
            time = u"~%1 min left"_s.arg(std::lround(left / 60));
    }

    // Leave the last column free, some terminals wrap when it is used
    auto space = columns - 1 - static_cast<int>(percent.size()) - 1;
    if (!time.isEmpty())
        space -= static_cast<int>(time.size()) + 2;
    auto text = label + u' ';
    if (space - text.size() < k_minBar)
        text.clear(); // The bar says more than the name
    const auto width = std::min(k_maxBar, space - static_cast<int>(text.size()));
    if (width >= k_minBar) {
        const auto filled = std::clamp(static_cast<int>(std::lround(fraction * width)), 0, width);
        text += QString(filled, u'\u2588') + QString(width - filled, u'\u2591') + u' ';
    }
    text += percent;
    if (!time.isEmpty())
        text += u"  "_s + time;
    return text.left(std::max(0, columns - 1));
}

} // namespace caelestia::cli::nyxelia
