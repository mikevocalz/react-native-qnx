/*
 * Drives the Qt Quick mounting layer with real facebook::react::
 * ShadowViewMutation values built through React Native's own static factories,
 * compiled against the installed React Native 0.86.2 headers.
 *
 * Host evidence only: the transactions are constructed here rather than pulled
 * from a running surface, and nothing has been cross-compiled for QNX.
 */

#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include "react-native-qnx/fabric/QtScrollEventThrottle.h"
#include "react-native-qnx/fabric/QtScrollSnap.h"
#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"

#include <react/renderer/mounting/ShadowView.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/components/scrollview/BaseScrollViewProps.h>
#include <react/renderer/graphics/Color.h>
#include <QColor>
#include <react/renderer/mounting/ShadowViewMutation.h>
#include <folly/dynamic.h>
#include <yoga/enums/Overflow.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QList>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>

#include <cmath>
#include <cstdlib>
#include <exception>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using facebook::react::ShadowView;
using facebook::react::ShadowViewMutation;
using rnqnx::fabric::MountError;
using rnqnx::fabric::MutationFailure;
using rnqnx::fabric::QtQuickMountingLayer;
using rnqnx::fabric::ShadowViewMutationAdapter;
using rnqnx::fabric::Tag;
using rnqnx::views::QtQuickItemFactory;

constexpr Tag kRootTag = 1;
constexpr const char* kViewSource = "import QtQuick\nRectangle { id: root; visible: true; property alias backgroundColor: root.color }\n";
// The View QML the playground host used before overflow was honoured: it
// clipped every View, so a default (visible) View must turn the clip off.
constexpr const char* kClippingViewSource =
    "import QtQuick\nRectangle { id: root; visible: true; clip: true; property alias backgroundColor: root.color }\n";
// ScrollView QML clips in QML itself; a style update must not undo that.
constexpr const char* kScrollViewSource = "import QtQuick\nFlickable { visible: true; clip: true }\n";

class TestFailure final : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

[[noreturn]] void fail(
    const char* expression,
    const char* file,
    int line,
    const std::string& detail = {}) {
  std::ostringstream message;
  message << file << ':' << line << ": check failed: " << expression;
  if (!detail.empty()) {
    message << " (" << detail << ')';
  }
  throw TestFailure(message.str());
}

