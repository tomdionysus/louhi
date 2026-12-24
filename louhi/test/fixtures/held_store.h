//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <boost/asio/post.hpp>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "louhi/store/memory_store.h"

namespace louhi::test {

// A store whose writes are held until released, or failed: the Dagda store's
// writes complete later than a read on this node could see them. Held and
// failed both, a write is answered as failed and lands when released.
class HeldStore final : public store::Store {
 public:
  bool hold = false;
  bool fail = false;
  // How many writes are taken before `fail` begins.
  size_t taken_first = 0;
  runtime::Error::Kind fail_kind = runtime::Error::Kind::timed_out;
  bool unready = false;
  bool ready() const override { return !unready && _inner.ready(); }
  std::optional<store::Bytes> get(const std::string& key) const override { return _inner.get(key); }
  std::vector<std::pair<std::string, store::Bytes>> list(const std::string& prefix) const override { return _inner.list(prefix); }
  void put(const std::string& key, store::Bytes value, store::Deadline deadline, store::Executor executor, store::Completion<store::Done> done) override {
    if (fail && taken_first > 0) {
      --taken_first;
      return _inner.put(key, std::move(value), deadline, std::move(executor), std::move(done));
    }
    if (fail) {
      boost::asio::post(executor, [done, kind = fail_kind] { done(runtime::Error{kind, "no answer"}); });
      if (hold)
        _held.push_back([this, key, value = std::move(value), deadline, executor]() mutable {
          _inner.put(key, std::move(value), deadline, executor, [](runtime::Result<store::Done>) {});
        });
      return;
    }
    if (!hold) return _inner.put(key, std::move(value), deadline, std::move(executor), std::move(done));
    _held.push_back([this, key, value = std::move(value), deadline, executor, done]() mutable { _inner.put(key, std::move(value), deadline, executor, done); });
  }
  void erase(const std::string& key, store::Deadline deadline, store::Executor executor, store::Completion<store::Done> done) override {
    _inner.erase(key, deadline, std::move(executor), std::move(done));
  }
  std::vector<store::Version> versions(const std::string& key) const override { return _inner.versions(key); }
  std::vector<std::string> unsettled(const std::string& prefix) const override { return _inner.unsettled(prefix); }
  void settle(const std::string& key, std::vector<store::Token> tokens, std::optional<store::Bytes> value, store::Deadline deadline, store::Executor executor,
              store::Completion<store::Done> done) override {
    _inner.settle(key, std::move(tokens), std::move(value), deadline, std::move(executor), std::move(done));
  }
  void conflict(const std::string& key, std::vector<std::optional<store::Bytes>> values) { _inner.conflict(key, std::move(values)); }
  uint64_t watch(const std::string& prefix, store::Executor executor, std::function<void()> changed) override {
    return _inner.watch(prefix, std::move(executor), std::move(changed));
  }
  void unwatch(uint64_t id) override { _inner.unwatch(id); }
  void release() {
    auto held = std::move(_held);
    _held.clear();
    for (auto& f : held) f();
  }

 private:
  store::MemoryStore _inner;
  std::vector<std::function<void()>> _held;
};

}  // namespace louhi::test
