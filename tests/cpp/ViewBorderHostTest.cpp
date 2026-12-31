// SPDX-License-Identifier: MIT
/*
 * Renders React Native Views with per-edge borders through the real adapter,
 * mounting layer and View QML, then reads the pixels back. A View with only
 * some border edges must draw only those edges, in their own colours; a
 * uniform border must keep the Rectangle path it always had. A TextInput, which
 * draws its background and border with its own Rectangle, takes the same
 * per-edge path.
 *
 * Host evidence only (Qt Quick software backend, offscreen platform). It does
 * not prove a QNX or R1 run.
 */

#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"
#include "react-native-qnx/views/QtTextInputQml.h"
#include "react-native-qnx/views/QtViewQml.h"

#include <react/renderer/components/iostextinput/TextInputProps.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/graphics/Color.h>
#include <react/renderer/graphics/ValueUnit.h>
#include <react/renderer/mounting/ShadowView.h>
#include <react/renderer/mounting/ShadowViewMutation.h>
#include <yoga/enums/Edge.h>
#include <yoga/style/StyleLength.h>

#include <QByteArray>
#include <QColor>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QImage>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>

#include <cstdlib>
#include <exception>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using facebook::react::ShadowView;
using facebook::react::ShadowViewMutation;
using facebook::yoga::Edge;
using facebook::yoga::StyleLength;
using rnqnx::fabric::QtQuickMountingLayer;
using rnqnx::fabric::ShadowViewMutationAdapter;
using rnqnx::fabric::Tag;
using rnqnx::views::QtQuickItemFactory;

constexpr Tag kRootTag = 1;
constexpr Tag kViewTag = 2;
const QColor kPage(Qt::white);
const QColor kRed(255, 0, 0);
const QColor kBlue(0, 0, 255);

class TestFailure final : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

[[noreturn]] void fail(const char* expression, const char* file, int line, const std::string& detail = {}) {
  std::ostringstream message;
  message << file << ':' << line << ": check failed: " << expression;
  if (!detail.empty()) {
    message << " (" << detail << ')';
  }
  throw TestFailure(message.str());
}