#define EXPECT(expression)                    \
  do {                                       \
    if (!(expression)) {                     \
      fail(#expression, __FILE__, __LINE__); \
    }                                        \
  } while (false)

#define EXPECT_NO_FAILURES(failures)                                   \
  do {                                                                \
    if (!(failures).empty()) {                                        \
      fail(                                                           \
          #failures " is empty",                                      \
          __FILE__,                                                   \
          __LINE__,                                                   \
          (failures).front().detail.toStdString());                   \
    }                                                                 \
  } while (false)

ShadowView makeShadowView(
    Tag tag,
    const char* componentName,
    float x = 0.0F,
    float y = 0.0F,
    float width = 0.0F,
    float height = 0.0F) {
  ShadowView view;
  view.tag = tag;
  view.componentName = componentName;
  view.layoutMetrics.frame.origin.x = x;
  view.layoutMetrics.frame.origin.y = y;
  view.layoutMetrics.frame.size.width = width;
  view.layoutMetrics.frame.size.height = height;
  return view;
}

class Fixture {
 public:
  explicit Fixture(const char* viewSource = kViewSource)
      : factory_(engine_),
        layer_(factory_, *window_.contentItem(), kRootTag),
        adapter_(layer_) {
    factory_.registerType(QStringLiteral("View"), QByteArray(viewSource));
    adapter_.mapComponent(QStringLiteral("View"), QStringLiteral("View"));
    factory_.registerType(QStringLiteral("ScrollView"), QByteArray(kScrollViewSource));
    adapter_.mapComponent(QStringLiteral("ScrollView"), QStringLiteral("ScrollView"));
    adapter_.mapComponent(QStringLiteral("ScrollContentView"), QStringLiteral("View"));
  }

  ShadowViewMutationAdapter& adapter() { return adapter_; }
  QtQuickMountingLayer& layer() { return layer_; }
  QQuickItem& root() { return *window_.contentItem(); }

  int rootChildCount() { return static_cast<int>(root().childItems().size()); }

 private:
  QQmlEngine engine_;
  QQuickWindow window_;
  QtQuickItemFactory factory_;
  QtQuickMountingLayer layer_;
  ShadowViewMutationAdapter adapter_;
};

void createInsertMountsAndPositions() {
  Fixture fixture;
  const ShadowView view = makeShadowView(2, "View", 5.0F, 6.0F, 70.0F, 80.0F);

  const ShadowViewMutation::List mutations{
      ShadowViewMutation::CreateMutation(view),
      ShadowViewMutation::InsertMutation(kRootTag, view, 0),
  };

  EXPECT_NO_FAILURES(fixture.adapter().apply(mutations));

  QQuickItem* item = fixture.layer().itemForTag(2);
  EXPECT(item != nullptr);
  EXPECT(item->parentItem() == &fixture.root());
  // Create carries the first layout, so geometry is correct before any Update.
  EXPECT(item->x() == 5.0);
  EXPECT(item->y() == 6.0);
  EXPECT(item->width() == 70.0);
  EXPECT(item->height() == 80.0);
}

void insertOrderFollowsMutationIndex() {
  Fixture fixture;
  const ShadowView first = makeShadowView(2, "View");
  const ShadowView second = makeShadowView(3, "View");
  const ShadowView third = makeShadowView(4, "View");

  const ShadowViewMutation::List mutations{
      ShadowViewMutation::CreateMutation(first),
      ShadowViewMutation::CreateMutation(second),
      ShadowViewMutation::CreateMutation(third),
      ShadowViewMutation::InsertMutation(kRootTag, first, 0),
      ShadowViewMutation::InsertMutation(kRootTag, second, 1),
      ShadowViewMutation::InsertMutation(kRootTag, third, 1),
  };

  EXPECT_NO_FAILURES(fixture.adapter().apply(mutations));

  const QList<QQuickItem*> children = fixture.root().childItems();
  EXPECT(children.size() == 3);
  EXPECT(children.at(0) == fixture.layer().itemForTag(2));
  EXPECT(children.at(1) == fixture.layer().itemForTag(4));
  EXPECT(children.at(2) == fixture.layer().itemForTag(3));
}

void updateAppliesNewFrame() {
  Fixture fixture;
  const ShadowView before = makeShadowView(2, "View", 0.0F, 0.0F, 10.0F, 10.0F);
  const ShadowView after =
      makeShadowView(2, "View", 100.0F, 200.0F, 300.0F, 400.0F);

  EXPECT_NO_FAILURES(fixture.adapter().apply(ShadowViewMutation::List{
      ShadowViewMutation::CreateMutation(before),
      ShadowViewMutation::InsertMutation(kRootTag, before, 0),
  }));
  EXPECT_NO_FAILURES(fixture.adapter().apply(ShadowViewMutation::List{
      ShadowViewMutation::UpdateMutation(before, after, kRootTag),
  }));

  QQuickItem* item = fixture.layer().itemForTag(2);
  EXPECT(item->x() == 100.0);
  EXPECT(item->y() == 200.0);
  EXPECT(item->width() == 300.0);
  EXPECT(item->height() == 400.0);
}

void transparentAndRemovedBackgroundClearThePreviousFill() {
  Fixture fixture;
  auto selected = makeShadowView(2, "View", 0, 0, 100, 40);
  auto props = std::make_shared<facebook::react::ViewProps>();
  props->backgroundColor = facebook::react::colorFromRGBA(27, 83, 94, 255);
  selected.props = props;
  EXPECT_NO_FAILURES(fixture.adapter().apply({
      ShadowViewMutation::CreateMutation(selected),
      ShadowViewMutation::InsertMutation(kRootTag, selected, 0)}));
  auto* item = fixture.layer().itemForTag(2);
  EXPECT(item->property("backgroundColor").value<QColor>().alpha() == 255);
  for (bool explicitTransparent : {true, false}) {
    auto clear = selected;
    auto clearedProps = std::make_shared<facebook::react::ViewProps>();
    if (explicitTransparent) clearedProps->backgroundColor = facebook::react::clearColor();
    clear.props = clearedProps;
    EXPECT_NO_FAILURES(fixture.adapter().apply({ShadowViewMutation::UpdateMutation(selected, clear, kRootTag)}));
    EXPECT(item->property("backgroundColor").value<QColor>().alpha() == 0);
    EXPECT_NO_FAILURES(fixture.adapter().apply({ShadowViewMutation::UpdateMutation(clear, selected, kRootTag)}));
    EXPECT(item->property("backgroundColor").value<QColor>().alpha() == 255);
  }
}

ShadowView withOverflow(ShadowView view, facebook::yoga::Overflow overflow) {
  auto props = std::make_shared<facebook::react::ViewProps>();
  props->yogaStyle.setOverflow(overflow);
  view.props = props;
  return view;
}

void overflowDecidesWhetherAViewClips() {
  Fixture fixture(kClippingViewSource);
  using facebook::yoga::Overflow;
  // React Native's default is overflow: 'visible', so a View does not clip.
  const ShadowView visible = withOverflow(makeShadowView(2, "View", 0, 0, 100, 40), Overflow::Visible);
  EXPECT_NO_FAILURES(fixture.adapter().apply({
      ShadowViewMutation::CreateMutation(visible),
      ShadowViewMutation::InsertMutation(kRootTag, visible, 0)}));
  QQuickItem* item = fixture.layer().itemForTag(2);
  EXPECT(item != nullptr);
  EXPECT(!item->clip());

  const ShadowView hidden = withOverflow(visible, Overflow::Hidden);
  EXPECT_NO_FAILURES(fixture.adapter().apply({ShadowViewMutation::UpdateMutation(visible, hidden, kRootTag)}));
  EXPECT(item->clip());

  const ShadowView scroll = withOverflow(visible, Overflow::Scroll);
  EXPECT_NO_FAILURES(fixture.adapter().apply({ShadowViewMutation::UpdateMutation(hidden, scroll, kRootTag)}));
  EXPECT(item->clip());

  EXPECT_NO_FAILURES(fixture.adapter().apply({ShadowViewMutation::UpdateMutation(scroll, visible, kRootTag)}));
  EXPECT(!item->clip());

  // A View created with overflow: 'hidden' clips from its first frame.
  const ShadowView hiddenAtCreate = withOverflow(makeShadowView(3, "View", 0, 0, 10, 10), Overflow::Hidden);
  EXPECT_NO_FAILURES(fixture.adapter().apply({
      ShadowViewMutation::CreateMutation(hiddenAtCreate),
      ShadowViewMutation::InsertMutation(kRootTag, hiddenAtCreate, 1)}));
  EXPECT(fixture.layer().itemForTag(3)->clip());

  // The synchronous props path changes the clip only when it carries overflow.
  fixture.adapter().synchronouslyUpdateViewOnUIThread(2, folly::dynamic::object("overflow", "hidden"));
  EXPECT(item->clip());
  fixture.adapter().synchronouslyUpdateViewOnUIThread(2, folly::dynamic::object("opacity", 0.5));
  EXPECT(item->clip());
  fixture.adapter().synchronouslyUpdateViewOnUIThread(2, folly::dynamic::object("overflow", "visible"));
  EXPECT(!item->clip());
}

void overflowLeavesAScrollViewClipAlone() {
  Fixture fixture;
  // ViewProps stand in for ScrollViewProps: the adapter reads overflow from the
  // ViewProps base either way, and only the "View" QML type takes it.
  const ShadowView scrollView =
      withOverflow(makeShadowView(2, "ScrollView", 0, 0, 100, 40), facebook::yoga::Overflow::Visible);
  EXPECT_NO_FAILURES(fixture.adapter().apply({
      ShadowViewMutation::CreateMutation(scrollView),
      ShadowViewMutation::InsertMutation(kRootTag, scrollView, 0)}));
  QQuickItem* item = fixture.layer().itemForTag(2);
  EXPECT(item != nullptr);
  EXPECT(item->clip());
  EXPECT_NO_FAILURES(fixture.adapter().apply({ShadowViewMutation::UpdateMutation(scrollView, scrollView, kRootTag)}));
  EXPECT(item->clip());
}

// Runs the event loop until `done` holds or two seconds pass. Snap animations
// are driven by Qt's animation timer, so the test must let it tick.
bool runUntil(const std::function<bool()>& done) {
  QElapsedTimer clock;
  clock.start();
  while (!done() && clock.elapsed() < 2000) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
  }
  return done();
}

