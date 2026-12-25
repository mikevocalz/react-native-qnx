#include "react-native-qnx/gesture/GestureHandlerCore.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <set>
#include <utility>

namespace rnqnx::gesture {

namespace {

struct Sample {
  double t, x, y;
};

struct Track {
  double startX{0}, startY{0}, startMs{0};
  double x{0}, y{0};
  std::deque<Sample> samples;

  void add(double nowMs, double px, double py) {
    x = px;
    y = py;
    samples.push_back({nowMs, px, py});
    while (samples.size() > 2 && nowMs - samples.front().t > 100.0) {
      samples.pop_front();
    }
  }
  void velocity(double& vx, double& vy) const {
    vx = vy = 0;
    if (samples.size() < 2) return;
    const auto& a = samples.front();
    const auto& b = samples.back();
    const double dt = b.t - a.t;
    if (dt <= 0) return;
    vx = (b.x - a.x) / dt * 1000.0;
    vy = (b.y - a.y) / dt * 1000.0;
  }
};

double get(const Config& c, const char* key, double fallback) {
  const auto it = c.find(key);
  return it == c.end() ? fallback : it->second;
}
bool has(const Config& c, const char* key) { return c.find(key) != c.end(); }

constexpr int kRight = 1, kLeft = 2, kUp = 4, kDown = 8;

constexpr double kPi = 3.14159265358979323846;
// Span change, in pixels, before a pinch activates. Gesture Handler Android
// uses the platform touch slop (8 dp); this host has no density bucket, so the
// value is taken as logical pixels.
constexpr double kPinchSlop = 8.0;
// Gesture Handler Android's ROTATION_RECOGNITION_THRESHOLD: 5 degrees.
constexpr double kRotationSlop = kPi / 36.0;

bool isTwoPointer(const std::string& name) {
  return name == "PinchGestureHandler" || name == "RotationGestureHandler";
}

// How many contacts a handler takes while it is undecided. Taps count
// repeated contacts, so they take every one that lands on their view.
std::size_t maxPointers(const std::string& name) {
  if (name == "TapGestureHandler") return std::numeric_limits<std::size_t>::max();
  if (isTwoPointer(name)) return 2;
  return 1;
}

// Wrap an angle step into (-pi, pi] so a twist across the atan2 seam is not
// read as a full turn.
double wrapStep(double step) {
  while (step > kPi) step -= 2 * kPi;
  while (step <= -kPi) step += 2 * kPi;
  return step;
}

}  // namespace

class Handler {
 public:
  std::string name;
  int tag{0};
  int viewTag{0};
  int actionType{0};
  Config cfg;
  Relations rel;
  State state{State::Undetermined};
  std::set<int> pointers;
  bool pendingActivate{false};
  bool supported{true};
  // Recognizer scratch.
  int taps{0};
  double deadline{-1};
  double lastUpMs{0};
  bool activatedByManager{false};
  // Two-pointer scratch (pinch, rotation), set when the second contact lands.
  double startSpan{0};
  double lastAngle{0};
  double scale{1};
  double rotation{0};
  double velocity{0};
  double lastValueMs{-1};

  void resetTwoPointer() {
    startSpan = 0;
    lastAngle = 0;
    scale = 1;
    rotation = 0;
    velocity = 0;
    lastValueMs = -1;
  }
};

struct Registry::Impl {
  Sink sink;
  HitTest hitTest;
  std::map<int, std::unique_ptr<Handler>> handlers;
  std::map<int, Track> tracks;
  std::vector<std::string> unsupported;
  std::deque<GestureEvent> events;
  bool deliveringEvents{false};

  bool enabled(const Handler& h) const { return get(h.cfg, "enabled", 1) != 0; }

  bool simultaneous(const Handler& a, const Handler& b) const {
    auto has_tag = [](const std::vector<int>& v, int tag) { return std::find(v.begin(), v.end(), tag) != v.end(); };
    return has_tag(a.rel.simultaneous, b.tag) || has_tag(b.rel.simultaneous, a.tag);
  }

  bool waitsFor(const Handler& a, const Handler& b) const {
    auto has_tag = [](const std::vector<int>& v, int tag) { return std::find(v.begin(), v.end(), tag) != v.end(); };
    return has_tag(a.rel.waitFor, b.tag) || has_tag(b.rel.blocks, a.tag);
  }

