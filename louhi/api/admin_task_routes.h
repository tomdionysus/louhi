//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "dannan/admin/api.h"
#include "dannan/admin/lists.h"
#include "dannan/status/log.h"
#include "louhi/api/api.h"
#include "louhi/api/routes.h"
#include "louhi/model/records.h"
#include "louhi/store/store.h"

// Task definitions, tasks and nodes under /api/v1, on Dannan's admin kit, as
// the admin contract has them (Tir Admin's docs/admin-api.md).
//
// What registers, runs, stops and reads logs is the Api's own operation, handed
// the request as /v1 would hand it and its answer put in the contract's form:
// both have one admission, one set of client tokens and one reading of a body.
// The lists are the kit's, read from this node's copy of the store.
//
// A project's routes are added at projects_scope (admin_auth.h) and demand the
// scope their action needs in the project first, so a caller without it is
// refused alike whether or not the project exists.
namespace louhi::api {

// Something that happened to a task, as far as the store's records of it tell,
// named as events/events.h names it on Lir.
struct TaskEvent {
  std::string event;
  uint64_t at_unix_ms = 0;
  // The node that reported it; empty for what a caller asked.
  std::optional<model::NodeId> node;
  // Who asked, for what a caller asked.
  std::string by;
  std::string reason;
};

class AdminTaskRoutes {
 public:
  // The store and the operations outlive this, and this outlives the admin Api
  // it adds to and every call that Api was given.
  AdminTaskRoutes(store::Store& store, Api& operations, dannan::status::ScopedLogger logger);

  // Once, before the Api is installed.
  void add(dannan::admin::Api& api);

 private:
  using Call = std::shared_ptr<dannan::admin::Call>;

  // Hands the Api `method` on the call's own path under /v1, and answers with
  // what it says: `success` where it succeeded.
  void operate(const Call& call, std::string_view method, std::string body, dannan::http::Status success);
  // The same with the call's body, of which only `fields` are taken.
  void operate_with_body(const Call& call, std::vector<dannan::admin::Call::Field> fields, dannan::http::Status success);
  // Whether the caller holds `scope` in the path's project; refused, already
  // answered, when not.
  bool admitted(const Call& call, Scope scope) const;
  // admitted() to read, and the project exists.
  bool listable(const Call& call) const;
  template <class T>
  void list(const Call& call, const dannan::admin::ListSpec<T>& spec, std::function<std::vector<T>()> items) const;
  // The records under `prefix`, one that does not decode logged and left out.
  template <class T>
  std::vector<T> records(const std::string& prefix, T (*decode)(std::span<const uint8_t>)) const;
  // One node as it last reported itself, and as `placed` the tasks on it that
  // the caller may read: those it has not reported stopped.
  void node(const Call& call) const;
  // A task's run, the stop asked for it, and from each node's last report when
  // it started and when it stopped or was parked. The store keeps no report but
  // the last, so an earlier start of a task relaunched is not among them.
  void events(const Call& call) const;
  std::vector<TaskEvent> events_of(const model::Task& task) const;
  void skipped(const std::string& key, const std::string& why) const;

  store::Store& _store;
  Api& _operations;
  const dannan::status::ScopedLogger _logger;
  const dannan::admin::ListSpec<model::TaskDefinition> _definitions;
  const dannan::admin::ListSpec<model::Task> _tasks;
  const dannan::admin::ListSpec<model::NodeStatus> _nodes;
  const dannan::admin::ListSpec<TaskEvent> _events;
};

}  // namespace louhi::api
