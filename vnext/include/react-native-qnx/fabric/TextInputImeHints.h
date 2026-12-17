#pragma once

// React Native's TextInput keyboard props as Qt input method hints.
//
// A Qt Wayland client sends Qt::ImHints to the compositor as text-input
// content hint and purpose (qtbase 6.11.1 qwaylandtextinputv2.cpp,
// QWaylandInputMethodContentType::convert); Marathon-Shell picks its email,
// URL, number and phone layouts and turns prediction and auto-capitals off
// from them (Marathon-Shell shell/src/services/inputcontext.cpp,
// detectInputMode; shell/qml/keyboard/Core/MarathonKeyboard.qml). The enter
// key type is answered to Qt::ImEnterKeyType queries by a single-line field
// only (Qt's TextEdit does not answer it), and neither text-input v2 nor v3
// carries it to a compositor.
//
// On QNX no input method reads either value.

#include <react/renderer/components/iostextinput/primitives.h>

#include <QtCore/qnamespace.h>

namespace rnqnx::fabric {

/// The exclusive part of the hints: which characters the keyboard offers.
inline Qt::InputMethodHints keyboardTypeHints(facebook::react::KeyboardType type) {
  using facebook::react::KeyboardType;
  switch (type) {
    case KeyboardType::EmailAddress:
      return Qt::ImhEmailCharactersOnly;
    case KeyboardType::Numeric:
    case KeyboardType::DecimalPad:
      return Qt::ImhFormattedNumbersOnly;
    case KeyboardType::NumberPad:
    case KeyboardType::ASCIICapableNumberPad:
      return Qt::ImhDigitsOnly;
    case KeyboardType::PhonePad:
      return Qt::ImhDialableCharactersOnly;
    case KeyboardType::URL:
      return Qt::ImhUrlCharactersOnly;
    case KeyboardType::ASCIICapable:
      return Qt::ImhLatinOnly;
    case KeyboardType::NumbersAndPunctuation:
      return Qt::ImhPreferNumbers;
    case KeyboardType::VisiblePassword:
      // Android's visible password: no suggestions and no learning, text shown.
      return Qt::ImhSensitiveData | Qt::ImhNoPredictiveText | Qt::ImhNoAutoUppercase;
    case KeyboardType::Default:
    case KeyboardType::NamePhonePad:
    case KeyboardType::Twitter:
    case KeyboardType::WebSearch:
      return Qt::ImhNone;
  }
  return Qt::ImhNone;
}

/// Every hint a field with these traits gives the input method.
inline Qt::InputMethodHints textInputHints(
    const facebook::react::TextInputTraits& traits, bool multiline) {
  using facebook::react::AutocapitalizationType;
  Qt::InputMethodHints hints = keyboardTypeHints(traits.keyboardType);
  if (traits.secureTextEntry) {
    hints |= Qt::ImhHiddenText | Qt::ImhSensitiveData | Qt::ImhNoPredictiveText |
             Qt::ImhNoAutoUppercase;
  }
  if (traits.autoCorrect.has_value() && !*traits.autoCorrect) hints |= Qt::ImhNoPredictiveText;
  if (traits.autocapitalizationType == AutocapitalizationType::None) {
    hints |= Qt::ImhNoAutoUppercase;
  } else if (traits.autocapitalizationType == AutocapitalizationType::Characters) {
    hints |= Qt::ImhPreferUppercase;
  }
  if (multiline) hints |= Qt::ImhMultiLine;
  return hints;
}

inline Qt::EnterKeyType enterKeyType(facebook::react::ReturnKeyType type) {
  using facebook::react::ReturnKeyType;
  switch (type) {
    case ReturnKeyType::Done:
      return Qt::EnterKeyDone;
    case ReturnKeyType::Go:
    case ReturnKeyType::Join:
    case ReturnKeyType::Route:
    case ReturnKeyType::Continue:
    case ReturnKeyType::EmergencyCall:
      return Qt::EnterKeyGo;
    case ReturnKeyType::Next:
      return Qt::EnterKeyNext;
    case ReturnKeyType::Previous:
      return Qt::EnterKeyPrevious;
    case ReturnKeyType::Search:
    case ReturnKeyType::Google:
    case ReturnKeyType::Yahoo:
      return Qt::EnterKeySearch;
    case ReturnKeyType::Send:
      return Qt::EnterKeySend;
    case ReturnKeyType::None:
      return Qt::EnterKeyReturn;
    case ReturnKeyType::Default:
      return Qt::EnterKeyDefault;
  }
  return Qt::EnterKeyDefault;
}

}  // namespace rnqnx::fabric
