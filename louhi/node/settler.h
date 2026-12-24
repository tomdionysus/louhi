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
#include <map>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "dannan/contract/thread_safety.h"
#include "dannan/status/log.h"
#include "louhi/model/records.h"
#include "louhi/store/store.h"

// Settles the records that nodes wrote without seeing each other's write
// (TODO/2026-12-24-settling-records.md), where every version means the same by
// model/settle.h's rule. Every node does this for every such key: they choose
// alike and write the same bytes. What differs is left for a person and logged.
//
// This node's own task statuses are not chosen between here, since only the
// agent knows which is true: it is asked to report again.
namespace louhi::node {

class Settler : public std::enable_shared_from_this<Settler> {
 public:
  struct Options {
    // From acting on a key's versions to acting on the same ones again.
    std::chrono::milliseconds interval{10'000};
    store::Deadline write_deadline{30'000};
  };
  // Calls `fn` after `delay`, on any thread. Waits on nothing.
  using After = std::function<void(std::chrono::milliseconds delay, std::function<void()> fn)>;
  // Called when a task status only this node writes is unsettled, under this
  // component's lock: waits on nothing and never calls back.
  using Restate = std::function<void()>;

  // The store outlives stop().
  Settler(store::Store& store, model::NodeId self, After after, store::Executor executor, dannan::status::ScopedLogger logger, Restate restate,
          Options options);
  Settler(store::Store& store, model::NodeId self, After after, store::Executor executor, dannan::status::ScopedLogger logger, Restate restate)
      : Settler(store, self, std::move(after), std::move(executor), std::move(logger), std::move(restate), Options()) {}

  // Goes over what is unsettled now, and again whenever it may have changed.
  // Called once. Waits on nothing; thread-safe.
  void start();
  // Once it returns, nothing handed to the constructor is used again but to
  // answer a write already made. Waits on nothing but a look in progress, which
  // waits on nothing; thread-safe.
  void stop();

 private:
  // One key's versions as last looked at.
  struct Seen {
    std::vector<store::Token> tokens;
    // The interval has passed since these were acted on.
    bool again = false;
  };
  enum class Look : uint8_t { skip, first, again };

  void look() DANNAN_EXCLUDES(_mutex);
  void waited() DANNAN_EXCLUDES(_mutex);
  // Whether to act on `key`, which holds `versions`, and notes that it was.
  Look due(const std::string& key, const std::vector<store::Version>& versions) DANNAN_REQUIRES(_mutex);
  template <class T>
  void settle_alike(const std::string& prefix, T (*decode)(std::span<const uint8_t>)) DANNAN_REQUIRES(_mutex);
  void look_at_definitions() DANNAN_REQUIRES(_mutex);
  void look_at_tasks() DANNAN_REQUIRES(_mutex);
  void look_at_own_statuses() DANNAN_REQUIRES(_mutex);
  // Looks again after the interval, by one timer at a time.
  void look_later() DANNAN_REQUIRES(_mutex);

  store::Store& _store;
  const model::NodeId _self;
  const After _after;
  const store::Executor _executor;
  const dannan::status::ScopedLogger _logger;
  const Restate _restate;
  const Options _options;

  dannan::contract::Mutex _mutex;
  bool _stopped DANNAN_GUARDED_BY(_mutex) = false;
  bool _waiting DANNAN_GUARDED_BY(_mutex) = false;
  std::vector<uint64_t> _watches DANNAN_GUARDED_BY(_mutex);
  std::map<std::string, Seen> _seen DANNAN_GUARDED_BY(_mutex);
};

}  // namespace louhi::node
