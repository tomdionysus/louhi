//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/store/dagda_store.h"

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
    // a notice only prompts a catch-up from the head last applied.
    std::weak_ptr<DagdaStore> weak = self;
    self->_watch = self->_space.watch(self->_strand, [weak](Head, Head) {
      if (auto again = weak.lock()) again->sync();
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
  _space.load(_options.call, _strand, [self](Result<std::pair<Head, std::vector<Entry>>> got) {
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
      for (auto& entry : got.value().second) self->_entries.emplace(std::move(entry.key), std::move(entry.value));
      self->_loaded = true;
    }
    self->_applied = got.value().first;
    self->_logger.info("records loaded: " + std::to_string(got.value().second.size()));
    self->prompt({}, true);
    self->sync();
    self->catch_up();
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
  const Head target = _space.current();
  if (target == _applied) return release();
  _syncing = true;
  _again = false;
  auto self = shared_from_this();
  _space.changes(_applied, target, _options.call, _strand, [self, target](Result<std::vector<Change>> got) {
    self->_syncing = false;
    if (self->_stopped) return;
    if (!got.ok()) {
      self->_logger.warn("catching the records up failed (" + got.error().message + "); trying again");
      std::weak_ptr<DagdaStore> weak = self;
      self->_options.after(self->_options.backoff, [weak] {
        if (auto again = weak.lock()) asio::dispatch(again->_strand, [again] { again->sync(); });
      });
      return;
    }
    std::vector<std::string> keys;
    {
      dannan::contract::Lock lock(self->_mutex);
      for (auto& change : got.value()) {
        keys.push_back(change.key);
        if (change.after)
          self->_entries[change.key] = std::move(*change.after);
        else
          self->_entries.erase(change.key);
      }
    }
    self->_applied = target;
    self->prompt(keys, false);
    self->release();
    if (self->_again) self->sync();
  });
}

void DagdaStore::release() {
  for (auto it = _waiters.begin(); it != _waiters.end();) {
    if (it->generation <= _applied.generation) {
      asio::post(it->executor, [done = std::move(it->done)] { done(Done{}); });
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
  write(Op{key, std::move(value)}, deadline, std::move(executor), std::move(done));
}

void DagdaStore::erase(const std::string& key, Deadline deadline, Executor executor, Completion<Done> done) {
  write(Op{key, std::nullopt}, deadline, std::move(executor), std::move(done));
}

void DagdaStore::write(Op op, Deadline deadline, Executor executor, Completion<Done> done) {
  auto self = shared_from_this();
  std::vector<Op> ops;
  ops.push_back(std::move(op));
  _space.commit(std::move(ops), deadline, _strand, [self, executor, done = std::move(done)](Result<Done> committed) mutable {
    if (!committed.ok()) {
      asio::post(executor, [done = std::move(done), error = committed.error()] { done(error); });
      return;
    }
    // Complete once the mirror holds the head the commit made, so the write
    // is read back here when `done` runs.
    self->_waiters.push_back({self->_space.current().generation, executor, std::move(done)});
    self->sync();
  });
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
