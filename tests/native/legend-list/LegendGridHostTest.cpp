// SPDX-License-Identifier: MIT
// @legendapp/list 4.0.0-next.9 over 10,000 items on the Qt/Hermes/Fabric host
// (apps/rn-playground/legend-grid.js): two- and four-column grids and a list
// with sticky headers, scrolled top to bottom by stepped native offsets and a
// Flickable fling, then back with scrollToOffset and scrollToIndex. After every
// settle each fully visible cell must show the colour of the item that belongs
// there (no blank and no stale cells), the mounted cell count must stay
// bounded, and nothing may be logged or rejected. Frame intervals during the
// fling are checked the way docs/releases/performance-budgets.json checks the
// host list-1000 workload: hostRunsPerCheck flings, median p95 against the
// ceiling. Host evidence only, not QNX.
#include "react-native-qnx/embed/CoreViewTypes.h"
#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/runtime/QtReactHost.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"

#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr facebook::react::SurfaceId kSurfaceId = 11;
constexpr int kCount = 10000;
constexpr double kRow = 60.0;
constexpr int kStickyEvery = 500;
constexpr int kWidth = 320;
constexpr int kHeight = 480;
// LegendList's default drawDistance in 4.0.0-next.9 (react-native.d.ts).
constexpr double kDrawDistance = 250.0;

void require(bool condition, const std::string& message) {
  if (!condition) throw std::runtime_error(message);
}

std::string readFile(const char* path) {
  QFile file(QString::fromUtf8(path));
  require(file.open(QIODevice::ReadOnly), std::string("cannot read ") + path);
  return file.readAll().toStdString();
}

#if defined(__SANITIZE_ADDRESS__)
#define RNQNX_LEGEND_GRID_ASAN 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define RNQNX_LEGEND_GRID_ASAN 1
#endif
#endif

// The host lane in performance-budgets.json is a Release-equivalent build. CI
// runs this test only in Debug builds with AddressSanitizer
// (RNQNX_ENABLE_HOST_SANITIZERS), where every frame costs more, so the lane's
// p95 ceiling does not apply there.
#if defined(NDEBUG) && !defined(RNQNX_LEGEND_GRID_ASAN)
constexpr bool kHostLaneBuild = true;
#else
constexpr bool kHostLaneBuild = false;
#endif

// The p95 ceiling for Debug and AddressSanitizer builds, from the budget
// file's ceilingRule (ceil(baseline.max * regressionFactor)). Baseline: the
// single-fling p95 of all three variants in Debug + ASan CI runs, 10.0 to
// 33.7 ms. macOS debug-sanitizers runs 52354345261, 52360156772, 52754103882,
// 52786699205, 52873760954, 52883715270, 52904978470 and 52929113968 gave
// LegendGrid4 19.8 to 29.1 ms, and one run reached 33.7 ms; Linux
// host-renderer runs 52913557176, 52919126348, 52920860843, 52929114052 and
// 52949510940 gave 16.7 to 21.7 ms. ceil(33.7 * 1.5) = 51.
constexpr double kInstrumentedP95CeilingMs = 51.0;

struct FrameBudget {
  double p95Ms;
  double maxMs;
  int runs;
  const char* lane;
};

/// The list workload's frame-interval ceilings (p95 and max) and the number of
/// runs a check takes. Read from the budget file so this check moves with it.
FrameBudget frameBudget() {
  const auto json = QJsonDocument::fromJson(QByteArray::fromStdString(readFile(RNQNX_PERFORMANCE_BUDGETS_PATH)));
  const auto metrics = json.object()["workloads"].toObject()["list-1000"].toObject()["metrics"].toObject();
  const auto ceiling = [&](const char* metric) {
    const double value =
        metrics[metric].toObject()["budgets"].toObject()["host"].toObject()["ceiling"].toDouble();
    require(value > 0, std::string("performance-budgets.json has no host ceiling for list-1000 ") + metric);
    return value;
  };
  const int runs = json.object()["method"].toObject()["hostRunsPerCheck"].toInt();
  require(runs > 0, "performance-budgets.json has no method.hostRunsPerCheck");
  if (kHostLaneBuild) return {ceiling("frameIntervalP95Ms"), ceiling("frameIntervalMaxMs"), runs, "host"};
  return {kInstrumentedP95CeilingMs, ceiling("frameIntervalMaxMs"), runs, "Debug/ASan"};
}