#define EXPECT(expression)                   \
  do {                                       \
    if (!(expression)) {                     \
      fail(#expression, __FILE__, __LINE__); \
    }                                        \
  } while (false)

#define EXPECT_NO_FAILURES(failures)                                                              \
  do {                                                                                            \
    if (!(failures).empty()) {                                                                    \
      fail(#failures " is empty", __FILE__, __LINE__, (failures).front().detail.toStdString()); \
    }                                                                                             \
  } while (false)

// One border edge as React Native style props set it: a width and, when not
// empty, a colour.
struct Side {
  float width{0.0F};
  std::optional<QColor> color;
};

struct Border {
  Side top;
  Side right;
  Side bottom;
  Side left;
};

facebook::react::SharedColor toShared(const QColor& color) {
  return facebook::react::colorFromRGBA(
      static_cast<uint8_t>(color.red()), static_cast<uint8_t>(color.green()),
      static_cast<uint8_t>(color.blue()), static_cast<uint8_t>(color.alpha()));
}

// Sets the border props shared by View and TextInput.
void applyBorder(facebook::react::ViewProps& props, const Border& border, float radius) {
  const auto apply = [&props](Edge edge, const Side& side, std::optional<facebook::react::SharedColor>& slot) {
    if (side.width > 0) {
      props.yogaStyle.setBorder(edge, StyleLength::points(side.width));
    }
    if (side.color) {
      slot = toShared(*side.color);
    }
  };
  apply(Edge::Top, border.top, props.borderColors.top);
  apply(Edge::Right, border.right, props.borderColors.right);
  apply(Edge::Bottom, border.bottom, props.borderColors.bottom);
  apply(Edge::Left, border.left, props.borderColors.left);
  if (radius > 0) {
    props.borderRadii.all = facebook::react::ValueUnit{radius, facebook::react::UnitType::Point};
  }
}

// A 40 by 40 host view at (10, 10) with the given border and a transparent fill.
ShadowView borderedHostView(const char* componentName,
                            std::shared_ptr<facebook::react::ViewProps> props) {
  ShadowView view;
  view.tag = kViewTag;
  view.componentName = componentName;
  view.layoutMetrics.frame.origin = {10, 10};
  view.layoutMetrics.frame.size = {40, 40};
  view.props = std::move(props);
  return view;
}

ShadowView borderedView(const Border& border, float radius = 0.0F) {
  auto props = std::make_shared<facebook::react::ViewProps>();
  applyBorder(*props, border, radius);
  return borderedHostView("View", std::move(props));
}

// An empty, unfocused TextInput with the given border.
ShadowView borderedTextInput(const Border& border) {
  auto props = std::make_shared<facebook::react::TextInputProps>();
  applyBorder(*props, border, 0.0F);
  return borderedHostView("TextInput", std::move(props));
}

class Fixture {
 public:
  Fixture() : factory_(engine_), layer_(factory_, *window_.contentItem(), kRootTag), adapter_(layer_) {
    factory_.registerType(QStringLiteral("View"), QByteArray(rnqnx::views::viewQml()));
    factory_.registerType(QStringLiteral("TextInput"), QByteArray(rnqnx::views::textInputQml()));
    adapter_.mapComponent(QStringLiteral("View"), QStringLiteral("View"));
    adapter_.mapComponent(QStringLiteral("TextInput"), QStringLiteral("TextInput"));
    window_.setColor(kPage);
    window_.resize(60, 60);
  }

  void mount(const ShadowView& view) {
    EXPECT_NO_FAILURES(adapter_.apply(
        {ShadowViewMutation::CreateMutation(view), ShadowViewMutation::InsertMutation(kRootTag, view, 0)}));
    mounted_ = view;
  }

  void update(const ShadowView& view) {
    EXPECT_NO_FAILURES(adapter_.apply({ShadowViewMutation::UpdateMutation(mounted_, view, kRootTag)}));
    mounted_ = view;
  }

  QImage render() {
    window_.show();
    QCoreApplication::processEvents();
    QImage image = window_.grabWindow();
    if (image.isNull()) {
      fail("window.grabWindow() is not null", __FILE__, __LINE__);
    }
    return image.convertToFormat(QImage::Format_ARGB32);
  }

  QQuickItem& view() { return *layer_.itemForTag(kViewTag); }
  ShadowViewMutationAdapter& adapter() { return adapter_; }
  void setMounted(const ShadowView& view) { mounted_ = view; }

 private:
  QQmlEngine engine_;
  QQuickWindow window_;
  QtQuickItemFactory factory_;
  QtQuickMountingLayer layer_;
  ShadowViewMutationAdapter adapter_;
  ShadowView mounted_;
};

void expectPixel(const QImage& image, int x, int y, const QColor& expected, const char* file, int line) {
  const QColor actual = image.pixelColor(x, y);
  if (actual.rgb() != expected.rgb()) {
    std::ostringstream detail;
    detail << "pixel " << x << ',' << y << " is " << actual.name().toStdString() << ", expected "
           << expected.name().toStdString();
    fail("pixel colour", file, line, detail.str());
  }
}

#define EXPECT_PIXEL(image, x, y, color) expectPixel((image), (x), (y), (color), __FILE__, __LINE__)

// The View covers x and y 10..50. Probes sit in the middle of each band, away
// from antialiased boundaries.

// NYC-Tron's month-grid chevron: only borderTopWidth and borderLeftWidth.
void topAndLeftDrawTwoEdges() {
  Fixture fixture;
  fixture.mount(borderedView({.top = {4, kRed}, .right = {}, .bottom = {}, .left = {4, kRed}}));
  const QImage image = fixture.render();
  EXPECT_PIXEL(image, 30, 11, kRed);   // top
  EXPECT_PIXEL(image, 30, 12, kRed);   // top
  EXPECT_PIXEL(image, 11, 30, kRed);   // left
  EXPECT_PIXEL(image, 12, 30, kRed);   // left
  EXPECT_PIXEL(image, 48, 30, kPage);  // no right edge
  EXPECT_PIXEL(image, 30, 48, kPage);  // no bottom edge
  EXPECT_PIXEL(image, 30, 30, kPage);  // inside
  EXPECT(fixture.view().property("borderWidth").toReal() == 0.0);
}

// Tron's Scheduler separators: border-b alone is one line.
void bottomOnlyDrawsOneLine() {
  Fixture fixture;
  fixture.mount(borderedView({.top = {}, .right = {}, .bottom = {2, kRed}, .left = {}}));
  const QImage image = fixture.render();
  EXPECT_PIXEL(image, 30, 48, kRed);
  EXPECT_PIXEL(image, 30, 49, kRed);
  EXPECT_PIXEL(image, 12, 49, kRed);
  EXPECT_PIXEL(image, 30, 11, kPage);  // no top edge
  EXPECT_PIXEL(image, 11, 30, kPage);  // no left edge
  EXPECT_PIXEL(image, 48, 30, kPage);  // no right edge
  EXPECT_PIXEL(image, 30, 30, kPage);
}

// Same widths, different colours: each edge keeps its own.
void edgesKeepTheirOwnColours() {
  Fixture fixture;
  fixture.mount(borderedView({.top = {4, kRed}, .right = {4, kBlue}, .bottom = {4, kBlue}, .left = {4, kBlue}}));
  const QImage image = fixture.render();
  EXPECT_PIXEL(image, 30, 11, kRed);
  EXPECT_PIXEL(image, 48, 30, kBlue);
  EXPECT_PIXEL(image, 30, 48, kBlue);
  EXPECT_PIXEL(image, 11, 30, kBlue);
  EXPECT_PIXEL(image, 30, 30, kPage);
}

// A rounded View keeps its corners when only one edge has a border: the edge
// follows the outer curve and the corner outside the curve stays empty.
void roundedPerEdgeBorderFollowsTheCorners() {
  Fixture fixture;
  fixture.mount(borderedView({.top = {4, kRed}, .right = {}, .bottom = {}, .left = {}}, 12));
  const QImage image = fixture.render();
  EXPECT_PIXEL(image, 30, 11, kRed);   // straight part of the top edge
  EXPECT_PIXEL(image, 10, 10, kPage);  // outside the top-left curve
  EXPECT_PIXEL(image, 49, 10, kPage);  // outside the top-right curve
  EXPECT_PIXEL(image, 48, 30, kPage);  // no right edge
  EXPECT_PIXEL(image, 30, 48, kPage);  // no bottom edge
}

// A uniform border stays on the QML Rectangle: no extra item, the same
// borderWidth and borderColor as before.
void uniformBorderKeepsTheRectanglePath() {
  Fixture fixture;
  const Side side{3, kRed};
  fixture.mount(borderedView({.top = side, .right = side, .bottom = side, .left = side}));
  EXPECT(fixture.view().childItems().size() == 1);
  EXPECT(fixture.view().property("borderWidth").toReal() == 3.0);
  EXPECT(fixture.view().property("borderColor").value<QColor>().rgb() == kRed.rgb());
  const QImage image = fixture.render();
  EXPECT_PIXEL(image, 30, 11, kRed);
  EXPECT_PIXEL(image, 48, 30, kRed);
  EXPECT_PIXEL(image, 30, 48, kRed);
  EXPECT_PIXEL(image, 11, 30, kRed);
  EXPECT_PIXEL(image, 30, 30, kPage);
}

// Going from per-edge back to uniform returns to the Rectangle path.
void becomingUniformDropsThePerEdgeBorder() {
  Fixture fixture;
  fixture.mount(borderedView({.top = {4, kRed}, .right = {}, .bottom = {}, .left = {4, kRed}}));
  fixture.render();
  const Side side{4, kRed};
  fixture.update(borderedView({.top = side, .right = side, .bottom = side, .left = side}));
  EXPECT(fixture.view().childItems().size() == 1);
  EXPECT(fixture.view().property("borderWidth").toReal() == 4.0);
  const QImage image = fixture.render();
  EXPECT_PIXEL(image, 48, 30, kRed);
  EXPECT_PIXEL(image, 30, 48, kRed);
}

// Per-edge borders sit under the View's children, also when the border
// arrives after the children are mounted.
void childrenDrawOverThePerEdgeBorder() {
  Fixture fixture;
  const ShadowView plain = borderedView({});
  ShadowView child;
  child.tag = 3;
  child.componentName = "View";
  child.layoutMetrics.frame.origin = {0, 30};
  child.layoutMetrics.frame.size = {20, 10};
  auto childProps = std::make_shared<facebook::react::ViewProps>();
  childProps->backgroundColor = toShared(kBlue);
  child.props = childProps;
  EXPECT_NO_FAILURES(fixture.adapter().apply({ShadowViewMutation::CreateMutation(plain),
                                              ShadowViewMutation::CreateMutation(child),
                                              ShadowViewMutation::InsertMutation(kViewTag, child, 0),
                                              ShadowViewMutation::InsertMutation(kRootTag, plain, 0)}));
  fixture.setMounted(plain);
  fixture.update(borderedView({.top = {}, .right = {}, .bottom = {4, kRed}, .left = {}}));
  const QImage image = fixture.render();
  EXPECT_PIXEL(image, 15, 48, kBlue);  // child over the bottom edge
  EXPECT_PIXEL(image, 40, 48, kRed);   // bottom edge beside the child
}

// A form field underlined with borderBottomWidth alone: one line under the
// field, no box around it.
void textInputBottomOnlyDrawsAnUnderline() {
  Fixture fixture;
  fixture.mount(borderedTextInput({.top = {}, .right = {}, .bottom = {2, kRed}, .left = {}}));
  const QImage image = fixture.render();
  EXPECT_PIXEL(image, 30, 48, kRed);
  EXPECT_PIXEL(image, 30, 49, kRed);
  EXPECT_PIXEL(image, 12, 49, kRed);
  EXPECT_PIXEL(image, 30, 11, kPage);  // no top edge
  EXPECT_PIXEL(image, 11, 30, kPage);  // no left edge
  EXPECT_PIXEL(image, 48, 30, kPage);  // no right edge
  EXPECT_PIXEL(image, 30, 30, kPage);
  EXPECT(fixture.view().property("borderWidth").toReal() == 0.0);
}

// borderTopWidth and borderLeftWidth on a TextInput draw those two edges only.
void textInputTopAndLeftDrawTwoEdges() {
  Fixture fixture;
  fixture.mount(borderedTextInput({.top = {4, kRed}, .right = {}, .bottom = {}, .left = {4, kBlue}}));
  const QImage image = fixture.render();
  EXPECT_PIXEL(image, 30, 11, kRed);   // top
  EXPECT_PIXEL(image, 30, 12, kRed);   // top
  EXPECT_PIXEL(image, 11, 30, kBlue);  // left, in its own colour
  EXPECT_PIXEL(image, 12, 30, kBlue);  // left
  EXPECT_PIXEL(image, 48, 30, kPage);  // no right edge
  EXPECT_PIXEL(image, 30, 48, kPage);  // no bottom edge
  EXPECT_PIXEL(image, 30, 30, kPage);  // inside
  EXPECT(fixture.view().property("borderWidth").toReal() == 0.0);
}

// A uniform TextInput border stays on the field's own Rectangle.
void textInputUniformBorderKeepsTheRectanglePath() {
  Fixture fixture;
  const Side side{3, kRed};
  fixture.mount(borderedTextInput({.top = side, .right = side, .bottom = side, .left = side}));
  EXPECT(fixture.view().property("borderWidth").toReal() == 3.0);
  const QImage image = fixture.render();
  EXPECT_PIXEL(image, 30, 11, kRed);
  EXPECT_PIXEL(image, 48, 30, kRed);
  EXPECT_PIXEL(image, 30, 48, kRed);
  EXPECT_PIXEL(image, 11, 30, kRed);
  EXPECT_PIXEL(image, 30, 30, kPage);
}

struct TestCase {
  const char* name;
  std::function<void()> run;
};

}  // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);

  const std::vector<TestCase> tests{
      {"topAndLeftDrawTwoEdges", topAndLeftDrawTwoEdges},
      {"bottomOnlyDrawsOneLine", bottomOnlyDrawsOneLine},
      {"edgesKeepTheirOwnColours", edgesKeepTheirOwnColours},
      {"roundedPerEdgeBorderFollowsTheCorners", roundedPerEdgeBorderFollowsTheCorners},
      {"uniformBorderKeepsTheRectanglePath", uniformBorderKeepsTheRectanglePath},
      {"becomingUniformDropsThePerEdgeBorder", becomingUniformDropsThePerEdgeBorder},
      {"childrenDrawOverThePerEdgeBorder", childrenDrawOverThePerEdgeBorder},
      {"textInputBottomOnlyDrawsAnUnderline", textInputBottomOnlyDrawsAnUnderline},
      {"textInputTopAndLeftDrawTwoEdges", textInputTopAndLeftDrawTwoEdges},
      {"textInputUniformBorderKeepsTheRectanglePath", textInputUniformBorderKeepsTheRectanglePath},
  };

  int failed = 0;
  for (const auto& test : tests) {
    try {
      test.run();
      std::cout << "[PASS] " << test.name << '\n';
    } catch (const std::exception& error) {
      ++failed;
      std::cerr << "[FAIL] " << test.name << ": " << error.what() << '\n';
    }
  }
  if (failed != 0) {
    std::cerr << failed << " view border host test(s) failed.\n";
    return EXIT_FAILURE;
  }
  std::cout << "All " << tests.size() << " view border host tests passed.\n";
  return EXIT_SUCCESS;
}
