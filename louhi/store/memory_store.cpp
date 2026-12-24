//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/store/memory_store.h"

#include <algorithm>
#include <boost/asio/post.hpp>
#include <utility>

namespace louhi::store {

namespace asio = boost::asio;

std::optional<Bytes> MemoryStore::get(const std::string& key) const {
  dannan::contract::Lock lock(_mutex);
  const auto found = _records.find(key);
  if (found == _records.end()) return std::nullopt;
  return found->second;
}

std::vector<std::pair<std::string, Bytes>> MemoryStore::list(const std::string& prefix) const {
  dannan::contract::Lock lock(_mutex);
  std::vector<std::pair<std::string, Bytes>> out;
  for (auto it = _records.lower_bound(prefix); it != _records.end() && it->first.compare(0, prefix.size(), prefix) == 0; ++it) out.emplace_back(*it);
  return out;
}

void MemoryStore::put(const std::string& key, Bytes value, Deadline, Executor executor, Completion<Done> done) {
  write(key, {}, std::move(value), std::move(executor), std::move(done));
}

void MemoryStore::erase(const std::string& key, Deadline, Executor executor, Completion<Done> done) {
  write(key, {}, std::nullopt, std::move(executor), std::move(done));
}

void MemoryStore::settle(const std::string& key, std::vector<Token> tokens, std::optional<Bytes> value, Deadline, Executor executor, Completion<Done> done) {
  if (tokens.empty()) {
    asio::post(executor, [done = std::move(done)] { done(runtime::Error{runtime::Error::Kind::refused, "settling names no version"}); });
    return;
  }
  write(key, tokens, std::move(value), std::move(executor), std::move(done));
}

void MemoryStore::write(const std::string& key, const std::vector<Token>& settles, std::optional<Bytes> value, Executor executor, Completion<Done> done) {
  bool holds = false;
  bool changed = true;
  {
    dannan::contract::Lock lock(_mutex);
    const auto found = _unsettled.find(key);
    std::vector<Token> held;
    if (found != _unsettled.end())
      for (const auto& version : found->second) held.push_back(version.token);
    holds = std::is_permutation(held.begin(), held.end(), settles.begin(), settles.end());
    if (holds) {
      if (value)
        _records[key] = std::move(*value);
      else
        changed = _records.erase(key) == 1 || !held.empty();
      _unsettled.erase(key);
    }
  }
  if (!holds) {
    asio::post(executor, [done = std::move(done), key] { done(runtime::Error{runtime::Error::Kind::conflicted, key + " holds other versions"}); });
    return;
  }
  if (changed) notify(key);
  asio::post(executor, [done = std::move(done)] { done(Done{}); });
}

std::vector<Version> MemoryStore::versions(const std::string& key) const {
  dannan::contract::Lock lock(_mutex);
  const auto found = _unsettled.find(key);
  return found == _unsettled.end() ? std::vector<Version>{} : found->second;
}

std::vector<std::string> MemoryStore::unsettled(const std::string& prefix) const {
  dannan::contract::Lock lock(_mutex);
  std::vector<std::string> out;
  for (auto it = _unsettled.lower_bound(prefix); it != _unsettled.end() && it->first.starts_with(prefix); ++it) out.push_back(it->first);
  return out;
}

void MemoryStore::conflict(const std::string& key, std::vector<std::optional<Bytes>> values) {
  {
    dannan::contract::Lock lock(_mutex);
    std::vector<Version> versions;
    for (auto& value : values) {
      Version version{std::move(value), {}};
      const uint64_t n = ++_tokens;
      for (size_t i = 0; i < sizeof n; ++i) version.token[i] = static_cast<uint8_t>(n >> (8 * i));
      versions.push_back(std::move(version));
    }
    if (versions.front().value)
      _records[key] = *versions.front().value;
    else
      _records.erase(key);
    _unsettled[key] = std::move(versions);
  }
  notify(key);
}

uint64_t MemoryStore::watch(const std::string& prefix, Executor executor, std::function<void()> changed) {
  dannan::contract::Lock lock(_mutex);
  const uint64_t id = ++_next_watch;
  _watchers[id] = Watcher{prefix, std::move(executor), std::move(changed)};
  return id;
}

void MemoryStore::unwatch(uint64_t id) {
  dannan::contract::Lock lock(_mutex);
  _watchers.erase(id);
}

void MemoryStore::notify(const std::string& key) {
  std::vector<Watcher> due;
  {
    dannan::contract::Lock lock(_mutex);
    for (const auto& [id, w] : _watchers) {
      if (key.compare(0, w.prefix.size(), w.prefix) == 0) due.push_back(w);
    }
  }
  for (const auto& w : due) asio::post(w.executor, w.changed);
}

}  // namespace louhi::store
