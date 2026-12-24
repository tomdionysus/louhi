//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/node/settler.h"

#include <algorithm>
#include <optional>
#include <utility>

#include "louhi/model/codec.h"
#include "louhi/model/settle.h"

namespace louhi::node {

namespace {

// What is lost of a stop when another is kept: who else asked, and why.
std::string dropped(const std::vector<model::TaskStop>& versions, const model::TaskStop& kept) {
  std::string out;
  for (const auto& each : versions) {
    if (each != kept) out += "; also asked by " + each.requested_by + ": " + each.reason;
  }
  return out;
}

template <class T>
std::string dropped(const std::vector<T>&, const T&) {
  return "";
}

}  // namespace

Settler::Settler(store::Store& store, model::NodeId self, After after, store::Executor executor, dannan::status::ScopedLogger logger, Restate restate,
                 Options options)
    : _store(store),
      _self(self),
      _after(std::move(after)),
      _executor(std::move(executor)),
      _logger(std::move(logger)),
      _restate(std::move(restate)),
      _options(options) {}

void Settler::start() {
  {
    dannan::contract::Lock lock(_mutex);
    if (_stopped) return;
    for (const auto* prefix : {"project/", "quota/", "taskdef/", "taskstop/", "task/", "taskstatus/"})
      _watches.push_back(_store.watch(prefix, _executor, [self = shared_from_this()] { self->look(); }));
  }
  look();
}

void Settler::stop() {
  std::vector<uint64_t> watches;
  {
    dannan::contract::Lock lock(_mutex);
    _stopped = true;
    watches.swap(_watches);
  }
  for (const auto watch : watches) _store.unwatch(watch);
}

void Settler::look() {
  dannan::contract::Lock lock(_mutex);
  if (_stopped) return;
  std::erase_if(_seen, [this](const auto& each) { return _store.versions(each.first).empty(); });
  settle_alike<model::Project>("project/", model::decode_project);
  settle_alike<model::Quota>("quota/", model::decode_quota);
  settle_alike<model::TaskStop>("taskstop/", model::decode_task_stop);
  look_at_definitions();
  look_at_tasks();
  look_at_own_statuses();
}

void Settler::waited() {
  {
    dannan::contract::Lock lock(_mutex);
    _waiting = false;
    for (auto& [key, seen] : _seen) seen.again = true;
  }
  look();
}

Settler::Look Settler::due(const std::string& key, const std::vector<store::Version>& versions) {
  std::vector<store::Token> tokens;
  for (const auto& version : versions) tokens.push_back(version.token);
  std::sort(tokens.begin(), tokens.end());
  auto& seen = _seen[key];
  if (seen.tokens != tokens) {
    seen = {std::move(tokens), false};
    return Look::first;
  }
  return std::exchange(seen.again, false) ? Look::again : Look::skip;
}

template <class T>
void Settler::settle_alike(const std::string& prefix, T (*decode)(std::span<const uint8_t>)) {
  for (const auto& key : _store.unsettled(prefix)) {
    const auto versions = _store.versions(key);
    if (versions.empty()) continue;
    const Look now = due(key, versions);
    if (now == Look::skip) continue;

    std::vector<T> read;
    std::vector<store::Token> tokens;
    std::string unread;
    for (const auto& version : versions) {
      tokens.push_back(version.token);
      if (!version.value) {
        unread = "one is a removal";
        continue;
      }
      try {
        read.push_back(decode(*version.value));
      } catch (const model::DecodeError& bad) {
        unread = std::string("one does not decode: ") + bad.what();
      }
    }
    const auto kept = unread.empty() ? model::settle(read) : std::nullopt;
    if (!kept) {
      if (now == Look::first)
        _logger.warn(key + " has " + std::to_string(versions.size()) +
                     " versions, written by nodes that had not seen each other, and a person must choose: " + (unread.empty() ? "they differ" : unread));
      continue;
    }
    if (now == Look::first) _logger.info("settling " + key + ", whose " + std::to_string(versions.size()) + " versions mean the same" + dropped(read, *kept));
    _store.settle(key, std::move(tokens), model::encode(*kept), _options.write_deadline, _executor,
                  [logger = _logger, key](runtime::Result<store::Done> result) {
                    // Conflicted: another node was first, or another version has arrived and
                    // prompts a new look.
                    if (!result.ok() && result.error().kind != runtime::Error::Kind::conflicted) logger.warn("settling " + key + ": " + result.error().message);
                  });
    look_later();
  }
}

void Settler::look_at_definitions() {
  // Tasks may have been made from each, so none is let go here.
  for (const auto& key : _store.unsettled("taskdef/")) {
    const auto versions = _store.versions(key);
    if (!versions.empty() && due(key, versions) == Look::first)
      _logger.warn(key + " has " + std::to_string(versions.size()) +
                   " versions, registered by nodes that had not seen each other: nothing new runs from it until a person has chosen");
  }
}

void Settler::look_at_tasks() {
  // Only the node that took the call writes a task's record, and once.
  for (const auto& key : _store.unsettled("task/")) {
    const auto versions = _store.versions(key);
    if (!versions.empty() && due(key, versions) == Look::first)
      _logger.error(key + " has " + std::to_string(versions.size()) + " versions, and only one node writes it: a fault, left as it is");
  }
}

void Settler::look_at_own_statuses() {
  const std::string mine = "/" + model::to_string(_self);
  bool ask = false;
  for (const auto& key : _store.unsettled("taskstatus/")) {
    if (!key.ends_with(mine)) continue;
    const auto versions = _store.versions(key);
    if (versions.empty()) continue;
    const Look now = due(key, versions);
    if (now == Look::first) _logger.info(key + ", this node's own, has " + std::to_string(versions.size()) + " versions: reporting it again");
    if (now != Look::skip) ask = true;
  }
  if (!ask) return;
  _restate();
  look_later();
}

void Settler::look_later() {
  if (_waiting) return;
  _waiting = true;
  _after(_options.interval, [self = shared_from_this()] { self->waited(); });
}

}  // namespace louhi::node
