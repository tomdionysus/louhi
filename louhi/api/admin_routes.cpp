//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/api/admin_routes.h"

#include <algorithm>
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

json::object project_shown(const store::Bytes& bytes) { return to_json(model::decode_project(bytes)); }

json::object quota_shown(const store::Bytes& bytes) { return to_json(model::decode_quota(bytes)); }

// Takes `settles` out of a change's body, which the record's own reading would
// refuse as unknown.
std::optional<std::string> take_settles(json::object& body) {
  const auto* named = body.if_contains("settles");
  if (!named) return std::nullopt;
  if (!named->is_string()) throw Invalid("settles is not a token");
  std::string out(named->as_string());
  body.erase("settles");
  return out;
}

admin::RouteOptions summary(std::string text) {
  admin::RouteOptions out;
  out.summary = std::move(text);
  return out;
}

}  // namespace

admin::ListSpec<model::Project> AdminRoutes::project_list() {
  using Spec = admin::ListSpec<model::Project>;
  std::vector<Spec::Field> fields;
  fields.push_back({{"name", admin::FieldKind::string, {}, true}, [](const model::Project& p) { return admin::FieldValue(p.name); }});
  fields.push_back({{"description", admin::FieldKind::string, {}, true}, [](const model::Project& p) { return admin::FieldValue(p.description); }});
  fields.push_back(
      {{"created_unix_ms", admin::FieldKind::time}, [](const model::Project& p) { return admin::FieldValue(static_cast<int64_t>(p.created_unix_ms)); }});
  return Spec(std::move(fields), [](const model::Project& p) { return p.name; }, [](const model::Project& p) { return json::value(to_json(p)); });
}

admin::ListSpec<AdminRoutes::Unsettled> AdminRoutes::unsettled_list() {
  using Spec = admin::ListSpec<Unsettled>;
  std::vector<Spec::Field> fields;
  fields.push_back({{"key", admin::FieldKind::string, {}, true}, [](const Unsettled& u) { return admin::FieldValue(u.key); }});
  fields.push_back({{"kind", admin::FieldKind::string, {}, true}, [](const Unsettled& u) { return admin::FieldValue(u.kind); }});
  return Spec(
      std::move(fields), [](const Unsettled& u) { return u.key; },
      [](const Unsettled& u) { return json::value(json::object{{"key", u.key}, {"kind", u.kind}, {"versions", u.versions}, {"token", u.token}}); });
}

AdminRoutes::AdminRoutes(store::Store& store, const dannan::contract::WallClock& wall, const dannan::crypto::Hash& etags, store::Executor executor,
                         dannan::status::ScopedLogger logger, store::Deadline write_deadline)
    : _store(store),
      _wall(wall),
      _etags(etags),
      _executor(std::move(executor)),
      _logger(std::move(logger)),
      _write_deadline(write_deadline),
      _projects(project_list()),
      _unsettled(unsettled_list()) {}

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
  auto unsettled = summary("The records changed in two places at once and not settled yet");
  unsettled.list = _unsettled.schema();
  route(http::Verb::get, "/api/v1/unsettled", administrator, &AdminRoutes::list_unsettled, std::move(unsettled));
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
      const auto versions = _store.versions(key);
      if (!versions.empty() || _store.get(key)) {
        call->refuse(admin::Code::duplicate(), "the project exists");
        return;
      }
      write(call, std::move(changing), key, versions, model::encode(made), http::Status::created, to_json(made), project_shown);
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
  if (!found.record) {
    call->refuse(admin::Code::not_found(), "the project does not exist");
    return;
  }
  show(call, http::Status::ok, with_conflict(to_json(*found.record), found.versions, project_shown));
}

void AdminRoutes::put_project(const Call& call) {
  call->read_json(any_of({"name", "description", "created_unix_ms", "settles"}), [this, call](std::optional<json::object> body) {
    if (!body) return;
    guarded(call, [&] {
      const auto name = readable(call);
      if (!name) return;
      const auto settles = take_settles(*body);
      const std::string description = project_body(*body, *name).description;
      auto changing = change(call, key_of(*name));
      if (!changing) return;
      const auto found = project(*name);
      if (!found.record) {
        call->refuse(admin::Code::not_found(), "the project does not exist");
        return;
      }
      if (!settling(call, found.versions, settles, project_shown)) return;
      auto changed = *found.record;
      if (!call->if_match(etag(with_conflict(to_json(changed), found.versions, project_shown)))) return;
      changed.description = description;
      changed.validate();
      write(call, std::move(changing), model::key(changed), found.versions, model::encode(changed), http::Status::ok, to_json(changed), project_shown);
    });
  });
}

void AdminRoutes::get_quota(const Call& call) {
  const auto name = readable(call);
  if (!name) return;
  if (!project(*name).record) {
    call->refuse(admin::Code::not_found(), "the project does not exist");
    return;
  }
  const auto found = quota(*name);
  show(call, http::Status::ok, with_conflict(to_json(*found.record), found.versions, quota_shown));
}