bool near(double actual, double expected) { return std::abs(actual - expected) < 0.5; }

/// ScrollView movement props reach the Flickable.
///
/// scrollEnabled, horizontal and decelerationRate become Flickable
/// properties; snapToOffsets moves the content to a snap point when movement
/// ends, honours snapToStart: false, and a flick goes to the next point in the
/// drag's direction. Flickable's movement signals are invoked directly, as the
/// QtReactHost scroll test does, so no real pointer input is needed.
void scrollViewPropsDriveFlickableMovement() {
  Fixture fixture;
  auto props = std::make_shared<facebook::react::BaseScrollViewProps>();
  props->scrollEnabled = false;
  props->decelerationRate = 0.99F;  // 'fast'
  props->snapToOffsets = {100.0F, 200.0F, 300.0F};
  props->snapToStart = false;
  ShadowView scrollView = makeShadowView(2, "ScrollView", 0, 0, 100, 50);
  scrollView.props = props;
  const ShadowView content = makeShadowView(3, "View", 0, 0, 100, 1000);
  EXPECT_NO_FAILURES(fixture.adapter().apply({
      ShadowViewMutation::CreateMutation(scrollView),
      ShadowViewMutation::InsertMutation(kRootTag, scrollView, 0),
      ShadowViewMutation::CreateMutation(content),
      ShadowViewMutation::InsertMutation(2, content, 0)}));
  QQuickItem* item = fixture.layer().itemForTag(2);
  EXPECT(item != nullptr);
  EXPECT(item->property("contentHeight").toDouble() == 1000.0);

  EXPECT(!item->property("interactive").toBool());
  EXPECT(item->property("flickableDirection").toInt() == 2);  // VerticalFlick
  EXPECT(std::abs(item->property("flickDeceleration").toDouble() - 10050.3) < 1.0);

  // Before the first offset with snapToStart: false the content scrolls freely.
  item->setProperty("contentY", 40.0);
  QMetaObject::invokeMethod(item, "movementEnded", Qt::DirectConnection);
  QCoreApplication::processEvents();
  EXPECT(near(item->property("contentY").toDouble(), 40.0));

  // Between offsets, the nearest one wins.
  item->setProperty("contentY", 130.0);
  QMetaObject::invokeMethod(item, "movementEnded", Qt::DirectConnection);
  EXPECT(runUntil([item] { return near(item->property("contentY").toDouble(), 100.0); }));

  // A flick goes on to the next offset in the drag's direction, even when a
  // nearer one is behind it.
  QMetaObject::invokeMethod(item, "dragStarted", Qt::DirectConnection);
  item->setProperty("contentY", 120.0);
  QMetaObject::invokeMethod(item, "flickStarted", Qt::DirectConnection);
  EXPECT(runUntil([item] { return near(item->property("contentY").toDouble(), 200.0); }));

  // Updates change the behaviour: horizontal locks the other axis and
  // scrollEnabled turns input back on.
  auto horizontal = std::make_shared<facebook::react::BaseScrollViewProps>();
  horizontal->horizontal = true;
  ShadowView updated = scrollView;
  updated.props = horizontal;
  EXPECT_NO_FAILURES(fixture.adapter().apply({ShadowViewMutation::UpdateMutation(scrollView, updated, kRootTag)}));
  EXPECT(item->property("interactive").toBool());
  EXPECT(item->property("flickableDirection").toInt() == 1);  // HorizontalFlick
}