  /// The handler's first two contacts, in pointer-id order.
  bool pairOf(const Handler& h, const Track*& a, const Track*& b) const {
    if (h.pointers.size() < 2) return false;
    auto id = h.pointers.begin();
    const auto ta = tracks.find(*id++);
    const auto tb = tracks.find(*id);
    if (ta == tracks.end() || tb == tracks.end()) return false;
    a = &ta->second;
    b = &tb->second;
    return true;
  }

  HandlerData snapshot(const Handler& h) const {
    HandlerData d;
    d.numberOfPointers = static_cast<int>(h.pointers.size());
    if (h.pointers.empty()) return d;
    const auto it = tracks.find(*h.pointers.begin());
    if (it == tracks.end()) return d;
    const Track& t = it->second;
    // Two-pointer handlers report the midpoint of their contacts.
    double px = t.x, py = t.y;
    const bool twoPointer = isTwoPointer(h.name);
    if (twoPointer) {
      const Track* a = nullptr;
      const Track* b = nullptr;
      if (pairOf(h, a, b)) {
        px = (a->x + b->x) / 2;
        py = (a->y + b->y) / 2;
      }
    }
    d.absoluteX = px;
    d.absoluteY = py;
    if (hitTest && h.viewTag != 0) {
      const ViewHit hit = hitTest(h.viewTag, px, py);
      d.x = hit.localX;
      d.y = hit.localY;
      d.pointerInside = hit.contains;
    }
    d.translationX = t.x - t.startX;
    d.translationY = t.y - t.startY;
    t.velocity(d.velocityX, d.velocityY);
    if (twoPointer) {
      d.scale = h.scale;
      d.rotation = h.rotation;
      d.velocity = h.velocity;
      d.focalX = d.anchorX = d.x;
      d.focalY = d.anchorY = d.y;
    }
    return d;
  }

  void emit(const Handler& h, State oldState, EventKind kind, int direction = 0) {
    if (!sink) return;
    GestureEvent e;
    e.handlerTag = h.tag;
    e.viewTag = h.viewTag;
    e.actionType = h.actionType;
    e.handlerName = h.name;
    e.state = h.state;
    e.oldState = oldState;
    e.kind = kind;
    e.data = snapshot(h);
    e.data.direction = direction;
    events.push_back(std::move(e));
  }

  // Complete a registry mutation before calling client code. A sink may drop
  // handlers or change the sink itself; neither may invalidate an in-flight
  // recognizer reference or map iterator. Nested mutations append events to
  // this same queue so their delivery stays ordered and non-recursive.
  void deliverEvents() {
    if (deliveringEvents) return;
    deliveringEvents = true;
    struct Reset {
      bool& busy;
      ~Reset() { busy = false; }
    } reset{deliveringEvents};
    while (!events.empty()) {
      GestureEvent event = std::move(events.front());
      events.pop_front();
      auto callback = sink;
      if (callback) callback(event);
    }
  }

  void set(Handler& h, State next, int direction = 0) {
    if (h.state == next) return;
    const State old = h.state;
    h.state = next;
    emit(h, old, EventKind::StateChange, direction);
  }

  bool blockedByOthers(const Handler& h) const {
    for (const auto& [tag, other] : handlers) {
      if (other.get() == &h || !waitsFor(h, *other)) continue;
      if (other->state == State::Began || other->state == State::Active) return true;
    }
    return false;
  }

  // Cancel without settling dependencies: input loss must end every affected
  // handler before any waiter is considered for activation. Keep its contacts
  // until the terminal event has captured their last coordinates.
  void cancel(Handler& h) {
    h.pendingActivate = false;
    h.deadline = -1;
    if (h.state == State::Active || h.state == State::Began) {
      set(h, State::Cancelled);
    }
    h.pointers.clear();
  }

  void fail(Handler& h) {
    if (h.state == State::Active) {
      set(h, State::Cancelled);
    } else if (h.state == State::Began || h.state == State::Undetermined) {
      set(h, State::Failed);
    }
    h.pendingActivate = false;
    settleWaiters();
  }