/// Nearest-rank percentile, as performance-budgets.json defines it.
double nearestRank(std::vector<double> values, double fraction) {
  std::sort(values.begin(), values.end());
  return values[static_cast<size_t>(std::ceil(fraction * values.size())) - 1];
}

struct Expected {
  int index;
  bool header;
};

class Fixture {
 public:
  Fixture(const std::string& bundle, const char* component, int columns, bool sticky)
      : columns_(columns), sticky_(sticky), component_(component) {
    rnqnx::embed::registerCoreViewTypes(factory_);
    adapter_.mapComponent(QStringLiteral("View"), QStringLiteral("View"));
    adapter_.mapComponent(QStringLiteral("ScrollView"), QStringLiteral("ScrollView"));
    adapter_.mapComponent(QStringLiteral("ScrollContentView"), QStringLiteral("View"));
    QObject::connect(&window_, &QQuickWindow::frameSwapped, &window_, [this] {
      if (recording_) {
        if (clock_.isValid()) intervals_.push_back(static_cast<double>(clock_.nsecsElapsed()) / 1e6);
        clock_.start();
      }
    }, Qt::DirectConnection);
    window_.resize(kWidth, kHeight);
    window_.setColor(Qt::black);
    host_.installTurboModuleBinding();
    host_.installComponentProvider();
    host_.installPlatformConstants();
    host_.installTimers();
    require(host_.evaluate(bundle, "legend-grid.bundle.js"), "bundle failed: " + host_.lastError().toStdString());
    window_.show();
    host_.startSurface(kSurfaceId, component, kWidth, kHeight);
    host_.setWindowSize(kWidth, kHeight, static_cast<float>(window_.devicePixelRatio()));
    pumpFor(300);
    flick_ = findFlickable(window_.contentItem());
    require(flick_ != nullptr, label("no ScrollView mounted"));
  }

  ~Fixture() { host_.stopSurface(kSurfaceId); }

  void pumpFor(int ms) {
    QElapsedTimer clock;
    clock.start();
    do {
      host_.runtime().drainMicrotasks();
      window_.update();
      host_.pumpEvents();
      require(host_.delegate().lastFailures().empty(), label("Fabric mount failed"));
    } while (clock.elapsed() < ms);
  }

  double contentY() const { return flick_->property("contentY").toDouble(); }
  double maxY() const { return flick_->property("contentHeight").toDouble() - flick_->height(); }

  void evaluate(const std::string& source) {
    require(host_.evaluate(source, "legend-grid-driver.js"), label(host_.lastError().toStdString()));
  }

  /// Item expected at viewport point (vx, vy) with the list scrolled to
  /// `scroll`, or index -1 when the point is past the data.
  Expected expectedAt(double vx, double scroll, double vy) const {
    const int row = static_cast<int>(std::floor((vy + scroll) / kRow));
    const int column = static_cast<int>(std::floor(vx / (flick_->width() / columns_)));
    const int index = row * columns_ + column;
    if (index >= kCount) return {-1, false};
    return {index, sticky_ && index % kStickyEvery == 0};
  }

