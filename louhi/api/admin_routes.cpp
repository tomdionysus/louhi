//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/api/admin_routes.h"

#include <boost/json.hpp>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "louhi/api/admin_auth.h"
#include "louhi/api/admin_errors.h"
#include "louhi/api/json.h"
#include "louhi/api/routes.h"
#include "louhi/model/codec.h"
#include "louhi/model/keys.h"
#include "louhi/model/names.h"

namespace louhi::api {

namespace {

namespace admin = dannan::admin;
namespace http = dannan::http;
namespace json = boost::json;

using Fields = std::vector<admin::Call::Field>;

// Any kind: Louhi's own reading of the body checks each member's.
Fields any_of(std::initializer_list<const char*> names) {
  Fields out;
  for (const char* name : names) out.push_back({name, json::kind::null, false});
  return out;
}

admin::ListSpec<model::Project> project_list() {
  using Spec = admin::ListSpec<model::Project>;
  std::vector<Spec::Field> fields;
  fields.push_back({{"name", admin::FieldKind::string, {}, true}, [](const model::Project& p) { return admin::FieldValue(p.name); }});
  fields.push_back({{"description", admin::FieldKind::string, {}, true}, [](const model::Project& p) { return admin::FieldValue(p.description); }});
  fields.push_back(
      {{"created_unix_ms", admin::FieldKind::time}, [](const model::Project& p) { return admin::FieldValue(static_cast<int64_t>(p.created_unix_ms)); }});
  return Spec(std::move(fields), [](const model::Project& p) { return p.name; }, [](const model::Project& p) { return json::value(to_json(p)); });
}

std::string key_of(const std::string& project) {
  model::Project probe;
  probe.name = project;
  return model::key(probe);
}

std::string quota_key_of(const std::string& project) {
  model::Quota probe;
  probe.project = project;
  return model::key(probe);
}

// Whether the caller holds any scope in the project.
bool holds(const admin::Call& call, const std::string& project) {
  for (const Scope scope : {Scope::read, Scope::register_definitions, Scope::run})
    if (call.has_scope(scope_text(scope, project))) return true;
  return false;
}

admin::RouteOptions summary(std::string text) {
  admin::RouteOptions out;
  out.summary = std::move(text);
  return out;
}

}  // namespace

AdminRoutes::AdminRoutes(store::Store& store, const dannan::contract::WallClock& wall, const dannan::crypto::Hash& etags, store::Executor executor,
                         dannan::status::ScopedLogger logger, store::Deadline write_deadline)
    : _store(store),
      _wall(wall),
      _etags(etags),
      _executor(std::move(executor)),
      _logger(std::move(logger)),
      _write_deadline(write_deadline),
      _projects(project_list()) {}

void AdminRoutes::add(admin::Api& api) {
  const std::string in_some_project(projects_scope);
  const std::string administrator = scope_text(Scope::admin, "");
  const auto route = [&](http::Verb verb, const char* pattern, const std::string& scope, void (AdminRoutes::*handler)(const Call&),
                         admin::RouteOptions options) {
    api.add(verb, pattern, scope, [this, handler](Call call) { guarded(call, [&] { (this->*handler)(call); }); }, std::move(options));
  };
  auto listed = summary("The projects the caller holds a scope in");
  listed.list = _projects.schema();
  route(http::Verb::get, "/api/v1/projects", in_some_project, &AdminRoutes::list_projects, std::move(listed));
  route(http::Verb::post, "/api/v1/projects", administrator, &AdminRoutes::make_project, summary("Make a project"));
  route(http::Verb::get, "/api/v1/projects/{project}", in_some_project, &AdminRoutes::get_project, summary("A project"));
  route(http::Verb::put, "/api/v1/projects/{project}", administrator, &AdminRoutes::put_project, summary("Change a project"));
  route(http::Verb::get, "/api/v1/projects/{project}/quota", in_some_project, &AdminRoutes::get_quota, summary("What a project may use at once"));
  route(http::Verb::put, "/api/v1/projects/{project}/quota", administrator, &AdminRoutes::put_quota, summary("Set what a project may use at once"));
}

void AdminRoutes::make_project(const Call& call) {
  call->read_json(any_of({"name", "description"}), [this, call](std::optional<json::object> body) {
    if (!body) return;
    guarded(call, [&] {
      const auto* name = body->if_contains("name");
      if (!name || !name->is_string() || !model::is_name(std::string_view(name->as_string()))) throw Invalid("name is not a project's name");
      model::Project made;
      made.name = std::string(name->as_string());
      made.description = project_body(*body, made.name).description;
      made.created_unix_ms = _wall.unix_ms();
      made.validate();
      const std::string key = model::key(made);
      auto changing = change(call, key);
      if (!changing) return;
      if (_store.get(key)) {
        call->refuse(admin::Code::duplicate(), "the project exists");
        return;
      }
      write(call, std::move(changing), key, model::encode(made), http::Status::created, to_json(made));
    });
  });
}

void AdminRoutes::list_projects(const Call& call) {
  std::string why;
  auto query = admin::list_query(_projects.schema(), call->exchange()->query(), call->paging(), &why);
  if (!query) {
    call->refuse(admin::Code::invalid(), why);
    return;
  }
  // A source of its own for each call: what it holds is what the caller may see.
  const auto source = std::make_shared<admin::VectorSource<model::Project>>(_projects, [this, call] {
    std::vector<model::Project> out;
    for (const auto& [key, bytes] : _store.list("project/")) {
      try {
        auto project = model::decode_project(bytes);
        if (holds(*call, project.name)) out.push_back(std::move(project));
      } catch (const model::DecodeError& bad) {
        _logger.warn("skipping record " + key + ": " + bad.what());
      }
    }
    return out;
  });
  admin::read_page(_projects, *source, std::move(*query), call->executor(), [call, source](std::optional<json::object> page, const std::string&) {
    if (page)
      call->respond(http::Status::ok, *page);
    else
      call->refuse(admin::Code::unavailable(), "the projects could not be read");
  });
}

void AdminRoutes::get_project(const Call& call) {
  const auto name = readable(call);
  if (!name) return;
  const auto found = project(*name);
  if (!found) {
    call->refuse(admin::Code::not_found(), "the project does not exist");
    return;
  }
  show(call, http::Status::ok, to_json(*found));
}

void AdminRoutes::put_project(const Call& call) {
  call->read_json(any_of({"name", "description", "created_unix_ms"}), [this, call](std::optional<json::object> body) {
    if (!body) return;
    guarded(call, [&] {
      const auto name = readable(call);
      if (!name) return;
      const std::string description = project_body(*body, *name).description;
      auto changing = change(call, key_of(*name));
      if (!changing) return;
      auto changed = project(*name);
      if (!changed) {
        call->refuse(admin::Code::not_found(), "the project does not exist");
        return;
      }
      if (!call->if_match(etag(to_json(*changed)))) return;
      changed->description = description;
      changed->validate();
      write(call, std::move(changing), model::key(*changed), model::encode(*changed), http::Status::ok, to_json(*changed));
    });
  });
}

void AdminRoutes::get_quota(const Call& call) {
  const auto name = readable(call);
  if (!name) return;
  if (!project(*name)) {
    call->refuse(admin::Code::not_found(), "the project does not exist");
    return;
  }
  show(call, http::Status::ok, to_json(quota(*name)));
}

void AdminRoutes::put_quota(const Call& call) {
  const auto fields =
      any_of({"project", "max_tasks", "max_cpu_millis", "max_memory_mib", "max_addresses", "max_volumes", "max_load_balancers", "updated_unix_ms"});
  call->read_json(fields, [this, call](std::optional<json::object> body) {
    if (!body) return;
    guarded(call, [&] {
      const auto name = readable(call);
      if (!name) return;
      auto changed = quota_body(*body, *name);
      const std::string key = quota_key_of(*name);
      auto changing = change(call, key);
      if (!changing) return;
      if (!project(*name)) {
        call->refuse(admin::Code::not_found(), "the project does not exist");
        return;
      }
      if (!call->if_match(etag(to_json(quota(*name))))) return;
      changed.updated_unix_ms = _wall.unix_ms();
      write(call, std::move(changing), key, model::encode(changed), http::Status::ok, to_json(changed));
    });
  });
}

void AdminRoutes::guarded(const Call& call, const std::function<void()>& work) {
  try {
    work();
  } catch (const Invalid& error) {
    call->refuse(admin::Code::invalid(), error.what());
  } catch (const std::exception& error) {
    _logger.error("answering " + call->exchange()->path() + ": " + error.what());
    call->refuse(admin::Code::internal(), "the request failed inside Louhi");
  }
}

std::optional<std::string> AdminRoutes::readable(const Call& call) const {
  const std::string& name = call->exchange()->parameters().at("project");
  if (!call->demand_scope(scope_text(Scope::read, name))) return std::nullopt;
  if (model::is_name(name)) return name;
  call->refuse(admin::Code::not_found(), "the project does not exist");
  return std::nullopt;
}

AdminRoutes::Changing AdminRoutes::change(const Call& call, const std::string& key) {
  {
    dannan::contract::Lock lock(_mutex);
    if (_changing.insert(key).second)
      return Changing(this, [this, key](void*) {
        dannan::contract::Lock held(_mutex);
        _changing.erase(key);
      });
  }
  call->refuse(admin::Code::busy(), "another change to this is being written; read it and try again");
  return nullptr;
}

void AdminRoutes::write(const Call& call, Changing changing, const std::string& key, store::Bytes value, http::Status status, json::object shown) {
  _store.put(key, std::move(value), _write_deadline, _executor,
             [this, call, changing = std::move(changing), key, status, shown = std::move(shown)](runtime::Result<store::Done> written) mutable {
               // Before the answer, so that a caller who acts on it is not refused as busy.
               changing.reset();
               if (written.ok()) return show(call, status, shown);
               const auto& error = written.error();
               _logger.warn("writing " + key + ": " + error.message);
               switch (error.kind) {
                 case runtime::Error::Kind::timed_out:
                   call->refuse(admin_code(503, "not_confirmed"), "not confirmed in time, read before writing again: " + error.message);
                   return;
                 case runtime::Error::Kind::conflicted:
                   call->refuse(admin_code(409, "conflicted"), "it was changed in two places at once and must be settled first: " + error.message);
                   return;
                 default:
                   call->refuse(admin_code(503, "not_written"), "the store did not take the write: " + error.message);
               }
             });
}

void AdminRoutes::show(const Call& call, http::Status status, const json::object& shown) const {
  http::Headers headers;
  headers.set(boost::beast::http::field::etag, etag(shown));
  call->respond(status, shown, std::move(headers));
}

std::string AdminRoutes::etag(const json::object& shown) const {
  const std::string text = json::serialize(shown);
  return admin::etag_of(_etags, std::span(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
}

std::optional<model::Project> AdminRoutes::project(const std::string& name) const {
  const auto bytes = _store.get(key_of(name));
  if (!bytes) return std::nullopt;
  return model::decode_project(*bytes);
}

model::Quota AdminRoutes::quota(const std::string& name) const {
  if (const auto bytes = _store.get(quota_key_of(name))) return model::decode_quota(*bytes);
  model::Quota none;
  none.project = name;
  return none;
}

}  // namespace louhi::api
