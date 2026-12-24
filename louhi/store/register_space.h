//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <array>
#include <compare>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "louhi/store/store.h"

// One register space as the Dagda store uses it (TODO/2026-11-23-dagda-store.md):
// Dagda's Context::registers() and heads() for the records space, in Louhi's
// terms, behind an interface so the store's tests use a fake and the real one
// is a thin adapter (dagda_space.h).
//
// Every call that waits takes a deadline and posts its completion to the
// caller's executor, once, never inline. Thread-safe.
namespace louhi::store {

// A head of the space: Dagda's HeadIdentity.
struct Head {
  uint64_t generation = 0;
  std::array<uint8_t, 32> hash{};
  auto operator<=>(const Head&) const = default;
};

// `value` is none only for an unsettled key whose greatest version is a removal.
struct Entry {
  std::string key;
  std::optional<Bytes> value;
  // Every version of an unsettled key, the one read as `value` first; empty for
  // a key that holds one.
  std::vector<Version> versions = {};
  bool operator==(const Entry&) const = default;
};

// A key whose register differs between two heads: its value after, or none
// for a key removed (a tombstone) or expired.
struct Change {
  std::string key;
  std::optional<Bytes> after;
  // As an entry's.
  std::vector<Version> versions = {};
  bool operator==(const Change&) const = default;
};

// A write: a put, or a removal when `value` is none.
struct Op {
  std::string key;
  std::optional<Bytes> value;
  // The versions it settles; empty for a plain write, which an unsettled key refuses.
  std::vector<Token> settles = {};
};

class RegisterSpace {
 public:
  virtual ~RegisterSpace() = default;

  // The head of the current view. It can be behind the last move watch() told
  // of, and nothing tells when it follows. Waits on nothing.
  virtual Head current() const = 0;
  // Every live register and every unsettled one, in key order, at the head `at`, which this node holds,
  // or at the space's current view when none is given; the head they were all
  // read at with them.
  virtual void load(std::optional<Head> at, Deadline deadline, Executor executor, Completion<std::pair<Head, std::vector<Entry>>> done) = 0;
  // The keys whose registers differ between two heads this node holds. Fails for
  // a head it no longer holds, then and ever after.
  virtual void changes(Head before, Head after, Deadline deadline, Executor executor, Completion<std::vector<Change>> done) = 0;
  // The ops in one commit, all or nothing: `conflicted` when a key does not hold
  // exactly the versions its op settles.
  virtual void commit(std::vector<Op> ops, Deadline deadline, Executor executor, Completion<Done> done) = 0;
  // The head at which this node holds all that its active peers held at the
  // call (Dagda's caught-up signal, asked fresh), by then the current one or
  // behind it; a node alone answers at once. Waits by `deadline` for this node
  // to catch up, and fails, saying who it is behind or has not heard, when it
  // has not.
  virtual void caught_up(Deadline deadline, Executor executor, Completion<Head> done) = 0;
  // `moved` is posted to `executor`, in order, each time this node's head
  // moves, a peer's commit arriving included: each one's before is the last
  // one's after. Waits on nothing.
  virtual uint64_t watch(Executor executor, std::function<void(Head before, Head after)> moved) = 0;
  virtual void unwatch(uint64_t id) = 0;
};

}  // namespace louhi::store