  /// Empty when every fully visible cell shows its own colour.
  std::string cellProblem() {
    const QImage frame = window_.grabWindow();
    const double scale = frame.width() / static_cast<double>(window_.width());
    const QPointF origin = flick_->mapToScene(QPointF(0, 0));
    const double y = contentY();
    const double cellWidth = flick_->width() / columns_;
    const auto colourAt = [&](double vx, double vy) {
      return frame.pixelColor(static_cast<int>((origin.x() + vx) * scale),
                              static_cast<int>((origin.y() + vy) * scale));
    };
    const auto decode = [](const QColor& c) { return c.red() + c.green() * 256; };
    double firstTop = std::ceil(y / kRow) * kRow - y;
    if (sticky_) {
      // The pinned header covers the first row slot unless the next header is
      // pushing it out.
      const int topRow = static_cast<int>(std::floor(y / kRow));
      const bool pushing = (topRow + 1) % kStickyEvery == 0 && std::fmod(y, kRow) > 0.5;
      if (!pushing) {
        const int header = (topRow / kStickyEvery) * kStickyEvery;
        const QColor c = colourAt(flick_->width() / 2, kRow / 2);
        if (c.blue() != 100 || decode(c) != header) {
          return "sticky header " + std::to_string(header) + " not pinned at offset " + std::to_string(y) +
                 " (saw rgb " + std::to_string(c.red()) + "," + std::to_string(c.green()) + "," +
                 std::to_string(c.blue()) + ")";
        }
        firstTop = std::max(firstTop, kRow);
      }
    }
    int checked = 0;
    for (double top = firstTop; top + kRow <= flick_->height() + 0.5; top += kRow) {
      for (int column = 0; column < columns_; ++column) {
        const double vx = column * cellWidth + cellWidth / 2;
        const double vy = top + kRow / 2;
        const Expected expected = expectedAt(vx, y, vy);
        if (expected.index < 0) continue;
        const QColor c = colourAt(vx, vy);
        const int wantBlue = expected.header ? 100 : 200;
        if (c.blue() != wantBlue || decode(c) != expected.index) {
          const bool blank = c.red() == 0 && c.green() == 0 && c.blue() == 0;
          return std::string(blank ? "blank" : "wrong") + " cell for item " + std::to_string(expected.index) +
                 " at offset " + std::to_string(y) + " (saw rgb " + std::to_string(c.red()) + "," +
                 std::to_string(c.green()) + "," + std::to_string(c.blue()) + ")";
        }
        ++checked;
      }
    }
    if (checked < columns_ * 6) return "only " + std::to_string(checked) + " cells visible";
    return {};
  }

  int mountedCells() const {
    int count = 0;
    std::function<void(QQuickItem*)> walk = [&](QQuickItem* item) {
      for (QQuickItem* child : item->childItems()) {
        // A mounted row and everything it nests (the cell View plus each
        // registered view type's own decoration) share the row height, so a
        // matched subtree is one cell and is not walked further.
        if (std::abs(child->height() - kRow) < 0.5) {
          ++count;
          continue;
        }
        walk(child);
      }
    };
    walk(flick_->property("contentItem").value<QQuickItem*>());
    return count;
  }

  /// Cells LegendList may keep mounted for a 480 pt viewport: the rows in
  /// view plus drawDistance on each side, four times over for its spare pool
  /// and for jumps that fill a new window before releasing the old one. The
  /// point is a limit set by the viewport, not by the 10,000 items.
  int cellLimit() const {
    const int rows = static_cast<int>(std::ceil((kHeight + 2 * kDrawDistance) / kRow)) + 1;
    return 4 * rows * columns_ + (sticky_ ? 4 : 0);
  }

  void settle(const std::string& step) {
    QElapsedTimer clock;
    clock.start();
    std::string problem;
    do {
      pumpFor(50);
      problem = cellProblem();
    } while (!problem.empty() && clock.elapsed() < 4000);
    require(problem.empty(), label(step + ": " + problem));
    const int cells = mountedCells();
    maxCells_ = std::max(maxCells_, cells);
    require(cells <= cellLimit(), label(step + ": " + std::to_string(cells) + " mounted cells, limit " +
                                        std::to_string(cellLimit())));
  }

