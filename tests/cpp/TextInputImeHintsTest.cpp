// React Native TextInput traits to Qt input method hints and enter key types
// (vnext/include/react-native-qnx/fabric/TextInputImeHints.h), against React
// Native's own TextInputTraits.

#include "react-native-qnx/fabric/TextInputImeHints.h"

#include <cstdio>
#include <cstdlib>

namespace {
int failures = 0;

void expect(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "FAIL %s\n", what);
    ++failures;
  }
}

using facebook::react::AutocapitalizationType;
using facebook::react::KeyboardType;
using facebook::react::ReturnKeyType;
using facebook::react::TextInputTraits;
using rnqnx::fabric::enterKeyType;
using rnqnx::fabric::textInputHints;

Qt::InputMethodHints hintsFor(KeyboardType type) {
  TextInputTraits traits;
  traits.keyboardType = type;
  return textInputHints(traits, false);
}
}  // namespace

int main() {
  // React Native's defaults: sentence capitals and autocorrect on.
  expect(textInputHints(TextInputTraits{}, false) == Qt::ImhNone, "defaults give no hints");

  expect(hintsFor(KeyboardType::EmailAddress) == Qt::ImhEmailCharactersOnly, "email-address");
  expect(hintsFor(KeyboardType::Numeric) == Qt::ImhFormattedNumbersOnly, "numeric");
  expect(hintsFor(KeyboardType::DecimalPad) == Qt::ImhFormattedNumbersOnly, "decimal-pad");
  expect(hintsFor(KeyboardType::NumberPad) == Qt::ImhDigitsOnly, "number-pad");
  expect(hintsFor(KeyboardType::PhonePad) == Qt::ImhDialableCharactersOnly, "phone-pad");
  expect(hintsFor(KeyboardType::URL) == Qt::ImhUrlCharactersOnly, "url");
  expect(hintsFor(KeyboardType::WebSearch) == Qt::ImhNone, "web-search has no Qt equivalent");
  expect(hintsFor(KeyboardType::VisiblePassword) ==
             (Qt::ImhSensitiveData | Qt::ImhNoPredictiveText | Qt::ImhNoAutoUppercase),
         "visible-password: no learning, no prediction");

  TextInputTraits secure;
  secure.secureTextEntry = true;
  const auto secureHints = textInputHints(secure, false);
  expect(secureHints.testFlag(Qt::ImhHiddenText), "secureTextEntry hides the text");
  expect(secureHints.testFlag(Qt::ImhSensitiveData), "secureTextEntry is sensitive");
  expect(secureHints.testFlag(Qt::ImhNoPredictiveText), "secureTextEntry turns prediction off");

  TextInputTraits securePin = secure;
  securePin.keyboardType = KeyboardType::NumberPad;
  const auto pinHints = textInputHints(securePin, false);
  expect(pinHints.testFlag(Qt::ImhDigitsOnly) && pinHints.testFlag(Qt::ImhHiddenText),
         "a secure number-pad keeps its digits");

  TextInputTraits plain;
  plain.autoCorrect = false;
  plain.autocapitalizationType = AutocapitalizationType::None;
  expect(textInputHints(plain, false) == (Qt::ImhNoPredictiveText | Qt::ImhNoAutoUppercase),
         "autoCorrect false and autoCapitalize none");
  TextInputTraits shouting;
  shouting.autocapitalizationType = AutocapitalizationType::Characters;
  expect(textInputHints(shouting, false) == Qt::ImhPreferUppercase, "autoCapitalize characters");
  expect(textInputHints(TextInputTraits{}, true) == Qt::ImhMultiLine, "multiline");

  expect(enterKeyType(ReturnKeyType::Default) == Qt::EnterKeyDefault, "default");
  expect(enterKeyType(ReturnKeyType::Done) == Qt::EnterKeyDone, "done");
  expect(enterKeyType(ReturnKeyType::Go) == Qt::EnterKeyGo, "go");
  expect(enterKeyType(ReturnKeyType::Next) == Qt::EnterKeyNext, "next");
  expect(enterKeyType(ReturnKeyType::Previous) == Qt::EnterKeyPrevious, "previous");
  expect(enterKeyType(ReturnKeyType::Search) == Qt::EnterKeySearch, "search");
  expect(enterKeyType(ReturnKeyType::Send) == Qt::EnterKeySend, "send");
  expect(enterKeyType(ReturnKeyType::None) == Qt::EnterKeyReturn, "none is a plain return");

  if (failures != 0) return EXIT_FAILURE;
  std::puts("TextInputImeHintsTest passed");
  return EXIT_SUCCESS;
}