  /// A handler wants to become active. Returns true when it did.
  bool tryActivate(Handler& h, int direction = 0) {
    if (h.state != State::Began) return false;
    if (blockedByOthers(h)) {
      h.pendingActivate = true;
      return false;
    }
    h.pendingActivate = false;
    set(h, State::Active, direction);
    // Exclusive by default: everyone who shares a pointer and is not declared
    // simultaneous loses.
    for (auto& [tag, other] : handlers) {
      if (other.get() == &h) continue;
      if (other->state != State::Began && other->state != State::Active) continue;
      bool shares = false;
      for (int p : h.pointers) shares = shares || other->pointers.count(p) != 0;
      if (!shares || simultaneous(h, *other)) continue;
      fail(*other);
    }
    return true;
  }

  void settleWaiters() {
    bool again = true;
    while (again) {
      again = false;
      for (auto& [tag, h] : handlers) {
        if (h->pendingActivate && h->state == State::Began && !blockedByOthers(*h)) {
          if (tryActivate(*h)) {
            // Recognizers that complete on activation (tap) end right away.
            finishOnActivate(*h);
            again = true;
            break;
          }
        }
      }
    }
  }

  void finishOnActivate(Handler& h) {
    if (h.name == "TapGestureHandler" || h.name == "FlingGestureHandler") {
      if (h.state == State::Active) set(h, State::End);
    }
  }

  void resetIfIdle() {
    for (auto& [tag, h] : handlers) {
      // An unrelated contact must not hold a detached/re-enabled handler in
      // its terminal state. Failed recognizers still holding their own
      // contact remain terminal until that contact has left.
      if (!h->pointers.empty()) continue;
      if (h->state == State::End || h->state == State::Failed || h->state == State::Cancelled) {
        h->state = State::Undetermined;
      }
      if (h->state == State::Undetermined) {
        h->taps = 0;
        h->deadline = -1;
        h->pendingActivate = false;
        h->resetTwoPointer();
      }
    }
  }

  // ---- recognizers ----------------------------------------------------------

  void onDown(Handler& h, double now) {
    if (!h.supported) {
      set(h, State::Failed);
      return;
    }
    if (h.state == State::Undetermined) set(h, State::Began);
    if (h.state != State::Began) return;
    if (h.name == "LongPressGestureHandler") {
      h.deadline = now + get(h.cfg, "minDurationMs", 500);
    } else if (h.name == "TapGestureHandler") {
      h.deadline = now + get(h.cfg, "maxDurationMs", 500);
    } else if (h.name == "FlingGestureHandler") {
      h.deadline = now + 800;
    } else if (isTwoPointer(h.name) && h.pointers.size() == 2) {
      // Measure from the moment both contacts are down.
      const Track* a = nullptr;
      const Track* b = nullptr;
      if (!pairOf(h, a, b)) return;
      h.resetTwoPointer();
      h.startSpan = std::hypot(b->x - a->x, b->y - a->y);
      h.lastAngle = std::atan2(b->y - a->y, b->x - a->x);
      h.lastValueMs = now;
    }
  }

  void onTwoPointerMove(Handler& h, double now) {
    const Track* a = nullptr;
    const Track* b = nullptr;
    if (!pairOf(h, a, b)) return;  // still waiting for the second contact
    const double dt = now - h.lastValueMs;
    bool passed = false;
    if (h.name == "PinchGestureHandler") {
      const double span = std::hypot(b->x - a->x, b->y - a->y);
      if (h.startSpan <= 0) {
        // Both contacts landed on one spot; measure from the first spread.
        h.startSpan = span;
        h.lastValueMs = now;
        return;
      }
      const double next = span / h.startSpan;
      if (dt > 0) h.velocity = (next - h.scale) / dt * 1000.0;
      h.scale = next;
      passed = std::abs(span - h.startSpan) >= kPinchSlop;
    } else {
      const double angle = std::atan2(b->y - a->y, b->x - a->x);
      const double next = h.rotation + wrapStep(angle - h.lastAngle);
      h.lastAngle = angle;
      if (dt > 0) h.velocity = (next - h.rotation) / dt * 1000.0;
      h.rotation = next;
      passed = std::abs(h.rotation) >= kRotationSlop;
    }
    h.lastValueMs = now;
    if (h.state == State::Active) {
      emit(h, State::Active, EventKind::Update);
    } else if (h.state == State::Began && passed) {
      tryActivate(h);
    }
  }