  void scrollToIndex(int index, const std::string& step) {
    evaluate("__rnqnxLegendGrid.scrollToIndex(" + std::to_string(index) + ");");
    settle(step);
    const double want = std::min(std::floor(index / columns_) * kRow, maxY());
    require(std::abs(contentY() - want) < 1.0, label(step + ": offset " + std::to_string(contentY()) +
                                                     ", expected " + std::to_string(want)));
  }

#ifdef RNQNX_ENABLE_WHEEL_KEYS
  void wheelRoundTrip() {
    window_.requestActivate();
    pumpFor(50);
    require(flick_->hasActiveFocus(), label("list lacks initial wheel focus"));
    for (const auto key : {Qt::Key_Down, Qt::Key_Up}) {
      for (const auto type : {QEvent::KeyPress, QEvent::KeyRelease}) {
        QKeyEvent event(type, key, Qt::NoModifier);
        QCoreApplication::sendEvent(&window_, &event);
      }
      pumpFor(250);
      settle("wheel detent");
      const double expected = key == Qt::Key_Down ? 100.0 : 0.0;
      require(std::abs(contentY() - expected) < 1.0, label("unexpected wheel offset"));
    }
  }
#endif

  /// Stepped native offsets from top to bottom, 20 rows per step: the whole
  /// 10,000 items pass through the window, far faster than any fling.
  void stepToBottom() {
    const double end = maxY();
    require(std::abs(flick_->property("contentHeight").toDouble() -
                     std::ceil(kCount / static_cast<double>(columns_)) * kRow) < 1.0,
            label("content height does not match estimatedItemSize layout"));
    for (double y = 0; y < end; y += 20 * kRow) {
      flick_->setProperty("contentY", y);
      pumpFor(16);
      const int cells = mountedCells();
      maxCells_ = std::max(maxCells_, cells);
      require(cells <= cellLimit(), label("while scrolling: " + std::to_string(cells) + " mounted cells"));
    }
    flick_->setProperty("contentY", end);
    settle("stepped scroll to bottom");
  }

  /// Qt's own momentum: Flickable::flick at its default maximum velocity
  /// (2500 pt/s) from the middle of the list. Frame intervals are recorded
  /// from the first swap after the flick until it stops.
  void fling(double budget) {
    flick_->setProperty("contentY", std::floor(maxY() / 2 / kRow) * kRow);
    settle("before fling");
    intervals_.clear();
    clock_.invalidate();
    recording_ = true;
    QMetaObject::invokeMethod(flick_, "flick", Qt::DirectConnection, Q_ARG(qreal, 0), Q_ARG(qreal, -2500));
    QElapsedTimer clock;
    clock.start();
    do {
      host_.runtime().drainMicrotasks();
      host_.pumpEvents();
      require(host_.delegate().lastFailures().empty(), label("Fabric mount failed"));
    } while (flick_->property("moving").toBool() && clock.elapsed() < 6000);
    recording_ = false;
    require(!flick_->property("moving").toBool(), label("fling did not stop"));
    pastBudget_ = static_cast<int>(std::count_if(intervals_.begin(), intervals_.end(), [budget](double ms) {
      return ms > budget;
    }));
    worstMs_ = intervals_.empty() ? 0 : *std::max_element(intervals_.begin(), intervals_.end());
    frames_ = static_cast<int>(intervals_.size());
    require(frames_ >= 30, label("only " + std::to_string(frames_) + " frames during the fling"));
    p95Ms_ = nearestRank(intervals_, 0.95);
    settle("after fling");
  }

  void checkLogs() {
    evaluate(
        "if (__rnqnxLegendGrid.logs.length || __rnqnxLegendGrid.rejections.length) throw new Error("
        "JSON.stringify({logs: __rnqnxLegendGrid.logs, rejections: __rnqnxLegendGrid.rejections}));");
    require(host_.javaScriptErrors().empty(), label("JavaScript error reported"));
  }

  std::string label(const std::string& message) const { return std::string(component_) + ": " + message; }

  int pastBudget_ = 0;
  int frames_ = 0;
  double worstMs_ = 0;
  double p95Ms_ = 0;
  int maxCells_ = 0;

 private:
  static QQuickItem* findFlickable(QQuickItem* item) {
    for (QQuickItem* child : item->childItems()) {
      if (child->inherits("QQuickFlickable")) return child;
      if (QQuickItem* found = findFlickable(child)) return found;
    }
    return nullptr;
  }

