//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "dannan/status/readiness.h"
#include "louhi/agent/specs.h"
#include "louhi/model/records.h"
#include "louhi/runtime/driver.h"

// What a node reports of itself (design, "The node"): a NodeStatus built from
// what its runtime says and what is placed on it. Pure; the node writes it
// under its own key and advertises it.
namespace louhi::node {

struct Facts {
  model::NodeId self;
  // What the runtime said of itself; empty when it could not be reached.
  std::optional<runtime::RuntimeInfo> runtime;
  // Why it could not be reached.
  std::string runtime_error;
  // The operator allows tasks on a node that cannot enforce memory limits.
  bool allow_unenforced_memory = false;
  // The operator allows tasks on a runtime without user namespaces.
  bool allow_without_user_namespaces = false;
  // The operator allows tasks on a runtime that cannot bound storage.
  bool allow_unbounded_storage = false;
  // Whether the store holds the whole desired state (store/store.h, ready).
  bool store_whole = true;
  // What the operator offers of the machine, when it is shared (zero: all
  // of it): the total reported, and admitted against, is the smaller.
  uint32_t offer_cpu_millis = 0;
  uint32_t offer_memory_mib = 0;
};

// The node is ready when its runtime answers, can enforce memory limits, can
// bound storage and has user namespaces, or the operator allows it to lack
// any of them. Every degradation is a condition, even one the operator allows. Allocation counts the tasks placed here and wanted
// running, saturating. Text from the runtime is cut to the record's bounds,
// so the result always validates.
model::NodeStatus node_status(const Facts& facts, const std::vector<agent::Assignment>& placed, uint64_t sequence, uint64_t observed_unix_ms);

// One of Louhi's checks in the node's health (dannan/status/readiness.h). The
// reason may hold a path: only for callers with a credential.
struct Check {
  std::string name;
  dannan::status::Health health = dannan::status::Health::ready;
  std::string reason;
};

// `status`, made from `facts`, as health checks. louhi.runtime: not_ready when
// no task can be launched here, degraded when tasks run without something the
// runtime should enforce. louhi.store: degraded until the store is whole.
// Always both, so a check that recovers says so.
std::vector<Check> health_checks(const Facts& facts, const model::NodeStatus& status);

// Whether two reports say the same thing, sequence and time aside: a node
// writes and advertises again only when they differ.
bool same_report(const model::NodeStatus& a, const model::NodeStatus& b);

}  // namespace louhi::node
