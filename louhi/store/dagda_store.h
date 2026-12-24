//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/strand.hpp>
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "dannan/contract/thread_safety.h"
#include "dannan/status/log.h"
#include "louhi/store/register_space.h"
#include "louhi/store/store.h"

// Louhi's records on a Dagda register space (TODO/2026-11-23-dagda-store.md).
// The Store's reads wait on nothing, so the records are mirrored here: loaded
// at start, then kept to the space's head by applying what changed between
// the head last applied and the current one, each time the head moves (a
// peer's commit included). A write commits to the space and completes once
// the mirror holds the head it made, so a write is read back here when its
// completion runs. A write's deadline is this store's own to keep, for the
// records may not load for as long as it likes: at the deadline the caller is
// answered timed_out, told whether the write is in the records and only not
// read back here, or had no answer and may yet land. The mirror goes on trying.
// An unsettled key is mirrored with every version, so telling what is unsettled
// waits on nothing either, and a move that brings only another version prompts
// the watchers as any other does.
//
// Whole (discipline 3): ready() is false until this node is caught up with its
// peers in the space (RegisterSpace::caught_up) and the mirror holds the head
// that answer covered. A cluster of one is caught up at once (the maintainer,
// 2026-11-23); a node whose agreed peers are down is not whole until a
// majority is back (the maintainer, 2026-12-23). Once whole it stays so. A failed load or caught-up answer is
// asked again after a backoff. A failed change read loads the records anew at
// once: the space lets go of its older heads, and nothing can be read from one
// again. Each is said in the log.
//
// Thread-safe. Its own work runs on a strand of `io`.
namespace louhi::store {

class DagdaStore final : public Store, public std::enable_shared_from_this<DagdaStore> {
 public:
  struct Options {
    Deadline call{30'000};
    // How long a failed load or caught-up answer waits to be asked again.
    std::chrono::milliseconds backoff{5'000};
    // Calls `fn` after `delay`, on any thread. Waits on nothing.
    std::function<void(std::chrono::milliseconds, std::function<void()>)> after;
  };

  // `space` outlives this.
  DagdaStore(RegisterSpace& space, boost::asio::any_io_executor io, dannan::status::ScopedLogger logger, Options options);

  // Watches the space, loads the mirror and catches up with the peers. Waits on nothing.
  void start();
  // Stops watching; nothing more is applied. Waits on nothing.
  void stop();

  bool ready() const override;
  std::optional<Bytes> get(const std::string& key) const override;
  std::vector<std::pair<std::string, Bytes>> list(const std::string& prefix) const override;
  void put(const std::string& key, Bytes value, Deadline deadline, Executor executor, Completion<Done> done) override;
  void erase(const std::string& key, Deadline deadline, Executor executor, Completion<Done> done) override;
  std::vector<Version> versions(const std::string& key) const override;
  std::vector<std::string> unsettled(const std::string& prefix) const override;
  void settle(const std::string& key, std::vector<Token> tokens, std::optional<Bytes> value, Deadline deadline, Executor executor,
              Completion<Done> done) override;
  uint64_t watch(const std::string& prefix, Executor executor, std::function<void()> changed) override;
  void unwatch(uint64_t id) override;

 private:
  struct Watcher {
    std::string prefix;
    Executor executor;
    std::function<void()> changed;
  };
  // A write not yet answered.
  struct Write {
    Executor executor;
    // Empty once answered.
    Completion<Done> done;
    // The generation of the head that holds it, once committed.
    std::optional<uint64_t> generation;
  };

  // The mirror's record of one key, replaced.
  void hold(const std::string& key, std::optional<Bytes> value, std::vector<Version> versions) DANNAN_REQUIRES(_mutex);
  void write(Op op, Deadline deadline, Executor executor, Completion<Done> done);
  // On the strand.
  // Once: whichever comes first of the space's refusal, the mirror and the deadline.
  static void answer(Write& write, runtime::Result<Done> result);
  void load();
  void catch_up();
  void sync();
  // The newest head known here: the last notice's, or the current view's.
  Head newest() const;
  // What the head now applied settles: the writes it holds, and wholeness.
  void release();
  // Prompts the watchers under any of `keys`; every watcher when `all`.
  void prompt(const std::vector<std::string>& keys, bool all);

  RegisterSpace& _space;
  boost::asio::strand<boost::asio::any_io_executor> _strand;
  const dannan::status::ScopedLogger _logger;
  const Options _options;

  mutable dannan::contract::Mutex _mutex;
  std::map<std::string, Bytes> _entries DANNAN_GUARDED_BY(_mutex);
  // Every version of each unsettled key; the one read is in `_entries` too,
  // unless it is a removal.
  std::map<std::string, std::vector<Version>> _unsettled DANNAN_GUARDED_BY(_mutex);
  bool _loaded DANNAN_GUARDED_BY(_mutex) = false;
  bool _whole DANNAN_GUARDED_BY(_mutex) = false;
  std::map<uint64_t, Watcher> _watchers DANNAN_GUARDED_BY(_mutex);
  uint64_t _next_watcher DANNAN_GUARDED_BY(_mutex) = 1;

  // On the strand.
  Head _applied;
  // The head the last notice named.
  Head _told;
  // The head this node was caught up at, until the mirror holds it.
  std::optional<Head> _covered;
  // A change read is out, or the load that answers a failed one.
  bool _syncing = false;
  bool _again = false;
  bool _started = false;
  bool _stopped = false;
  std::optional<uint64_t> _watch;
  // Committed, and waiting for the mirror.
  std::vector<std::shared_ptr<Write>> _waiters;
};

}  // namespace louhi::store
