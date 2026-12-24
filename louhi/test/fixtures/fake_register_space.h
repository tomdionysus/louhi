//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <algorithm>
#include <boost/asio/post.hpp>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "louhi/store/register_space.h"

// A register space in memory (store/register_space.h): every head kept as a
// snapshot by its generation, so the changes between any two are a diff of
// two snapshots; a peer's write is a commit no caller waits on. A test fails
// the next load, change read or caught-up answer as it likes, has a peer's
// commit arrive with that answer, has the space let go of its older heads, as
// Dagda's upkeep does when it cuts its history, leaves a commit unanswered, and has a peer's commit told of
// before the current view holds it. A peer's write that had not seen what is
// held leaves the key unsettled, and a commit is refused as Dagda refuses it.
// Thread-safe.
namespace louhi::test {

class FakeRegisterSpace final : public store::RegisterSpace {
 public:
  FakeRegisterSpace() : _snapshots(1) {}

  int fail_loads = 0;
  int fail_changes = 0;
  int fail_caught_up = 0;
  // Loads that fail once a change read has failed.
  int fail_loads_after_changes = 0;
  // Commits are made and never answered.
  bool silent_commits = false;
  // Folded in by the next caught-up answer, as Dagda moves the view to the head
  // it names.
  std::vector<store::Op> arrives_with_caught_up;

  store::Head current() const override {
    std::lock_guard<std::mutex> lock(_mutex);
    return head_of(_view);
  }
  void load(std::optional<store::Head> at, store::Deadline, store::Executor executor,
            store::Completion<std::pair<store::Head, std::vector<store::Entry>>> done) override {
    std::lock_guard<std::mutex> lock(_mutex);
    ++loads;
    if (fail_loads > 0) {
      --fail_loads;
      return post(executor, std::move(done), runtime::Error{runtime::Error::Kind::unavailable, "no answer"});
    }
    if (at && at->generation < _held_from)
      return post(executor, std::move(done), runtime::Error{runtime::Error::Kind::unavailable, "this node does not hold the head"});
    const size_t generation = at ? at->generation : _view;
    std::vector<store::Entry> entries;
    for (const auto& [key, held] : _snapshots.at(generation)) entries.push_back({key, held.value, held.versions});
    post(executor, std::move(done), std::make_pair(head_of(generation), std::move(entries)));
  }
  void changes(store::Head before, store::Head after, store::Deadline, store::Executor executor, store::Completion<std::vector<store::Change>> done) override {
    std::lock_guard<std::mutex> lock(_mutex);
    if (fail_changes > 0) {
      --fail_changes;
      fail_loads += std::exchange(fail_loads_after_changes, 0);
      return post(executor, std::move(done), runtime::Error{runtime::Error::Kind::unavailable, "no answer"});
    }
    if (before.generation < _held_from || after.generation < _held_from) {
      fail_loads += std::exchange(fail_loads_after_changes, 0);
      return post(executor, std::move(done), runtime::Error{runtime::Error::Kind::unavailable, "this node does not hold the head"});
    }
    const auto& a = _snapshots.at(before.generation);
    const auto& b = _snapshots.at(after.generation);
    std::vector<store::Change> out;
    for (const auto& [key, held] : b) {
      const auto old = a.find(key);
      if (old == a.end() || old->second != held) out.push_back({key, held.value, held.versions});
    }
    for (const auto& [key, held] : a)
      if (b.count(key) == 0) out.push_back({key, std::nullopt});
    post(executor, std::move(done), std::move(out));
  }
  void commit(std::vector<store::Op> ops, store::Deadline, store::Executor executor, store::Completion<store::Done> done) override {
    std::vector<Moved> told;
    {
      std::lock_guard<std::mutex> lock(_mutex);
      committed.insert(committed.end(), ops.begin(), ops.end());
      for (const auto& op : ops)
        if (!settles(op)) return post(executor, std::move(done), runtime::Error{runtime::Error::Kind::conflicted, op.key + " holds other versions"});
      told = apply(ops);
      if (!silent_commits) post(executor, std::move(done), store::Done{});
    }
    for (auto& [watcher, move] : told) boost::asio::post(watcher.first, [fn = watcher.second, move] { fn(move.first, move.second); });
  }
  void caught_up(store::Deadline, store::Executor executor, store::Completion<store::Head> done) override {
    std::vector<Moved> told;
    {
      std::lock_guard<std::mutex> lock(_mutex);
      if (fail_caught_up > 0) {
        --fail_caught_up;
        return post(executor, std::move(done), runtime::Error{runtime::Error::Kind::unavailable, "a peer did not answer"});
      }
      if (!arrives_with_caught_up.empty()) told = apply(std::exchange(arrives_with_caught_up, {}));
      post(executor, std::move(done), head_of(_snapshots.size() - 1));
    }
    for (auto& [watcher, move] : told) boost::asio::post(watcher.first, [fn = watcher.second, move] { fn(move.first, move.second); });
  }
  uint64_t watch(store::Executor executor, std::function<void(store::Head, store::Head)> moved) override {
    std::lock_guard<std::mutex> lock(_mutex);
    const uint64_t id = _next++;
    _watchers.emplace(id, std::make_pair(std::move(executor), std::move(moved)));
    return id;
  }
  void unwatch(uint64_t id) override {
    std::lock_guard<std::mutex> lock(_mutex);
    _watchers.erase(id);
  }

