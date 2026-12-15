// QtVideoItem on the offscreen platform with a 1 s generated VP8 clip.
// Covers: QML loads from the compiled-in resource, load/seek/end/error signals,
// source resolution, and that destroying the item destroys its QML player.
#include "QtVideoItem.h"

#include <QGuiApplication>
#include <QPointer>
#include <QQmlEngine>
#include <QMediaPlayer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTest>
#include <QUrl>
#include <memory>

using namespace rnqnx::views;

class VideoItemTest : public QObject {
  Q_OBJECT

 private:
  // A machine whose Qt Multimedia has no working backend (for example a
  // Homebrew Qt with only the AVFoundation one, which does not report
  // status changes under the offscreen platform) cannot run playback tests.
  // Set RNQNX_QT_VIDEO_REQUIRE_PLAYBACK=1 to turn that skip into a failure.
  static bool playbackWorks() {
    QMediaPlayer probe;
    QSignalSpy errors(&probe, &QMediaPlayer::errorOccurred);
    probe.setSource(QUrl::fromLocalFile(QStringLiteral("/nonexistent/probe.mp4")));
    return !errors.isEmpty() || errors.wait(5000);
  }

 private Q_SLOTS:
  void initTestCase() {
    m_playback = playbackWorks();
    if (!m_playback && qEnvironmentVariableIsSet("RNQNX_QT_VIDEO_REQUIRE_PLAYBACK"))
      QFAIL("Qt Multimedia playback is required but not working");
  }
  void resolvesSources() {
    const QString base = QStringLiteral("/opt/app");
    QCOMPARE(QtVideoItem::resolveSource(QStringLiteral("http://h/a.mp4"), base), QUrl("http://h/a.mp4"));
    QCOMPARE(QtVideoItem::resolveSource(QStringLiteral("rtsp://h/a"), base), QUrl("rtsp://h/a"));
    QCOMPARE(QtVideoItem::resolveSource(QStringLiteral("/tmp/a.mp4"), base), QUrl::fromLocalFile("/tmp/a.mp4"));
    QCOMPARE(QtVideoItem::resolveSource(QStringLiteral("assets/a.mp4"), base),
             QUrl::fromLocalFile("/opt/app/assets/a.mp4"));
    QVERIFY(QtVideoItem::resolveSource(QString(), base).isEmpty());
  }

  void presentationPropsAndPendingSeek() {
    QQmlEngine engine;
    QtVideoItem item(engine);
    QVERIFY2(item.isReady(), qPrintable(item.errorString()));
    auto* inner = item.childItems().first();
    item.setVolume(-1);
    QCOMPARE(inner->property("volume").toDouble(), 0.0);
    item.setVolume(1.2);
    QCOMPARE(inner->property("volume").toDouble(), 1.0);
    item.setRate(0.01);
    QCOMPARE(inner->property("rate").toDouble(), 0.25);
    item.setRate(5);
    QCOMPARE(inner->property("rate").toDouble(), 4.0);
    item.setRate(1);
    item.setRepeat(true);
    QVERIFY(inner->property("repeat").toBool());
    item.setResizeMode(VideoResizeMode::Cover);
    QCOMPARE(inner->property("fillMode").toInt(), int(Qt::KeepAspectRatioByExpanding));
    item.setResizeMode(VideoResizeMode::Stretch);
    QCOMPARE(inner->property("fillMode").toInt(), int(Qt::IgnoreAspectRatio));
    item.setResizeMode(VideoResizeMode::Contain);
    QCOMPARE(inner->property("fillMode").toInt(), int(Qt::KeepAspectRatio));
    const auto poster = QStringLiteral(RNQNX_QT_VIDEO_POSTER);
    item.setPoster(poster);
    QCOMPARE(inner->property("poster").toUrl(), QUrl::fromLocalFile(poster));
    item.setPoster(QString());
    QVERIFY(inner->property("poster").toUrl().isEmpty());
    QSignalSpy seeked(&item, &QtVideoItem::videoSeeked);
    item.setPaused(true);
    item.seek(0.5);
    item.setSource(QStringLiteral(RNQNX_QT_VIDEO_CLIP));
    QVERIFY(!seeked.wait(250));
  }

