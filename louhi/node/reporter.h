//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include "dannan/contract/thread_safety.h"
#include "dannan/status/log.h"
#include "louhi/agent/agent.h"
#include "louhi/node/status.h"
#include "louhi/store/store.h"

// The node's report of itself, kept current (design, "The node"): at once and
// then every interval it asks the runtime what it is, builds the NodeStatus,
// and when that says something new, the last write failed, or the store holds an
// older report beside it, logs its
// conditions, writes it to the store and publishes it. Capacity is read from
// the stored record, so this runs on its own timer whatever the node prints.
namespace louhi::node {

class StatusReporter : public std::enable_shared_from_this<StatusReporter> {
 public:
  struct Options {
    // From one answer of the runtime to the next question.
    std::chrono::milliseconds interval{10'000};
    runtime::Deadline describe_deadline{10'000};
    runtime::Deadline write_deadline{30'000};
  };
  // Called with each new report, under this component's lock: waits on
  // nothing and never calls back.
  using Publish = std::function<void(const model::NodeStatus&)>;

  // Called with each of Louhi's health checks after every answer of the
  // runtime, changed or not, as Publish is. A check stands for `valid_for`: one
  // not given again by then is out of date, and the node not ready.
  using PushCheck = std::function<void(const Check&, std::chrono::milliseconds valid_for)>;

  // `fixed` is what does not change while the node runs: its id, and what the
  // operator allows and offers. The runtime's answer and the store's state are
  // filled in here. `publish` and `push`
  // may be empty. Everything by reference, and the
  // clock's sources, outlive stop().
  StatusReporter(runtime::Driver& driver, const agent::Desired& desired, store::Store& store, Facts fixed, agent::Clock clock, runtime::Executor executor,
                 dannan::status::ScopedLogger logger, Publish publish, PushCheck push, Options options);
  StatusReporter(runtime::Driver& driver, const agent::Desired& desired, store::Store& store, Facts fixed, agent::Clock clock, runtime::Executor executor,
                 dannan::status::ScopedLogger logger, Publish publish = {}, PushCheck push = {})
      : StatusReporter(driver, desired, store, std::move(fixed), std::move(clock), std::move(executor), std::move(logger), std::move(publish), std::move(push),
                       Options()) {}

  // Waits on nothing; thread-safe.
  void start();
  // Once it returns, nothing handed to the constructor is used again, and an
  // answer still to come does nothing. Waits at most for a report being made,
  // which waits on nothing; thread-safe.
  void stop();

  // The last report made, empty before the first. Thread-safe.
  std::optional<model::NodeStatus> last() const;

 private:
  void ask() DANNAN_EXCLUDES(_mutex);
  void answered(runtime::Result<runtime::RuntimeInfo> answer) DANNAN_EXCLUDES(_mutex);
  void write(const model::NodeStatus& status) DANNAN_REQUIRES(_mutex);

  runtime::Driver& _driver;
  const agent::Desired& _desired;
  store::Store& _store;
  const Facts _fixed;
  const agent::Clock _clock;
  const runtime::Executor _executor;
  const dannan::status::ScopedLogger _logger;
  const Publish _publish;
  const PushCheck _push;
  const Options _options;

  mutable dannan::contract::Mutex _mutex;
  bool _stopped DANNAN_GUARDED_BY(_mutex) = false;
  // The last write did not reach the store, so the next report is written
  // even when it says nothing new.
  bool _unwritten DANNAN_GUARDED_BY(_mutex) = false;
  uint64_t _sequence DANNAN_GUARDED_BY(_mutex) = 0;
  std::optional<model::NodeStatus> _last DANNAN_GUARDED_BY(_mutex);
};

}  // namespace louhi::node