  void onMove(Handler& h, double now) {
    if (h.state != State::Began && h.state != State::Active) return;
    if (isTwoPointer(h.name)) {
      onTwoPointerMove(h, now);
      return;
    }
    const Track& t = tracks[*h.pointers.begin()];
    const double dx = t.x - t.startX, dy = t.y - t.startY;
    const double dist = std::hypot(dx, dy);
    if (h.name == "PanGestureHandler") {
      if (h.state == State::Active) {
        emit(h, State::Active, EventKind::Update);
        return;
      }
      const double fxs = get(h.cfg, "failOffsetXStart", -1e9), fxe = get(h.cfg, "failOffsetXEnd", 1e9);
      const double fys = get(h.cfg, "failOffsetYStart", -1e9), fye = get(h.cfg, "failOffsetYEnd", 1e9);
      if (dx < fxs || dx > fxe || dy < fys || dy > fye) {
        fail(h);
        return;
      }
      const bool offsets = has(h.cfg, "activeOffsetXStart") || has(h.cfg, "activeOffsetXEnd") ||
                           has(h.cfg, "activeOffsetYStart") || has(h.cfg, "activeOffsetYEnd");
      bool activate;
      if (offsets) {
        activate = dx <= get(h.cfg, "activeOffsetXStart", -1e9) || dx >= get(h.cfg, "activeOffsetXEnd", 1e9) ||
                   dy <= get(h.cfg, "activeOffsetYStart", -1e9) || dy >= get(h.cfg, "activeOffsetYEnd", 1e9);
      } else {
        activate = dist >= get(h.cfg, "minDist", 10);
      }
      if (activate) tryActivate(h);
    } else if (h.name == "TapGestureHandler" || h.name == "LongPressGestureHandler") {
      if (h.state == State::Began && dist > get(h.cfg, "maxDist", 10)) fail(h);
    } else if (h.name == "LongPressGestureHandler" && h.state == State::Active) {
      emit(h, State::Active, EventKind::Update);
    }
    (void)now;
  }

