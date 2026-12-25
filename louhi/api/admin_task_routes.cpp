//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/api/admin_task_routes.h"

#include <boost/json.hpp>
#include <chrono>
#include <initializer_list>
#include <optional>
#include <utility>

#include "louhi/api/admin_auth.h"
#include "louhi/api/admin_errors.h"
#include "louhi/api/json.h"
#include "louhi/model/codec.h"
#include "louhi/model/keys.h"
#include "louhi/model/names.h"
#include "louhi/store/tasks.h"

namespace louhi::api {

namespace {

namespace admin = dannan::admin;
namespace http = dannan::http;
namespace json = boost::json;

constexpr std::string_view kit_prefix = "/api/v1";

using Fields = std::vector<admin::Call::Field>;

// Any kind: the Api's own reading of the body checks each member's.
Fields any_of(std::initializer_list<const char*> names) {
  Fields out;
  for (const char* name : names) out.push_back({name, json::kind::null, false});
  return out;
}

admin::FieldValue time_of(uint64_t unix_ms) { return static_cast<int64_t>(unix_ms); }
admin::FieldValue number_of(uint32_t value) { return static_cast<uint64_t>(value); }

admin::ListSpec<model::TaskDefinition> definition_list() {
  using T = model::TaskDefinition;
  std::vector<admin::ListSpec<T>::Field> fields;
  fields.push_back({{"family", admin::FieldKind::string, {}, true}, [](const T& d) { return admin::FieldValue(d.family); }});
  fields.push_back({{"revision", admin::FieldKind::number}, [](const T& d) { return number_of(d.revision); }});
  fields.push_back({{"cpu_millis", admin::FieldKind::number}, [](const T& d) { return number_of(d.cpu_millis); }});
  fields.push_back({{"memory_mib", admin::FieldKind::number}, [](const T& d) { return number_of(d.memory_mib); }});
  fields.push_back({{"run_once", admin::FieldKind::boolean}, [](const T& d) { return admin::FieldValue(d.run_once); }});
  fields.push_back({{"registered_unix_ms", admin::FieldKind::time}, [](const T& d) { return time_of(d.registered_unix_ms); }});
  return {std::move(fields), [](const T& d) { return d.family + ":" + std::to_string(d.revision); }, [](const T& d) { return json::value(to_json(d)); },
          "family,revision"};
}

admin::ListSpec<model::Task> task_list() {
  using T = model::Task;
  std::vector<admin::ListSpec<T>::Field> fields;
  fields.push_back({{"family", admin::FieldKind::string, {}, true}, [](const T& t) { return admin::FieldValue(t.family); }});
  fields.push_back({{"revision", admin::FieldKind::number}, [](const T& t) { return number_of(t.revision); }});
  fields.push_back({{"desired", admin::FieldKind::enumeration, {"running", "stopped"}},
                    [](const T& t) { return admin::FieldValue(std::string(t.desired == model::DesiredState::stopped ? "stopped" : "running")); }});
  fields.push_back(
      {{"node", admin::FieldKind::string}, [](const T& t) { return t.node ? admin::FieldValue(dannan::identity::to_string(*t.node)) : admin::FieldValue(); }});
  fields.push_back({{"started_by", admin::FieldKind::string, {}, true}, [](const T& t) { return admin::FieldValue(t.started_by); }});
  fields.push_back({{"created_unix_ms", admin::FieldKind::time}, [](const T& t) { return time_of(t.created_unix_ms); }});
  return {std::move(fields), [](const T& t) { return model::to_string(t.id); }, [](const T& t) { return json::value(to_json(t)); }};
}

admin::ListSpec<model::NodeStatus> node_list() {
  using T = model::NodeStatus;
  std::vector<admin::ListSpec<T>::Field> fields;
  fields.push_back({{"node", admin::FieldKind::string, {}, true}, [](const T& n) { return admin::FieldValue(dannan::identity::to_string(n.node)); }});
  fields.push_back({{"louhi_version", admin::FieldKind::string}, [](const T& n) { return admin::FieldValue(n.louhi_version); }});
  fields.push_back({{"tasks", admin::FieldKind::number}, [](const T& n) { return number_of(n.tasks); }});
  fields.push_back({{"ready", admin::FieldKind::boolean}, [](const T& n) { return admin::FieldValue(n.ready); }});
  fields.push_back({{"observed_unix_ms", admin::FieldKind::time}, [](const T& n) { return time_of(n.observed_unix_ms); }});
  return {std::move(fields), [](const T& n) { return dannan::identity::to_string(n.node); }, [](const T& n) { return json::value(to_json(n)); }};
}

json::value event_json(const TaskEvent& e) {
  json::object out{{"event", e.event}, {"at", e.at_unix_ms}};
  if (e.node) out["node"] = dannan::identity::to_string(*e.node);
  if (!e.by.empty()) out["by"] = e.by;
  if (!e.reason.empty()) out["reason"] = e.reason;
  return out;
}

admin::ListSpec<TaskEvent> event_list() {
  using T = TaskEvent;
  std::vector<admin::ListSpec<T>::Field> fields;
  fields.push_back({{"at", admin::FieldKind::time}, [](const T& e) { return time_of(e.at_unix_ms); }});
  fields.push_back({{"event", admin::FieldKind::enumeration, {"task.run", "task.stop_requested", "task.started", "task.stopped", "task.parked"}},
                    [](const T& e) { return admin::FieldValue(e.event); }});
  fields.push_back(
      {{"node", admin::FieldKind::string}, [](const T& e) { return e.node ? admin::FieldValue(dannan::identity::to_string(*e.node)) : admin::FieldValue(); }});
  return {std::move(fields), [](const T& e) { return e.event + "/" + (e.node ? dannan::identity::to_string(*e.node) : std::string()); }, event_json, "at"};
}

admin::RouteOptions summary(std::string text) {
  admin::RouteOptions out;
  out.summary = std::move(text);
  return out;
}

const std::string& project_of(const admin::Call& call) { return call.exchange()->parameters().at("project"); }

}  // namespace

AdminTaskRoutes::AdminTaskRoutes(store::Store& store, Api& operations, dannan::status::ScopedLogger logger)
    : _store(store),
      _operations(operations),
      _logger(std::move(logger)),
      _definitions(definition_list()),
      _tasks(task_list()),
      _nodes(node_list()),
      _events(event_list()) {}

void AdminTaskRoutes::add(admin::Api& api) {
  const std::string in_some_project(projects_scope);
  const std::string project = std::string(kit_prefix) + "/projects/{project}";

  auto definitions = summary("Every revision of a project's task definitions");
  definitions.list = _definitions.schema();
  api.add(
      http::Verb::get, project + "/task-definitions", in_some_project,
      [this](Call call) {
        if (!listable(call)) return;
        list<model::TaskDefinition>(call, _definitions,
                                    [this, name = project_of(*call)] { return records("taskdef/" + name + "/", &model::decode_task_definition); });
      },
      std::move(definitions));

  // Its images are resolved at their registries before it is written.
  auto registering = summary("Register a task definition's next revision");
  registering.deadline = Api::resolve_deadline + std::chrono::seconds(15);
  api.add(
      http::Verb::post, project + "/task-definitions", in_some_project,
      [this](Call call) {
        if (admitted(call, Scope::register_definitions))
          operate_with_body(call,
                            any_of({"project", "family", "cpu_millis", "memory_mib", "ephemeral_storage_mib", "containers", "volumes", "run_once", "revision",
                                    "registered_unix_ms"}),
                            http::Status::created);
      },
      std::move(registering));

  api.add(
      http::Verb::get, project + "/task-definitions/{family}/{revision}", in_some_project,
      [this](Call call) {
        if (admitted(call, Scope::read)) operate(call, "GET", {}, http::Status::ok);
      },
      summary("One revision of a task definition"));

  auto tasks = summary("A project's tasks");
  tasks.list = _tasks.schema();
  api.add(
      http::Verb::get, project + "/tasks", in_some_project,
      [this](Call call) {
        if (!listable(call)) return;
        list<model::Task>(call, _tasks, [this, name = project_of(*call)] {
          std::vector<model::Task> out;
          for (auto& [key, task] : store::read_tasks(_store, name, [this](const std::string& k, const std::string& why) { skipped(k, why); }))
            out.push_back(std::move(task));
          return out;
        });
      },
      std::move(tasks));

  api.add(
      http::Verb::post, project + "/tasks", in_some_project,
      [this](Call call) {
        if (admitted(call, Scope::run)) operate_with_body(call, any_of({"family", "revision", "count", "client_token"}), http::Status::created);
      },
      summary("Run tasks"));

  api.add(
      http::Verb::get, project + "/tasks/{task}", in_some_project,
      [this](Call call) {
        if (admitted(call, Scope::read)) operate(call, "GET", {}, http::Status::ok);
      },
      summary("A task, and its status as each node reported it"));

  api.add(
      http::Verb::post, project + "/tasks/{task}/stop", in_some_project,
      [this](Call call) {
        if (admitted(call, Scope::run)) operate_with_body(call, any_of({"reason"}), http::Status::ok);
      },
      summary("Stop a task"));

  auto logs = summary("What one of a task's containers wrote");
  // Listing the containers, then reading one's log.
  logs.deadline = 2 * Api::logs_deadline + std::chrono::seconds(5);
  api.add(
      http::Verb::get, project + "/tasks/{task}/logs", in_some_project,
      [this](Call call) {
        if (admitted(call, Scope::read)) operate(call, "GET", {}, http::Status::ok);
      },
      std::move(logs));

  auto events_options = summary("What happened to a task, as its records tell: its run, its stop, and each node's last start and end of it");
  events_options.list = _events.schema();
  api.add(
      http::Verb::get, project + "/tasks/{task}/events", in_some_project,
      [this](Call call) {
        if (listable(call)) events(call);
      },
      std::move(events_options));

  auto nodes = summary("The cluster's nodes, as each last reported itself");
  nodes.list = _nodes.schema();
  api.add(
      http::Verb::get, std::string(kit_prefix) + "/nodes", "louhi:read",
      [this](Call call) { list<model::NodeStatus>(call, _nodes, [this] { return records("node/", &model::decode_node_status); }); }, std::move(nodes));

  api.add(
      http::Verb::get, std::string(kit_prefix) + "/nodes/{node}", "louhi:read", [this](Call call) { node(call); },
      summary("A node as it last reported itself, and the tasks placed on it in the projects the caller may read"));
}

void AdminTaskRoutes::node(const Call& call) const {
  const auto id = model::NodeId::parse(call->exchange()->parameters().at("node"));
  std::optional<store::Bytes> bytes;
  if (id) {
    model::NodeStatus probe;
    probe.node = *id;
    bytes = _store.get(model::key(probe));
  }
  if (!bytes) {
    call->refuse(admin::Code::not_found(), "the node does not exist");
    return;
  }
  json::object out;
  try {
    out = to_json(model::decode_node_status(*bytes));
  } catch (const model::DecodeError& bad) {
    _logger.warn("node " + dannan::identity::to_string(*id) + ": its status does not decode: " + bad.what());
    call->refuse(admin::Code::unavailable(), "the node's status could not be read");
    return;
  }
  const store::Skipped skip = [this](const std::string& key, const std::string& why) { skipped(key, why); };
  json::array placed;
  for (const auto& [key, task] : store::read_tasks(_store, "", skip)) {
    if (task.node != id || !call->has_scope(scope_text(Scope::read, task.project))) continue;
    const auto status = store::read_status_on_its_node(_store, task, skip);
    if (!status || status->state != model::TaskState::stopped) placed.push_back(to_json(task));
  }
  out["placed"] = std::move(placed);
  call->respond(http::Status::ok, out);
}

void AdminTaskRoutes::events(const Call& call) const {
  const auto id = model::TaskId::parse(call->exchange()->parameters().at("task"));
  std::optional<model::Task> task;
  try {
    if (id) task = store::read_task(_store, project_of(*call), *id);
  } catch (const model::DecodeError& bad) {
    _logger.warn("task " + model::to_string(*id) + " does not decode: " + bad.what());
    call->refuse(admin::Code::unavailable(), "the task could not be read");
    return;
  }
  if (!task) {
    call->refuse(admin::Code::not_found(), "the task does not exist");
    return;
  }
  list<TaskEvent>(call, _events, [this, task = std::move(*task)] { return events_of(task); });
}

std::vector<TaskEvent> AdminTaskRoutes::events_of(const model::Task& task) const {
  std::vector<TaskEvent> out{{"task.run", task.created_unix_ms, std::nullopt, task.started_by, ""}};
  model::TaskStop probe;
  probe.task = task.id;
  probe.project = task.project;
  const std::string stop_key = model::key(probe);
  if (const auto bytes = _store.get(stop_key)) {
    try {
      const auto stop = model::decode_task_stop(*bytes);
      out.push_back({"task.stop_requested", stop.requested_unix_ms, std::nullopt, stop.requested_by, stop.reason});
    } catch (const model::DecodeError& bad) {
      skipped(stop_key, bad.what());
    }
  }
  for (const auto& status : records(model::task_statuses_prefix(task.id), &model::decode_task_status)) {
    if (status.started_unix_ms != 0) out.push_back({"task.started", status.started_unix_ms, status.node, "", ""});
    const bool parked = status.state == model::TaskState::parked;
    if (!parked && status.state != model::TaskState::stopped) continue;
    // One that never started has no time of stopping but the report's.
    const uint64_t at = status.stopped_unix_ms != 0 ? status.stopped_unix_ms : status.observed_unix_ms;
    out.push_back({parked ? "task.parked" : "task.stopped", at, status.node, "", status.reason});
  }
  return out;
}

void AdminTaskRoutes::operate(const Call& call, std::string_view method, std::string body, http::Status success) {
  // The kit's path is decoded and the Api splits one that is not: a slash that
  // came escaped would reach another route. No name or id holds one.
  for (const auto& [name, value] : call->exchange()->parameters())
    if (value.find('/') != std::string::npos) {
      call->refuse(admin::Code::not_found(), "no such " + name);
      return;
    }
  Request request;
  request.method = std::string(method);
  request.path = "/v1" + call->exchange()->path().substr(kit_prefix.size());
  // A name given twice keeps its first.
  for (const auto& [name, value] : call->exchange()->query()) request.query.emplace(name, value);
  request.body = std::move(body);
  // The Api checks the route's scope again, against its own reading of the path.
  const Grant grant(call->principal().subject, call->principal().scopes, 0);
  _operations.handle(grant, request, [call, success](Response response) {
    if (response.status < 300) {
      call->respond(success, response.body);
      return;
    }
    const auto& error = response.body.as_object();
    call->refuse(admin_code(response.status, error.at("error").as_string().c_str()), error.at("message").as_string().c_str());
  });
}

void AdminTaskRoutes::operate_with_body(const Call& call, Fields fields, http::Status success) {
  call->read_json(std::move(fields), [this, call, success](std::optional<json::object> body) {
    if (body) operate(call, "POST", json::serialize(*body), success);
  });
}

bool AdminTaskRoutes::admitted(const Call& call, Scope scope) const { return call->demand_scope(scope_text(scope, project_of(*call))); }

bool AdminTaskRoutes::listable(const Call& call) const {
  if (!admitted(call, Scope::read)) return false;
  model::Project probe;
  probe.name = project_of(*call);
  if (model::is_name(probe.name) && _store.get(model::key(probe))) return true;
  call->refuse(admin::Code::not_found(), "the project does not exist");
  return false;
}

template <class T>
void AdminTaskRoutes::list(const Call& call, const admin::ListSpec<T>& spec, std::function<std::vector<T>()> items) const {
  std::string why;
  auto query = admin::list_query(spec.schema(), call->exchange()->query(), call->paging(), &why);
  if (!query) {
    call->refuse(admin::Code::invalid(), why);
    return;
  }
  const auto source = std::make_shared<admin::VectorSource<T>>(spec, std::move(items));
  admin::read_page(spec, *source, std::move(*query), call->executor(), [call, source](std::optional<json::object> page, const std::string&) {
    if (page)
      call->respond(http::Status::ok, *page);
    else
      call->refuse(admin::Code::unavailable(), "the list could not be read");
  });
}

template <class T>
std::vector<T> AdminTaskRoutes::records(const std::string& prefix, T (*decode)(std::span<const uint8_t>)) const {
  std::vector<T> out;
  for (const auto& [key, bytes] : _store.list(prefix)) {
    try {
      out.push_back(decode(bytes));
    } catch (const model::DecodeError& bad) {
      skipped(key, bad.what());
    }
  }
  return out;
}

void AdminTaskRoutes::skipped(const std::string& key, const std::string& why) const { _logger.warn("skipping record " + key + ": " + why); }

}  // namespace louhi::api