void scrollSnapIntervalUsesBoundedArithmetic() {
  rnqnx::fabric::ScrollBehavior behavior;
  behavior.snapToInterval = 100.0;
  using rnqnx::fabric::snapTargetFor;
  EXPECT(snapTargetFor(behavior, 130, 0, 50, 950) == 100);
  EXPECT(snapTargetFor(behavior, 150, 0, 50, 950) == 100);
  EXPECT(snapTargetFor(behavior, 930, 0, 50, 950) == 950);
  EXPECT(snapTargetFor(behavior, 100, 1, 50, 950) == 200);
  EXPECT(snapTargetFor(behavior, 100, -1, 50, 950) == 0);
  EXPECT(snapTargetFor(behavior, 900, 1, 50, 950) == 950);
  // Tiny intervals must not allocate one entry per snap point or hang the GUI.
  behavior.snapToInterval = 1e-12;
  EXPECT(std::abs(snapTargetFor(behavior, 1234.0, 0, 50, 1e12) - 1234.0) < 1e-6);
  EXPECT(std::abs(snapTargetFor(behavior, 1234.0, 1, 50, 1e12) - 1234.5) < 1e-6);
  EXPECT(std::abs(snapTargetFor(behavior, 1234.0, -1, 50, 1e12) - 1233.5) < 1e-6);
  behavior.snapToOffsets = {std::numeric_limits<double>::quiet_NaN(), 100, 200};
  EXPECT(snapTargetFor(behavior, 130, 0, 50, 950) == 100);
  behavior.snapToOffsets = {std::numeric_limits<double>::infinity()};
  EXPECT(snapTargetFor(behavior, 130, 0, 50, 950) == 130);
}

