//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <map>
#include <string>

#include "dannan/contract/thread_safety.h"
#include "louhi/store/store.h"

// The store in one process's memory: for tests, and for a single node until
// the Dagda store exists. Its writes come one after another, so a key is
// unsettled only where conflict() makes it so; nothing survives the process.
//
// A node's store is made `Whole::never`: it holds only what was written since
// the process started, so an absence in it proves nothing, and an agent over
// it removes nothing it does not recognise (discipline 3). Tests that stand
// for a whole store use the default.
namespace louhi::store {

class MemoryStore final : public Store {
 public:
  enum class Whole : uint8_t { always, never };
  explicit MemoryStore(Whole whole = Whole::always) : _whole(whole) {}

  bool ready() const override { return _whole == Whole::always; }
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

  // For tests: `key` comes to hold these versions, the one read first, as when
  // a peer's write arrives that had not seen this node's.
  void conflict(const std::string& key, std::vector<std::optional<Bytes>> values);

 private:
  struct Watcher {
    std::string prefix;
    Executor executor;
    std::function<void()> changed;
  };
  void notify(const std::string& key) DANNAN_EXCLUDES(_mutex);
  // Replaces what `key` holds, if that is exactly the versions `settles` names:
  // none for a key that holds one or nothing.
  void write(const std::string& key, const std::vector<Token>& settles, std::optional<Bytes> value, Executor executor, Completion<Done> done)
      DANNAN_EXCLUDES(_mutex);

  const Whole _whole;
  mutable dannan::contract::Mutex _mutex;
  std::map<std::string, Bytes> _records DANNAN_GUARDED_BY(_mutex);
  // Every version of each unsettled key; the one read is in `_records` too,
  // unless it is a removal.
  std::map<std::string, std::vector<Version>> _unsettled DANNAN_GUARDED_BY(_mutex);
  uint64_t _tokens DANNAN_GUARDED_BY(_mutex) = 0;
  std::map<uint64_t, Watcher> _watchers DANNAN_GUARDED_BY(_mutex);
  uint64_t _next_watch DANNAN_GUARDED_BY(_mutex) = 0;
};

}  // namespace louhi::store