  int columns_;
  bool sticky_;
  const char* component_;
  QQuickWindow window_;
  QQmlEngine engine_;
  rnqnx::views::QtQuickItemFactory factory_{engine_};
  rnqnx::fabric::QtQuickMountingLayer layer_{factory_, *window_.contentItem(), kSurfaceId};
  rnqnx::fabric::ShadowViewMutationAdapter adapter_{layer_};
  rnqnx::runtime::QtReactHost host_{adapter_};
  QQuickItem* flick_ = nullptr;
  bool recording_ = false;
  QElapsedTimer clock_;
  std::vector<double> intervals_;
};

void runVariant(const std::string& bundle, const char* component, int columns, bool sticky,
                const FrameBudget& budget) {
  Fixture fixture(bundle, component, columns, sticky);
  fixture.settle("first render");
#ifdef RNQNX_ENABLE_WHEEL_KEYS
  fixture.wheelRoundTrip();
#endif
  fixture.stepToBottom();
  fixture.evaluate("__rnqnxLegendGrid.scrollToOffset(0);");
  fixture.settle("scrollToOffset(0)");
  require(fixture.contentY() < 1.0, fixture.label("scrollToOffset(0) did not reach the top"));
  // The budget file's checkRule: hostRunsPerCheck runs, median against the
  // ceiling. One fling's p95 is its fourth-worst frame of about 75, so a
  // single run moves with whatever else the runner is doing.
  std::vector<double> p95s;
  for (int run = 1; run <= budget.runs; ++run) {
    fixture.fling(budget.maxMs);
    p95s.push_back(fixture.p95Ms_);
    std::printf("RNQNX_LEGEND_GRID %s fling %d/%d frames=%d p95Ms=%.1f worstMs=%.1f pastMaxCeiling=%d (ceiling %.0f)\n",
                component, run, budget.runs, fixture.frames_, fixture.p95Ms_, fixture.worstMs_, fixture.pastBudget_,
                budget.maxMs);
  }
  const double medianP95 = nearestRank(p95s, 0.5);
  fixture.scrollToIndex(7777, "scrollToIndex(7777)");
  fixture.scrollToIndex(kCount - 1, "scrollToIndex(9999)");
  fixture.scrollToIndex(1234, "scrollToIndex(1234)");
  fixture.scrollToIndex(0, "scrollToIndex(0)");
  fixture.checkLogs();
  std::printf("RNQNX_LEGEND_GRID %s columns=%d medianP95Ms=%.1f of %d flings (%s ceiling %.0f) "
              "maxCells=%d cellLimit=%d\n",
              component, columns, medianP95, budget.runs, budget.lane, budget.p95Ms, fixture.maxCells_,
              fixture.cellLimit());
  std::fflush(stdout);
  // The budget file compares the median p95 with its ceiling, so this does
  // too. The frames past the max ceiling are reported per fling.
  require(medianP95 <= budget.p95Ms,
          fixture.label("median fling p95 frame interval " + std::to_string(medianP95) + " ms exceeds the " +
                        budget.lane + " " + std::to_string(static_cast<int>(budget.p95Ms)) + " ms ceiling"));
}

}  // namespace

int main(int argc, char** argv) {
  qputenv("QT_QUICK_BACKEND", "software");
  QGuiApplication app(argc, argv);
  try {
    const std::string bundle = readFile(RNQNX_LEGEND_GRID_BUNDLE_PATH);
    const FrameBudget budget = frameBudget();
    runVariant(bundle, "LegendGrid2", 2, false, budget);
    runVariant(bundle, "LegendGrid4", 4, false, budget);
    runVariant(bundle, "LegendGridSticky", 1, true, budget);
  } catch (const std::exception& error) {
    std::fprintf(stderr, "RNQNX_LEGEND_GRID_ERROR %s\n", error.what());
    return 1;
  }
  std::printf("RNQNX_LEGEND_GRID_OK 10,000 items, 2 and 4 columns and sticky headers; Qt/Hermes host only\n");
  return 0;
}