/// snapToAlignment shifts the snapToInterval grid against the viewport, as on
/// iOS: center puts a point where an interval-wide item is centred, end where
/// it ends at the viewport's far edge. The adapter maps the prop, so a mounted
/// ScrollView snaps to the centred grid when movement ends.
void scrollSnapAlignmentShiftsTheIntervalGrid() {
  using rnqnx::fabric::SnapAlignment;
  using rnqnx::fabric::snapTargetFor;
  rnqnx::fabric::ScrollBehavior behavior;
  behavior.snapToInterval = 120.0;
  // Viewport 300: center shifts the grid by (300 - 120) / 2 = 90 (points 30,
  // 150, 270, ...), end by 300 - 120 = 180 (points 60, 180, 300, ...).
  EXPECT(snapTargetFor(behavior, 140, 0, 300, 1000) == 120);
  behavior.snapToAlignment = SnapAlignment::Center;
  EXPECT(snapTargetFor(behavior, 140, 0, 300, 1000) == 150);
  EXPECT(snapTargetFor(behavior, 140, 1, 300, 1000) == 150);
  EXPECT(snapTargetFor(behavior, 140, -1, 300, 1000) == 30);
  behavior.snapToAlignment = SnapAlignment::End;
  EXPECT(snapTargetFor(behavior, 140, 0, 300, 1000) == 180);
  EXPECT(snapTargetFor(behavior, 140, -1, 300, 1000) == 60);
  // The content's ends stay reachable.
  EXPECT(snapTargetFor(behavior, 5, 0, 300, 1000) == 0);
  EXPECT(snapTargetFor(behavior, 995, 0, 300, 1000) == 1000);

  Fixture fixture;
  auto props = std::make_shared<facebook::react::BaseScrollViewProps>();
  props->snapToInterval = 120.0F;
  props->snapToAlignment = facebook::react::ScrollViewSnapToAlignment::Center;
  ShadowView scrollView = makeShadowView(2, "ScrollView", 0, 0, 100, 300);
  scrollView.props = props;
  const ShadowView content = makeShadowView(3, "View", 0, 0, 100, 1300);
  EXPECT_NO_FAILURES(fixture.adapter().apply({
      ShadowViewMutation::CreateMutation(scrollView),
      ShadowViewMutation::InsertMutation(kRootTag, scrollView, 0),
      ShadowViewMutation::CreateMutation(content),
      ShadowViewMutation::InsertMutation(2, content, 0)}));
  QQuickItem* item = fixture.layer().itemForTag(2);
  EXPECT(item != nullptr);
  item->setProperty("contentY", 140.0);
  QMetaObject::invokeMethod(item, "movementEnded", Qt::DirectConnection);
  EXPECT(runUntil([item] { return near(item->property("contentY").toDouble(), 150.0); }));
}

