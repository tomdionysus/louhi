//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <mutex>
#include <utility>
#include <vector>

#include "louhi/agent/agent.h"

namespace louhi::test {

// What should run on a node, as a test says.
class FakeDesired final : public agent::Desired {
 public:
  bool ready() const override {
    std::lock_guard<std::mutex> lock(_mutex);
    return _ready;
  }
  std::vector<agent::Assignment> assignments() const override {
    std::lock_guard<std::mutex> lock(_mutex);
    return _assignments;
  }
  void set(std::vector<agent::Assignment> assignments, bool ready = true) {
    std::lock_guard<std::mutex> lock(_mutex);
    _assignments = std::move(assignments);
    _ready = ready;
  }

 private:
  mutable std::mutex _mutex;
  std::vector<agent::Assignment> _assignments;
  bool _ready = true;
};

}  // namespace louhi::test
