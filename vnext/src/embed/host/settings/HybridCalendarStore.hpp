// SPDX-License-Identifier: MIT
#pragma once

#include "RootHostServices.h"

#include <MarathonSettings/HybridCalendarStoreSpec.hpp>

#include <memory>

namespace margelo::nitro::marathon {

/// marathon.CalendarStore: the calendar app's saved document, the reminders
/// it hands the host and the calendar files the shell received for it, read
/// and written through the host table.
class HybridCalendarStore final : public HybridCalendarStoreSpec {
 public:
  HybridCalendarStore();

  CalendarStoreSnapshot getSnapshot() override;
  void update(const CalendarStorePatch& patch) override;
  void scanCode() override;
  void takeImport(double id) override;
  SettingsSubscription addOnChangedListener(
      const Callback<void(const CalendarStoreSnapshot& /* snapshot */)>& onChanged) override;

 private:
  std::shared_ptr<rnqnx::embedhost::RootHostServices> services_;
};

}  // namespace margelo::nitro::marathon