/// Without disableIntervalMomentum a fast flick carries past the next snap
/// point to the one nearest where Flickable's deceleration would stop it; with
/// it, the flick stops at the next point from where it was released.
void scrollFlickMomentumHonoursDisableIntervalMomentum() {
  using rnqnx::fabric::flickSnapTargetFor;
  rnqnx::fabric::ScrollBehavior behavior;
  behavior.snapToInterval = 100.0;
  // 2000 px/s against 2000 px/s^2 travels 1000 px: from 120 it would stop at
  // 1120, nearest point 1100.
  EXPECT(flickSnapTargetFor(behavior, 120, 2000, 2000, 1, 50, 5000) == 1100);
  EXPECT(flickSnapTargetFor(behavior, 1120, -2000, 2000, -1, 50, 5000) == 100);
  // A slow flick still reaches the next point in its direction.
  EXPECT(flickSnapTargetFor(behavior, 120, 50, 2000, 1, 50, 5000) == 200);
  // Projection stops at the content's end.
  EXPECT(flickSnapTargetFor(behavior, 120, 20000, 2000, 1, 50, 5000) == 5000);
  behavior.disableIntervalMomentum = true;
  EXPECT(flickSnapTargetFor(behavior, 120, 2000, 2000, 1, 50, 5000) == 200);
  EXPECT(flickSnapTargetFor(behavior, 1120, -2000, 2000, -1, 50, 5000) == 1100);
}

/// A scroll that stops inside the scrollEventThrottle window still delivers
/// its last offset: the trailing timer emits once when the window runs out.
/// Waits on the event loop for the emission (bounded), then checks it did not
/// fire early and fired once.
void scrollThrottleTrailingEmissionFiresAfterTheWindow() {
  QObject parent;
  int emitted = 0;
  rnqnx::fabric::QtScrollEventThrottle throttle([&emitted] { ++emitted; }, &parent);
  throttle.setIntervalMs(80);
  QElapsedTimer clock;
  clock.start();
  throttle.notify();
  EXPECT(emitted == 1);
  throttle.notify();
  throttle.notify();
  EXPECT(emitted == 1);
  EXPECT(runUntil([&emitted] { return emitted == 2; }));
  EXPECT(clock.elapsed() >= 70);
  QCoreApplication::processEvents();
  EXPECT(emitted == 2);
}