  void inlineAndFullscreenControls() {
    QQmlEngine engine;
    QQuickWindow window;
    window.resize(640, 480);
    QQuickItem content(window.contentItem());
    content.setObjectName(QStringLiteral("rnqnxContentRoot"));
    content.setY(40);
    content.setSize(QSizeF(640, 440));
    QQuickItem card(&content);
    card.setPosition(QPointF(14, 25));
    card.setSize(QSizeF(360, 200));
    card.setClip(true);
    auto item = std::make_unique<QtVideoItem>(engine, &card);
    QVERIFY2(item->isReady(), qPrintable(item->errorString()));
    item->setControls(true);
    item->setSize(card.size());
    QSignalSpy request(item.get(), &QtVideoItem::videoFullscreenToggled);
    const auto inner = item->childItems().first();
    QPointer<QQuickItem> surface = inner->findChild<QQuickItem*>("videoPresentation");
    QVERIFY(surface);
    QCOMPARE(surface->parentItem(), inner);
    auto* frame = inner->findChild<QQuickItem*>("videoFrame");
    QVERIFY(frame);
    QCOMPARE(frame->height(), card.height() - 40);
    item->setControls(false);
    QCOMPARE(frame->size(), card.size());
    item->setControls(true);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto click = [&](const char* name) {
      auto* button = inner->findChild<QQuickItem*>(name);
      QVERIFY(button && button->isVisible());
      const auto point = button->mapToScene(button->boundingRect().center());
      QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, point.toPoint());
    };
    click("videoMute");
    QVERIFY(inner->property("muted").toBool());
    click("videoVolume");
    QVERIFY(!inner->property("muted").toBool());
    QCOMPARE(inner->property("volume").toDouble(), 0.5);
    click("videoFullscreen");
    QCOMPARE(request.size(), 1);
    QVERIFY(request.takeFirst().first().toBool());
    item->setFullscreen(true);
    QCOMPARE(surface->parentItem(), &content);
    QCOMPARE(surface->size(), content.size());
    content.setSize(QSizeF(580, 380));
    QCOMPARE(surface->size(), content.size());
    QCOMPARE(frame->height(), content.height() - 40);
    click("videoFullscreen");
    QCOMPARE(request.size(), 1);
    QVERIFY(!request.takeFirst().first().toBool());
    item->setFullscreen(false);
    QCOMPARE(surface->parentItem(), inner);
    QCOMPARE(surface->size(), card.size());
    item->setFullscreen(true);
    item.reset();
    QVERIFY(surface.isNull());
  }

  void playsSeeksAndEnds() {
    if (!m_playback) QSKIP("no working Qt Multimedia backend");
    QQmlEngine engine;
    QtVideoItem item(engine);
    QVERIFY2(item.isReady(), qPrintable(item.errorString()));
    item.setSize(QSizeF(160, 90));
    QSignalSpy loaded(&item, &QtVideoItem::videoLoaded);
    QSignalSpy ended(&item, &QtVideoItem::videoEnded);
    QSignalSpy seeked(&item, &QtVideoItem::videoSeeked);
    QSignalSpy failed(&item, &QtVideoItem::videoFailed);
    item.setSource(QStringLiteral(RNQNX_QT_VIDEO_CLIP));
    QVERIFY2(loaded.wait(15000), "videoLoaded");
    const auto load = loaded.takeFirst();
    QVERIFY(load.at(0).toDouble() > 0.5 && load.at(0).toDouble() < 1.6);
    QCOMPARE(load.at(1).toInt(), 160);
    QCOMPARE(load.at(2).toInt(), 90);
    item.seek(0.5);
    QVERIFY2(seeked.wait(5000), "videoSeeked");
    QCOMPARE(seeked.first().at(1).toDouble(), 0.5);
    QVERIFY2(ended.wait(15000), "videoEnded");
    QVERIFY(failed.isEmpty());
  }

  void audioStartsPausedAndCanResume() {
    if (!m_playback) QSKIP("no working Qt Multimedia backend");
    QQmlEngine engine;
    QtVideoItem item(engine);
    QVERIFY2(item.isReady(), qPrintable(item.errorString()));
    QSignalSpy loaded(&item, &QtVideoItem::videoLoaded);
    QSignalSpy progress(&item, &QtVideoItem::videoProgress);
    QSignalSpy ended(&item, &QtVideoItem::videoEnded);
    QSignalSpy failed(&item, &QtVideoItem::videoFailed);
    item.setPaused(true);
    item.setMuted(true);
    item.setSource(QStringLiteral(RNQNX_QT_AUDIO_CLIP));
    QTRY_VERIFY_WITH_TIMEOUT(!loaded.isEmpty(), 5000);
    QCOMPARE(loaded.first().first().toDouble(), 3.0);
    QVERIFY(!progress.wait(400));
    item.play();
    // The backend can enter PlayingState while the device is still opening.
    QTRY_VERIFY_WITH_TIMEOUT(!progress.isEmpty() && progress.last().first().toDouble() > 0, 2000);
    item.pause();
    QVERIFY(!progress.wait(400));
    item.seek(2.5);
    item.play();
    QTRY_VERIFY_WITH_TIMEOUT(!ended.isEmpty(), 3000);
    QVERIFY(failed.isEmpty());
  }

  void reportsBadSource() {
    if (!m_playback) QSKIP("no working Qt Multimedia backend");
    QQmlEngine engine;
    QtVideoItem item(engine);
    QVERIFY(item.isReady());
    QSignalSpy failed(&item, &QtVideoItem::videoFailed);
    item.setSource(QStringLiteral("/nonexistent/none.mp4"));
    QVERIFY2(failed.wait(15000), "videoFailed");
    QVERIFY(!failed.first().at(0).toString().isEmpty());
  }

  void destroysItsPlayer() {
    QQmlEngine engine;
    auto* item = new QtVideoItem(engine);
    QVERIFY(item->isReady());
    const auto children = item->childItems();
    QCOMPARE(children.size(), 1);
    QPointer<QQuickItem> inner = children.first();
    delete item;
    QVERIFY2(inner.isNull(), "the QML player must not outlive its item");
  }

 private:
  bool m_playback{false};
};

QTEST_MAIN(VideoItemTest)
#include "VideoItemTest.moc"