  void onUp(Handler& h, double now) {
    if (h.name == "PanGestureHandler") {
      if (h.state == State::Active) {
        set(h, State::End);
      } else if (h.state == State::Began) {
        fail(h);
      }
    } else if (h.name == "TapGestureHandler") {
      if (h.state != State::Began) return;
      if (now - tracks[*h.pointers.begin()].startMs > get(h.cfg, "maxDurationMs", 500)) {
        fail(h);
        return;
      }
      h.taps += 1;
      if (h.taps >= static_cast<int>(get(h.cfg, "numberOfTaps", 1))) {
        // Contact duration is satisfied. A completed tap waiting for an
        // exclusive predecessor must not expire before that handler's delay.
        h.deadline = -1;
        if (tryActivate(h)) finishOnActivate(h);
      } else {
        h.lastUpMs = now;
        h.deadline = now + get(h.cfg, "maxDelayMs", 500);
      }
    } else if (h.name == "LongPressGestureHandler") {
      if (h.state == State::Active) {
        set(h, State::End);
      } else if (h.state == State::Began) {
        fail(h);
      }
    } else if (h.name == "FlingGestureHandler") {
      if (h.state != State::Began) return;
      const Track& t = tracks[*h.pointers.begin()];
      double vx = 0, vy = 0;
      t.velocity(vx, vy);
      const int dir = static_cast<int>(get(h.cfg, "direction", kRight | kLeft | kUp | kDown));
      const double need = get(h.cfg, "minVelocity", 900);
      int fired = 0;
      if ((dir & kRight) && vx >= need) fired = kRight;
      else if ((dir & kLeft) && vx <= -need) fired = kLeft;
      else if ((dir & kDown) && vy >= need) fired = kDown;
      else if ((dir & kUp) && vy <= -need) fired = kUp;
      if (fired != 0 && tryActivate(h, fired)) {
        if (h.state == State::Active) set(h, State::End, fired);
      } else if (fired == 0) {
        fail(h);
      }
    } else if (h.name == "ManualGestureHandler") {
      if (h.state == State::Began) fail(h);
    } else if (isTwoPointer(h.name)) {
      // Either contact lifting ends the gesture, as on Android and iOS.
      if (h.state == State::Active) {
        set(h, State::End);
      } else if (h.state == State::Began) {
        fail(h);
      }
    }
  }
};

Registry::Registry() : impl_(std::make_unique<Impl>()) {}
Registry::~Registry() = default;

void Registry::setSink(Sink sink) { impl_->sink = std::move(sink); }
void Registry::setHitTest(HitTest hitTest) { impl_->hitTest = std::move(hitTest); }

void Registry::create(const std::string& name, int tag, const Config& config) {
  auto h = std::make_unique<Handler>();
  h->name = name;
  h->tag = tag;
  h->cfg = config;
  h->supported = name == "PanGestureHandler" || name == "TapGestureHandler" ||
                 name == "LongPressGestureHandler" || name == "FlingGestureHandler" ||
                 name == "ManualGestureHandler" || isTwoPointer(name);
  if (!h->supported) impl_->unsupported.push_back(name);
  impl_->handlers[tag] = std::move(h);
}

void Registry::attach(int tag, int viewTag, int actionType) {
  if (auto it = impl_->handlers.find(tag); it != impl_->handlers.end()) {
    if (it->second->viewTag != 0 && it->second->viewTag != viewTag) {
      impl_->cancel(*it->second);
    }
    it->second->viewTag = viewTag;
    it->second->actionType = actionType;
    impl_->settleWaiters();
    impl_->resetIfIdle();
  }
  impl_->deliverEvents();
}
void Registry::detach(int tag) {
  detach(std::vector<int>{tag});
}
void Registry::detach(const std::vector<int>& tags) {
  for (int tag : tags) {
    if (auto it = impl_->handlers.find(tag); it != impl_->handlers.end()) {
      impl_->cancel(*it->second);
      it->second->viewTag = 0;
    }
  }
  // All handlers removed from one detector must be cancelled before a
  // predecessor's removal can release any surviving waiter.
  impl_->settleWaiters();
  impl_->resetIfIdle();
  impl_->deliverEvents();
}
void Registry::setConfig(int tag, const Config& config) {
  if (auto it = impl_->handlers.find(tag); it != impl_->handlers.end()) {
    it->second->cfg = config;
    if (!impl_->enabled(*it->second)) {
      impl_->cancel(*it->second);
      impl_->settleWaiters();
      impl_->resetIfIdle();
    }
  }
  impl_->deliverEvents();
}
void Registry::setRelations(int tag, const Relations& relations) {
  if (auto it = impl_->handlers.find(tag); it != impl_->handlers.end()) it->second->rel = relations;
}
void Registry::drop(int tag) {
  auto it = impl_->handlers.find(tag);
  if (it == impl_->handlers.end()) return;
  Handler& h = *it->second;
  if (h.state == State::Active || h.state == State::Began) impl_->fail(h);
  impl_->handlers.erase(it);
  impl_->settleWaiters();
  impl_->deliverEvents();
}

void Registry::setState(int tag, State state) {
  auto it = impl_->handlers.find(tag);
  if (it == impl_->handlers.end()) return;
  Handler& h = *it->second;
  switch (state) {
    case State::Active:
      impl_->tryActivate(h);
      break;
    case State::End:
      if (h.state == State::Active) impl_->set(h, State::End);
      else if (h.state == State::Began) impl_->fail(h);
      break;
    case State::Failed:
    case State::Cancelled:
      impl_->fail(h);
      break;
    default:
      break;
  }
  impl_->deliverEvents();
}

void Registry::pointerDown(int id, double x, double y, double nowMs) {
  Track& t = impl_->tracks[id];
  t = Track{};
  t.startX = x;
  t.startY = y;
  t.startMs = nowMs;
  t.add(nowMs, x, y);
  if (!impl_->hitTest) return;
  for (auto& [tag, h] : impl_->handlers) {
    if (h->viewTag == 0 || !impl_->enabled(*h)) continue;
    if (h->state != State::Undetermined && h->state != State::Began) continue;
    // A handler that already has a pointer (multi-tap, pinch) only takes more
    // pointers while it is still undecided.
    const ViewHit hit = impl_->hitTest(h->viewTag, x, y);
    if (!hit.contains) continue;
    if (h->pointers.size() >= maxPointers(h->name)) continue;
    h->pointers.insert(id);
    impl_->onDown(*h, nowMs);
  }
  impl_->deliverEvents();
}

void Registry::pointerMove(int id, double x, double y, double nowMs) {
  auto it = impl_->tracks.find(id);
  if (it == impl_->tracks.end()) return;
  it->second.add(nowMs, x, y);
  // Copy the tags: handlers may fail each other while we iterate.
  std::vector<int> tags;
  for (auto& [tag, h] : impl_->handlers) {
    if (h->pointers.count(id) != 0) tags.push_back(tag);
  }
  for (int tag : tags) {
    auto h = impl_->handlers.find(tag);
    if (h != impl_->handlers.end()) impl_->onMove(*h->second, nowMs);
  }
  impl_->deliverEvents();
}

void Registry::pointerUp(int id, double x, double y, double nowMs) {
  auto it = impl_->tracks.find(id);
  if (it == impl_->tracks.end()) return;
  it->second.add(nowMs, x, y);
  std::vector<int> tags;
  for (auto& [tag, h] : impl_->handlers) {
    if (h->pointers.count(id) != 0) tags.push_back(tag);
  }
  for (int tag : tags) {
    auto h = impl_->handlers.find(tag);
    if (h != impl_->handlers.end()) impl_->onUp(*h->second, nowMs);
  }
  for (int tag : tags) {
    auto h = impl_->handlers.find(tag);
    if (h == impl_->handlers.end()) continue;
    // Taps keep waiting for a second contact; everything else is done with it.
    if (h->second->name != "TapGestureHandler" || h->second->state != State::Began) h->second->pointers.erase(id);
    else h->second->pointers.erase(id);
  }
  impl_->tracks.erase(id);
  impl_->resetIfIdle();
  impl_->deliverEvents();
}

void Registry::pointerCancel(int id, double nowMs) {
  auto it = impl_->tracks.find(id);
  if (it == impl_->tracks.end()) return;
  std::vector<int> tags;
  for (auto& [tag, h] : impl_->handlers) {
    if (h->pointers.count(id) != 0) tags.push_back(tag);
  }
  for (int tag : tags) {
    auto h = impl_->handlers.find(tag);
    if (h == impl_->handlers.end()) continue;
    impl_->cancel(*h->second);
  }
  impl_->tracks.erase(id);
  impl_->settleWaiters();
  impl_->resetIfIdle();
  impl_->deliverEvents();
  (void)nowMs;
}

void Registry::cancelAll() {
  // No dependency settlement during a focus/touch cancellation. In
  // particular, a completed single tap waiting for a double tap must not
  // activate when the host loses the window, even though it has no contact.
  for (auto& [tag, h] : impl_->handlers) impl_->cancel(*h);
  impl_->tracks.clear();
  impl_->resetIfIdle();
  impl_->deliverEvents();
}

void Registry::advance(double nowMs) {
  std::vector<int> tags;
  for (auto& [tag, h] : impl_->handlers) {
    if (h->deadline >= 0 && nowMs >= h->deadline) tags.push_back(tag);
  }
  for (int tag : tags) {
    auto it = impl_->handlers.find(tag);
    if (it == impl_->handlers.end()) continue;
    Handler& h = *it->second;
    h.deadline = -1;
    if (h.state != State::Began) continue;
    if (h.name == "LongPressGestureHandler") {
      if (impl_->tryActivate(h)) impl_->emit(h, State::Active, EventKind::Update);
    } else if (h.name == "TapGestureHandler" || h.name == "FlingGestureHandler") {
      impl_->fail(h);
    }
  }
  impl_->resetIfIdle();
  impl_->deliverEvents();
}

std::optional<double> Registry::nextDeadlineMs() const {
  std::optional<double> next;
  for (const auto& [tag, h] : impl_->handlers) {
    if (h->deadline >= 0 && h->state == State::Began && (!next || h->deadline < *next)) next = h->deadline;
  }
  return next;
}

State Registry::stateOf(int tag) const {
  const auto it = impl_->handlers.find(tag);
  return it == impl_->handlers.end() ? State::Undetermined : it->second->state;
}
const std::vector<std::string>& Registry::unsupported() const { return impl_->unsupported; }
bool Registry::hasActivePointers() const { return !impl_->tracks.empty(); }

}  // namespace rnqnx::gesture