/// The initial contentOffset prop is reached once the content is mounted, and
/// maintainVisibleContentPosition keeps the first visible child in place when
/// rows are prepended.
void scrollViewKeepsInitialOffsetAndVisibleContentPosition() {
  Fixture fixture;
  auto props = std::make_shared<facebook::react::BaseScrollViewProps>();
  props->contentOffset = {.x = 0, .y = 500};
  props->maintainVisibleContentPosition = facebook::react::ScrollViewMaintainVisibleContentPosition{};
  ShadowView scrollView = makeShadowView(2, "ScrollView", 0, 0, 100, 50);
  scrollView.props = props;
  const ShadowView container = makeShadowView(3, "View", 0, 0, 100, 1000);
  ShadowViewMutation::List mount{
      ShadowViewMutation::CreateMutation(scrollView),
      ShadowViewMutation::InsertMutation(kRootTag, scrollView, 0),
      ShadowViewMutation::CreateMutation(container)};
  // Ten 100 px rows. The container goes in last, as React's differ inserts a
  // parent after its children, so the content size grows in steps.
  for (int i = 0; i < 10; ++i) {
    const ShadowView row = makeShadowView(10 + i, "View", 0, 100.0F * static_cast<float>(i), 100, 100);
    mount.push_back(ShadowViewMutation::CreateMutation(row));
    mount.push_back(ShadowViewMutation::InsertMutation(3, row, i));
  }
  mount.push_back(ShadowViewMutation::InsertMutation(2, container, 0));
  EXPECT_NO_FAILURES(fixture.adapter().apply(mount));
  QQuickItem* item = fixture.layer().itemForTag(2);
  EXPECT(item != nullptr);
  EXPECT(item->property("contentHeight").toDouble() == 1000.0);
  EXPECT(item->property("contentY").toDouble() == 500.0);

  // Scrolled to row 3, prepend two rows: rows 10..19 move down 200 px and the
  // container grows. Row 13 must stay at the top of the viewport.
  item->setProperty("contentY", 300.0);
  ShadowViewMutation::List prepend;
  for (int i = 0; i < 2; ++i) {
    const ShadowView row = makeShadowView(30 + i, "View", 0, 100.0F * static_cast<float>(i), 100, 100);
    prepend.push_back(ShadowViewMutation::CreateMutation(row));
    prepend.push_back(ShadowViewMutation::InsertMutation(3, row, i));
  }
  for (int i = 0; i < 10; ++i) {
    const ShadowView before = makeShadowView(10 + i, "View", 0, 100.0F * static_cast<float>(i), 100, 100);
    const ShadowView after = makeShadowView(10 + i, "View", 0, 100.0F * static_cast<float>(i + 2), 100, 100);
    prepend.push_back(ShadowViewMutation::UpdateMutation(before, after, 3));
  }
  prepend.push_back(ShadowViewMutation::UpdateMutation(
      container, makeShadowView(3, "View", 0, 0, 100, 1200), 2));
  EXPECT_NO_FAILURES(fixture.adapter().apply(prepend));
  EXPECT(item->property("contentHeight").toDouble() == 1200.0);
  EXPECT(item->property("contentY").toDouble() == 500.0);
}

void removeThenDeleteUnmountsAndFrees() {
  Fixture fixture;
  const ShadowView view = makeShadowView(2, "View");

  EXPECT_NO_FAILURES(fixture.adapter().apply(ShadowViewMutation::List{
      ShadowViewMutation::CreateMutation(view),
      ShadowViewMutation::InsertMutation(kRootTag, view, 0),
  }));
  EXPECT(fixture.rootChildCount() == 1);

  EXPECT_NO_FAILURES(fixture.adapter().apply(ShadowViewMutation::List{
      ShadowViewMutation::RemoveMutation(kRootTag, view, 0),
      ShadowViewMutation::DeleteMutation(view),
  }));

  EXPECT(fixture.rootChildCount() == 0);
  EXPECT(fixture.layer().itemForTag(2) == nullptr);
  EXPECT(fixture.layer().mountedCount() == 1);
}

void nestedTransactionBuildsATree() {
  Fixture fixture;
  const ShadowView parent = makeShadowView(2, "View", 0.0F, 0.0F, 200.0F, 100.0F);
  const ShadowView child = makeShadowView(3, "View", 4.0F, 8.0F, 20.0F, 10.0F);

  EXPECT_NO_FAILURES(fixture.adapter().apply(ShadowViewMutation::List{
      ShadowViewMutation::CreateMutation(parent),
      ShadowViewMutation::CreateMutation(child),
      ShadowViewMutation::InsertMutation(kRootTag, parent, 0),
      ShadowViewMutation::InsertMutation(2, child, 0),
  }));

  QQuickItem* parentItem = fixture.layer().itemForTag(2);
  QQuickItem* childItem = fixture.layer().itemForTag(3);
  EXPECT(childItem->parentItem() == parentItem);
  EXPECT(childItem->x() == 4.0);
  EXPECT(fixture.rootChildCount() == 1);
}