void AdminRoutes::put_quota(const Call& call) {
  const auto fields =
      any_of({"project", "max_tasks", "max_cpu_millis", "max_memory_mib", "max_addresses", "max_volumes", "max_load_balancers", "updated_unix_ms", "settles"});
  call->read_json(fields, [this, call](std::optional<json::object> body) {
    if (!body) return;
    guarded(call, [&] {
      const auto name = readable(call);
      if (!name) return;
      const auto settles = take_settles(*body);
      auto changed = quota_body(*body, *name);
      const std::string key = quota_key_of(*name);
      auto changing = change(call, key);
      if (!changing) return;
      if (!project(*name).record) {
        call->refuse(admin::Code::not_found(), "the project does not exist");
        return;
      }
      const auto found = quota(*name);
      if (!settling(call, found.versions, settles, quota_shown)) return;
      if (!call->if_match(etag(with_conflict(to_json(*found.record), found.versions, quota_shown)))) return;
      changed.updated_unix_ms = _wall.unix_ms();
      write(call, std::move(changing), key, found.versions, model::encode(changed), http::Status::ok, to_json(changed), quota_shown);
    });
  });
}

void AdminRoutes::list_unsettled(const Call& call) {
  std::string why;
  auto query = admin::list_query(_unsettled.schema(), call->exchange()->query(), call->paging(), &why);
  if (!query) {
    call->refuse(admin::Code::invalid(), why);
    return;
  }
  const auto source = std::make_shared<admin::VectorSource<Unsettled>>(_unsettled, [this] {
    std::vector<Unsettled> out;
    for (const auto& key : _store.unsettled("")) {
      const auto versions = _store.versions(key);
      if (versions.empty()) continue;  // Settled since it was listed.
      out.push_back({key, key.substr(0, key.find('/')), versions.size(), token(versions)});
    }
    return out;
  });
  admin::read_page(_unsettled, *source, std::move(*query), call->executor(), [call, source](std::optional<json::object> page, const std::string&) {
    if (page)
      call->respond(http::Status::ok, *page);
    else
      call->refuse(admin::Code::unavailable(), "what is unsettled could not be read");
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

bool AdminRoutes::settling(const Call& call, const std::vector<store::Version>& versions, const std::optional<std::string>& settles, Shower shower) const {
  if (versions.empty()) {
    if (!settles) return true;
    call->refuse(admin::Code::changed(), "it holds one version now, so there is nothing to settle; read it again");
    return false;
  }
  if (settles && *settles == token(versions)) return true;
  refuse_conflicted(call, versions, shower);
  return false;
}

void AdminRoutes::write(const Call& call, Changing changing, const std::string& key, const std::vector<store::Version>& versions, store::Bytes value,
                        http::Status status, json::object shown, Shower shower) {
  auto done = [this, call, changing = std::move(changing), key, status, shown = std::move(shown), shower](runtime::Result<store::Done> written) mutable {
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
        // As this node's copy has them; it may have none to show yet.
        refuse_conflicted(call, _store.versions(key), shower);
        return;
      default:
        call->refuse(admin_code(503, "not_written"), "the store did not take the write: " + error.message);
    }
  };
  if (versions.empty()) {
    _store.put(key, std::move(value), _write_deadline, _executor, std::move(done));
    return;
  }
  std::vector<store::Token> tokens;
  for (const auto& version : versions) tokens.push_back(version.token);
  _store.settle(key, std::move(tokens), std::move(value), _write_deadline, _executor, std::move(done));
}

void AdminRoutes::refuse_conflicted(const Call& call, const std::vector<store::Version>& versions, Shower shower) const {
  json::object evidence;
  if (!versions.empty()) evidence["conflict"] = conflict(versions, shower);
  call->refuse(admin_code(409, "conflicted"), "it was changed in two places at once; settle it by naming the versions you have seen", {}, std::move(evidence));
}

std::string AdminRoutes::token(const std::vector<store::Version>& versions) const {
  std::vector<store::Token> tokens;
  for (const auto& version : versions) tokens.push_back(version.token);
  std::sort(tokens.begin(), tokens.end());
  std::vector<uint8_t> all;
  for (const auto& one : tokens) all.insert(all.end(), one.begin(), one.end());
  const std::string quoted = admin::etag_of(_etags, all);
  return quoted.substr(1, quoted.size() - 2);
}

json::object AdminRoutes::with_conflict(json::object shown, const std::vector<store::Version>& versions, Shower shower) const {
  if (!versions.empty()) shown["conflict"] = conflict(versions, shower);
  return shown;
}

json::object AdminRoutes::conflict(const std::vector<store::Version>& versions, Shower shower) const {
  json::array out;
  for (const auto& version : versions) {
    json::object one{{"value", nullptr}};
    try {
      if (version.value) one["value"] = shower(*version.value);
    } catch (const model::DecodeError& bad) {
      one["unreadable"] = bad.what();
    }
    out.push_back(std::move(one));
  }
  return json::object{{"token", token(versions)}, {"versions", std::move(out)}};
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

template <typename Record>
AdminRoutes::Held<Record> AdminRoutes::held(const std::string& key, Record (*decode)(std::span<const uint8_t>)) const {
  Held<Record> out;
  out.versions = _store.versions(key);
  for (const auto& version : out.versions) {
    if (!version.value) continue;
    try {
      out.record = decode(*version.value);
      return out;
    } catch (const model::DecodeError& bad) {
      _logger.warn("passing over a version of " + key + ": " + bad.what());
    }
  }
  if (out.versions.empty())
    if (const auto bytes = _store.get(key)) out.record = decode(*bytes);
  return out;
}

AdminRoutes::Held<model::Project> AdminRoutes::project(const std::string& name) const { return held(key_of(name), &model::decode_project); }

AdminRoutes::Held<model::Quota> AdminRoutes::quota(const std::string& name) const {
  auto out = held(quota_key_of(name), &model::decode_quota);
  if (!out.record) {
    out.record.emplace();
    out.record->project = name;
  }
  return out;
}

}  // namespace louhi::api