  // A peer's commit arriving: the head moves, no caller waits.
  void peer(std::vector<store::Op> ops) {
    std::vector<Moved> told;
    {
      std::lock_guard<std::mutex> lock(_mutex);
      told = apply(ops);
    }
    for (auto& [watcher, move] : told) boost::asio::post(watcher.first, [fn = watcher.second, move] { fn(move.first, move.second); });
  }

  // A peer's write arriving that had not seen what is held: the key holds these
  // versions, the one read first.
  void peer_conflict(const std::string& key, std::vector<std::optional<store::Bytes>> values) {
    std::vector<Moved> told;
    {
      std::lock_guard<std::mutex> lock(_mutex);
      auto next = _snapshots.back();
      Held held{values.front(), {}};
      for (auto& value : values) held.versions.push_back({std::move(value), token()});
      next[key] = std::move(held);
      told = move_to(std::move(next));
    }
    for (auto& [watcher, move] : told) boost::asio::post(watcher.first, [fn = watcher.second, move] { fn(move.first, move.second); });
  }

  // The same as peer(), but the current view stays where it was, with no notice when it
  // moves: Dagda tells of the head a peer's acceptance made, and its view moves
  // only when something reads the space (heads::Space::accept, current). With
  // `cut`, the space's history is cut to the head it makes.
  void peer_ahead_of_the_view(std::vector<store::Op> ops, bool cut = false) {
    std::vector<Moved> told;
    {
      std::lock_guard<std::mutex> lock(_mutex);
      const size_t view = _view;
      if (cut) _held_from = _snapshots.size();
      told = apply(ops);
      _view = view;
    }
    for (auto& [watcher, move] : told) boost::asio::post(watcher.first, [fn = watcher.second, move] { fn(move.first, move.second); });
  }

  // As peer(), and the space's history is cut to the head it makes.
  void merged(std::vector<store::Op> ops) {
    {
      std::lock_guard<std::mutex> lock(_mutex);
      _held_from = _snapshots.size();
    }
    peer(std::move(ops));
  }

  int loads = 0;
  // Every op a commit was asked for, refused or not.
  std::vector<store::Op> committed;

 private:
  struct Held {
    std::optional<store::Bytes> value;
    std::vector<store::Version> versions;
    bool operator==(const Held&) const = default;
  };
  using Watcher = std::pair<store::Executor, std::function<void(store::Head, store::Head)>>;
  using Moved = std::pair<Watcher, std::pair<store::Head, store::Head>>;

  static store::Head head_of(size_t generation) {
    store::Head head;
    head.generation = generation;
    head.hash[0] = static_cast<uint8_t>(generation);
    return head;
  }
  // Under _mutex, as the rest down to post().
  store::Token token() {
    store::Token out{};
    const uint64_t n = ++_tokens;
    for (size_t i = 0; i < sizeof n; ++i) out[i] = static_cast<uint8_t>(n >> (8 * i));
    return out;
  }
  // Whether the key holds exactly the versions the op settles, or one where it settles none.
  bool settles(const store::Op& op) const {
    std::vector<store::Token> held;
    const auto found = _snapshots.back().find(op.key);
    if (found != _snapshots.back().end())
      for (const auto& version : found->second.versions) held.push_back(version.token);
    return held.size() == op.settles.size() && std::is_permutation(held.begin(), held.end(), op.settles.begin());
  }
  std::vector<Moved> apply(const std::vector<store::Op>& ops) {
    auto next = _snapshots.back();
    for (const auto& op : ops) {
      if (op.value)
        next[op.key] = Held{op.value, {}};
      else
        next.erase(op.key);
    }
    return move_to(std::move(next));
  }
  std::vector<Moved> move_to(std::map<std::string, Held> next) {
    const store::Head before = head_of(_snapshots.size() - 1);
    _snapshots.push_back(std::move(next));
    _view = _snapshots.size() - 1;
    const store::Head after = head_of(_snapshots.size() - 1);
    std::vector<Moved> told;
    for (const auto& [id, watcher] : _watchers) told.push_back({watcher, {before, after}});
    return told;
  }
  // The completion takes the value or the error as its Result.
  template <class Done, class Value>
  static void post(const store::Executor& executor, Done done, Value value) {
    boost::asio::post(executor, [done = std::move(done), value = std::move(value)]() mutable { done(std::move(value)); });
  }

  mutable std::mutex _mutex;
  std::vector<std::map<std::string, Held>> _snapshots;
  uint64_t _tokens = 0;
  // The generation current() answers, and a load with no head given.
  size_t _view = 0;
  // The oldest generation still held.
  size_t _held_from = 0;
  std::map<uint64_t, Watcher> _watchers;
  uint64_t _next = 1;
};

}  // namespace louhi::test
