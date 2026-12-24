//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/store/dagda_store.h"

#include <algorithm>
#include <boost/asio/dispatch.hpp>
#include <boost/asio/post.hpp>
#include <utility>

namespace louhi::store {

namespace asio = boost::asio;
using runtime::Result;

DagdaStore::DagdaStore(RegisterSpace& space, asio::any_io_executor io, dannan::status::ScopedLogger logger, Options options)
    : _space(space), _strand(asio::make_strand(io)), _logger(std::move(logger)), _options(std::move(options)) {}

void DagdaStore::start() {
  auto self = shared_from_this();
  asio::dispatch(_strand, [self] {
    // Watch first, so no move between the load and the first notice is missed:
    // a notice names the head to catch up to from the one last applied.
    std::weak_ptr<DagdaStore> weak = self;
    self->_watch = self->_space.watch(self->_strand, [weak](Head, Head after) {
      auto again = weak.lock();
      if (!again) return;
      again->_told = after;
      again->sync();
    });
    self->load();
  });
}

void DagdaStore::stop() {
  auto self = shared_from_this();
  asio::dispatch(_strand, [self] {
    self->_stopped = true;
    if (self->_watch) self->_space.unwatch(*self->_watch);
    self->_watch.reset();
  });
}

void DagdaStore::load() {
  if (_stopped) return;
  auto self = shared_from_this();
  // At the head a notice named, not at a view still behind it: the view's own
  // head may be gone, and then nothing could be followed from it.
  const Head head = newest();
  _space.load(head == Head{} ? std::nullopt : std::optional<Head>(head), _options.call, _strand, [self](Result<std::pair<Head, std::vector<Entry>>> got) {
    if (self->_stopped) return;
    if (!got.ok()) {
      self->_logger.warn("loading the records failed (" + got.error().message + "); trying again");
      std::weak_ptr<DagdaStore> weak = self;
      self->_options.after(self->_options.backoff, [weak] {
        if (auto again = weak.lock()) asio::dispatch(again->_strand, [again] { again->load(); });
      });
      return;
    }
    {
      dannan::contract::Lock lock(self->_mutex);
      self->_entries.clear();
      self->_unsettled.clear();
      for (auto& entry : got.value().second) self->hold(entry.key, std::move(entry.value), std::move(entry.versions));
      self->_loaded = true;
    }
    const bool first = !std::exchange(self->_started, true);
    self->_syncing = false;
    self->_applied = got.value().first;
    self->_logger.info("records loaded: " + std::to_string(got.value().second.size()));
    self->prompt({}, true);
    self->sync();
    if (first) self->catch_up();
  });
}

void DagdaStore::catch_up() {
  if (_stopped) return;
  auto self = shared_from_this();
  _space.caught_up(_options.call, _strand, [self](Result<Head> got) {
    if (self->_stopped) return;
    if (!got.ok()) {
      self->_logger.warn("not caught up with the peers' records (" + got.error().message + "); not whole yet, asking again");
      std::weak_ptr<DagdaStore> weak = self;
      self->_options.after(self->_options.backoff, [weak] {
        if (auto again = weak.lock()) asio::dispatch(again->_strand, [again] { again->catch_up(); });
      });
      return;
    }
    // Whole once the mirror holds it, which release() sees.
    self->_covered = got.value();
    self->sync();
  });
}

Head DagdaStore::newest() const {
  // A notice can come before the current view holds the head it names, and
  // nothing tells of the view when it follows.
  return std::max(_space.current(), _told);
}

void DagdaStore::sync() {
  {
    dannan::contract::Lock lock(_mutex);
    if (!_loaded) return;
  }
  if (_stopped) return;
  if (_syncing) {
    _again = true;
    return;
  }
  const Head target = newest();
  if (target == _applied) return release();
  _syncing = true;
  _again = false;
  auto self = shared_from_this();
  _space.changes(_applied, target, _options.call, _strand, [self, target](Result<std::vector<Change>> got) {
    if (self->_stopped) return;
    if (!got.ok()) {
      // The space may no longer hold the head last applied (Dagda's upkeep cuts
      // its history to the current one), and then no read from it ever succeeds.
      // A load needs no older head. Still syncing until it is done, so a notice starts nothing.
      self->_logger.warn("reading what changed in the records failed (" + got.error().message + "); loading them anew");
      return self->load();
    }
    self->_syncing = false;
    std::vector<std::string> keys;
    {
      dannan::contract::Lock lock(self->_mutex);
      for (auto& change : got.value()) {
        keys.push_back(change.key);
        self->hold(change.key, std::move(change.after), std::move(change.versions));
      }
    }
    self->_applied = target;
    self->prompt(keys, false);
    self->release();
    if (self->_again) self->sync();
  });
}

void DagdaStore::hold(const std::string& key, std::optional<Bytes> value, std::vector<Version> versions) {
  if (value)
    _entries[key] = std::move(*value);
  else
    _entries.erase(key);
  if (versions.empty())
    _unsettled.erase(key);
  else
    _unsettled[key] = std::move(versions);
}

void DagdaStore::release() {
  for (auto it = _waiters.begin(); it != _waiters.end();) {
    if (*(*it)->generation <= _applied.generation) {
      answer(**it, Done{});
      it = _waiters.erase(it);
    } else {
      ++it;
    }
  }
  if (!_covered || _covered->generation > _applied.generation) return;
  _covered.reset();
  {
    dannan::contract::Lock lock(_mutex);
    _whole = true;
  }
  _logger.info("records whole");
  // The watchers read again, the whole state being here.
  prompt({}, true);
}

void DagdaStore::prompt(const std::vector<std::string>& keys, bool all) {
  std::vector<Watcher> told;
  {
    dannan::contract::Lock lock(_mutex);
    for (const auto& [id, watcher] : _watchers) {
      bool hit = all;
      for (const auto& key : keys)
        if (!hit && key.compare(0, watcher.prefix.size(), watcher.prefix) == 0) hit = true;
      if (hit) told.push_back(watcher);
    }
  }
  for (const auto& watcher : told) asio::post(watcher.executor, watcher.changed);
}

bool DagdaStore::ready() const {
  dannan::contract::Lock lock(_mutex);
  return _loaded && _whole;
}

std::optional<Bytes> DagdaStore::get(const std::string& key) const {
  dannan::contract::Lock lock(_mutex);
  const auto found = _entries.find(key);
  if (found == _entries.end()) return std::nullopt;
  return found->second;
}

std::vector<std::pair<std::string, Bytes>> DagdaStore::list(const std::string& prefix) const {
  dannan::contract::Lock lock(_mutex);
  std::vector<std::pair<std::string, Bytes>> out;
  for (auto it = _entries.lower_bound(prefix); it != _entries.end() && it->first.compare(0, prefix.size(), prefix) == 0; ++it) out.emplace_back(*it);
  return out;
}

void DagdaStore::put(const std::string& key, Bytes value, Deadline deadline, Executor executor, Completion<Done> done) {
  write(Op{key, std::move(value), {}}, deadline, std::move(executor), std::move(done));
}

void DagdaStore::erase(const std::string& key, Deadline deadline, Executor executor, Completion<Done> done) {
  write(Op{key, std::nullopt, {}}, deadline, std::move(executor), std::move(done));
}

void DagdaStore::write(Op op, Deadline deadline, Executor executor, Completion<Done> done) {
  auto self = shared_from_this();
  auto write = std::make_shared<Write>(Write{std::move(executor), std::move(done), std::nullopt});
  std::weak_ptr<DagdaStore> weak = self;
  _options.after(deadline, [weak, write] {
    auto again = weak.lock();
    if (!again) return;
    asio::dispatch(again->_strand, [again, write] {
      answer(*write, runtime::Error{runtime::Error::Kind::timed_out, write->generation ? "in the records, and not yet read back on this node"
                                                                                       : "the records gave no answer by the deadline; the write may yet land"});
      std::erase(again->_waiters, write);
    });
  });
  std::vector<Op> ops;
  ops.push_back(std::move(op));
  _space.commit(std::move(ops), deadline, _strand, [self, write](Result<Done> committed) {
    if (!write->done) return;
    if (!committed.ok()) return answer(*write, committed.error());
    // Complete once the mirror holds the head the commit made, so the write
    // is read back here when `done` runs.
    write->generation = self->_space.current().generation;
    self->_waiters.push_back(write);
    self->sync();
  });
}

void DagdaStore::answer(Write& write, Result<Done> result) {
  if (!write.done) return;
  asio::post(write.executor, [done = std::exchange(write.done, nullptr), result = std::move(result)] { done(result); });
}

std::vector<Version> DagdaStore::versions(const std::string& key) const {
  dannan::contract::Lock lock(_mutex);
  const auto found = _unsettled.find(key);
  return found == _unsettled.end() ? std::vector<Version>{} : found->second;
}

std::vector<std::string> DagdaStore::unsettled(const std::string& prefix) const {
  dannan::contract::Lock lock(_mutex);
  std::vector<std::string> out;
  for (auto it = _unsettled.lower_bound(prefix); it != _unsettled.end() && it->first.starts_with(prefix); ++it) out.push_back(it->first);
  return out;
}

void DagdaStore::settle(const std::string& key, std::vector<Token> tokens, std::optional<Bytes> value, Deadline deadline, Executor executor,
                        Completion<Done> done) {
  // Sent with no token it would be a plain write.
  if (tokens.empty()) {
    asio::post(executor, [done = std::move(done)] { done(runtime::Error{runtime::Error::Kind::refused, "settling names no version"}); });
    return;
  }
  write(Op{key, std::move(value), std::move(tokens)}, deadline, std::move(executor), std::move(done));
}

uint64_t DagdaStore::watch(const std::string& prefix, Executor executor, std::function<void()> changed) {
  dannan::contract::Lock lock(_mutex);
  const uint64_t id = _next_watcher++;
  _watchers.emplace(id, Watcher{prefix, std::move(executor), std::move(changed)});
  return id;
}

void DagdaStore::unwatch(uint64_t id) {
  dannan::contract::Lock lock(_mutex);
  _watchers.erase(id);
}

}  // namespace louhi::store