void unmappedComponentIsReportedNotSkipped() {
  Fixture fixture;
  const ShadowView unmapped = makeShadowView(2, "Text");
  const ShadowView mapped = makeShadowView(3, "View");

  const std::vector<MutationFailure> failures =
      fixture.adapter().apply(ShadowViewMutation::List{
          ShadowViewMutation::CreateMutation(unmapped),
          ShadowViewMutation::CreateMutation(mapped),
          ShadowViewMutation::InsertMutation(kRootTag, mapped, 0),
      });

  EXPECT(failures.size() == 1);
  EXPECT(failures.front().error == MountError::UnknownComponentType);
  EXPECT(failures.front().tag == 2);
  EXPECT(failures.front().detail.contains(QStringLiteral("Text")));

  // The rest of the transaction still applied.
  EXPECT(fixture.layer().itemForTag(2) == nullptr);
  EXPECT(fixture.layer().itemForTag(3) != nullptr);
  EXPECT(fixture.rootChildCount() == 1);
}

void insertIntoMissingParentIsReported() {
  Fixture fixture;
  const ShadowView view = makeShadowView(2, "View");

  const std::vector<MutationFailure> failures =
      fixture.adapter().apply(ShadowViewMutation::List{
          ShadowViewMutation::CreateMutation(view),
          ShadowViewMutation::InsertMutation(99, view, 0),
      });

  EXPECT(failures.size() == 1);
  EXPECT(failures.front().error == MountError::UnknownParent);
  EXPECT(failures.front().tag == 2);
  EXPECT(fixture.rootChildCount() == 0);
}

struct TestCase {
  const char* name;
  std::function<void()> run;
};

}  // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);

  const std::vector<TestCase> tests{
      {"createInsertMountsAndPositions", createInsertMountsAndPositions},
      {"insertOrderFollowsMutationIndex", insertOrderFollowsMutationIndex},
      {"updateAppliesNewFrame", updateAppliesNewFrame},
      {"transparentAndRemovedBackgroundClearThePreviousFill", transparentAndRemovedBackgroundClearThePreviousFill},
      {"overflowDecidesWhetherAViewClips", overflowDecidesWhetherAViewClips},
      {"overflowLeavesAScrollViewClipAlone", overflowLeavesAScrollViewClipAlone},
      {"scrollViewPropsDriveFlickableMovement", scrollViewPropsDriveFlickableMovement},
      {"scrollSnapIntervalUsesBoundedArithmetic", scrollSnapIntervalUsesBoundedArithmetic},
      {"scrollSnapAlignmentShiftsTheIntervalGrid", scrollSnapAlignmentShiftsTheIntervalGrid},
      {"scrollFlickMomentumHonoursDisableIntervalMomentum", scrollFlickMomentumHonoursDisableIntervalMomentum},
      {"scrollThrottleTrailingEmissionFiresAfterTheWindow", scrollThrottleTrailingEmissionFiresAfterTheWindow},
      {"scrollViewKeepsInitialOffsetAndVisibleContentPosition",
       scrollViewKeepsInitialOffsetAndVisibleContentPosition},
      {"removeThenDeleteUnmountsAndFrees", removeThenDeleteUnmountsAndFrees},
      {"nestedTransactionBuildsATree", nestedTransactionBuildsATree},
      {"unmappedComponentIsReportedNotSkipped", unmappedComponentIsReportedNotSkipped},
      {"insertIntoMissingParentIsReported", insertIntoMissingParentIsReported},
  };

  int failed = 0;
  for (const auto& test : tests) {
    try {
      test.run();
      std::cout << "[PASS] " << test.name << '\n';
    } catch (const TestFailure& failure) {
      ++failed;
      std::cerr << "[FAIL] " << test.name << ": " << failure.what() << '\n';
    } catch (const std::exception& error) {
      ++failed;
      std::cerr << "[FAIL] " << test.name << ": " << error.what() << '\n';
    } catch (...) {
      ++failed;
      std::cerr << "[FAIL] " << test.name << ": unknown exception\n";
    }
  }

  if (failed != 0) {
    std::cerr << failed << " ShadowViewMutationAdapter host test(s) failed.\n";
    return EXIT_FAILURE;
  }

  std::cout << "All " << tests.size()
            << " ShadowViewMutationAdapter host tests passed.\n";
  return EXIT_SUCCESS;
}
