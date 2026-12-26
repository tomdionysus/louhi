//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// Projects and quotas under /api/v1 (api/admin_routes.h), over HTTP, as the
// admin contract has them (Tir Admin's docs/admin-api.md): a project is made by
// POST and changed by PUT with the ETag it was read with; without one a change
// is 428, with a stale one 412, and nothing is changed; errors are nested under
// one table; a list is {"items","next"}, sorted and filtered by the service,
// and shows a caller only the projects they hold a scope in; what a caller may
// not see is refused before anything is said of it, whether or not it exists.
// A project with no quota reads as one that allows nothing, which is what it
// is, so its first quota is a change like any other. /v1 answers beside it as
// it did.
//
// A record changed in two places at once (TODO/2026-12-24-settling-records.md)
// reads as one value with a `conflict` member: every version, and a token naming
// that exact set. It is changed only by a PUT that names the token as `settles`;
// any other is 409 with the same list, and nothing is dropped unseen.

#include <gtest/gtest.h>

#include <boost/json.hpp>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "dannan/crypto/openssl/standard.h"
#include "louhi/api/admin_routes.h"
#include "louhi/api/api.h"
#include "louhi/model/codec.h"
#include "louhi/model/records.h"
#include "louhi/store/memory_store.h"
#include "louhi/test/fixtures/admin_server.h"
#include "louhi/test/fixtures/fake_driver.h"
#include "louhi/test/fixtures/records.h"

using namespace louhi;
namespace json = boost::json;
using test::Reply;

namespace {

// A store whose writes can be held in flight, as Dagda's are while a majority
// is asked: until one is let go, get() answers what was there before it.
class HeldStore final : public store::Store {
 public:
  void hold() {
    std::lock_guard lock(_mutex);
    _holding = true;
  }
  void wait_for_a_write() {
    std::unique_lock lock(_mutex);
    _arrived.wait(lock, [this] { return !_held.empty(); });
  }
  void release() {
    std::vector<Put> held;
    {
      std::lock_guard lock(_mutex);
      _holding = false;
      held.swap(_held);
    }
    for (auto& put : held) _under.put(put.key, std::move(put.value), put.deadline, put.executor, std::move(put.done));
  }

  // As MemoryStore's.
  void conflict(const std::string& key, std::vector<std::optional<store::Bytes>> values) { _under.conflict(key, std::move(values)); }

  bool ready() const override { return _under.ready(); }
  std::optional<store::Bytes> get(const std::string& key) const override { return _under.get(key); }
  std::vector<std::pair<std::string, store::Bytes>> list(const std::string& prefix) const override { return _under.list(prefix); }
  void put(const std::string& key, store::Bytes value, store::Deadline deadline, store::Executor executor, store::Completion<store::Done> done) override {
    {
      std::lock_guard lock(_mutex);
      if (_holding) {
        _held.push_back({key, std::move(value), deadline, std::move(executor), std::move(done)});
        _arrived.notify_all();
        return;
      }
    }
    _under.put(key, std::move(value), deadline, std::move(executor), std::move(done));
  }
  void erase(const std::string& key, store::Deadline deadline, store::Executor executor, store::Completion<store::Done> done) override {
    _under.erase(key, deadline, std::move(executor), std::move(done));
  }
  std::vector<store::Version> versions(const std::string& key) const override { return _under.versions(key); }
  std::vector<std::string> unsettled(const std::string& prefix) const override { return _under.unsettled(prefix); }
  void settle(const std::string& key, std::vector<store::Token> tokens, std::optional<store::Bytes> value, store::Deadline deadline, store::Executor executor,
              store::Completion<store::Done> done) override {
    _under.settle(key, std::move(tokens), std::move(value), deadline, std::move(executor), std::move(done));
  }
  uint64_t watch(const std::string& prefix, store::Executor executor, std::function<void()> changed) override {
    return _under.watch(prefix, std::move(executor), std::move(changed));
  }
  void unwatch(uint64_t id) override { _under.unwatch(id); }

 private:
  struct Put {
    std::string key;
    store::Bytes value;
    store::Deadline deadline;
    store::Executor executor;
    store::Completion<store::Done> done;
  };
  store::MemoryStore _under;
  std::mutex _mutex;
  std::condition_variable _arrived;
  bool _holding = false;
  std::vector<Put> _held;
};

struct AdminProjects : test::AdminServer {
  HeldStore store;
  const dannan::crypto::openssl::StandardSuite crypto;
  test::FakeDriver images;
  api::Api v1{store, wall, test::node_id(1), images, io.get_executor(), logger};
  api::AdminRoutes routes{store, wall, crypto.suite().hash, io.get_executor(), logger};

  AdminProjects() {
    routes.add(admin);
    start(v1);
  }
  ~AdminProjects() override { stop(); }

  void make(const std::string& name, const std::string& description = "") {
    const auto made = send("POST", "/api/v1/projects", "admin", json::serialize(json::object{{"name", name}, {"description", description}}));
    ASSERT_EQ(made.status, 201u) << name;
  }

  static store::Bytes project_of(const std::string& name, const std::string& description) {
    model::Project out;
    out.name = name;
    out.description = description;
    out.created_unix_ms = 1000;
    return model::encode(out);
  }
  static store::Bytes quota_of(const std::string& project, uint32_t max_tasks) {
    model::Quota out;
    out.project = project;
    out.max_tasks = max_tasks;
    out.updated_unix_ms = 1000;
    return model::encode(out);
  }
};

// The `conflict` a refusal carries in its evidence; null when it has none.
json::value refused_conflict(const Reply& reply) {
  const json::value error = reply.at("error");
  const auto* object = error.if_object();
  const auto* evidence = object ? object->if_contains("evidence") : nullptr;
  const auto* members = evidence ? evidence->if_object() : nullptr;
  const auto* conflict = members ? members->if_contains("conflict") : nullptr;
  return conflict ? *conflict : json::value();
}

// `field` of each version, in the order answered; empty when there is no conflict.
std::vector<json::value> each(const json::value& conflict, const std::string& field) {
  std::vector<json::value> out;
  const auto* object = conflict.if_object();
  const auto* versions = object ? object->if_contains("versions") : nullptr;
  if (!versions || !versions->is_array()) return out;
  for (const auto& version : versions->as_array()) {
    const auto* value = version.if_object() ? version.as_object().if_contains("value") : nullptr;
    out.push_back(value && value->is_object() && value->as_object().contains(field) ? value->at(field) : json::value());
  }
  return out;
}

std::string token_of(const json::value& conflict) {
  const auto* object = conflict.if_object();
  const auto* token = object ? object->if_contains("token") : nullptr;
  return token && token->is_string() ? std::string(token->as_string()) : std::string();
}

}  // namespace

TEST_F(AdminProjects, AProjectIsMadeByPostAndReadBackWithTheSameETag) {
  const auto made = send("POST", "/api/v1/projects", "admin", R"({"name":"web","description":"the site"})");
  ASSERT_EQ(made.status, 201u);
  EXPECT_EQ(made.at("name"), "web");
  EXPECT_EQ(made.at("description"), "the site");
  const auto read = send("GET", "/api/v1/projects/web", "admin");
  ASSERT_EQ(read.status, 200u);
  EXPECT_EQ(read.body, made.body);
  EXPECT_EQ(read.header("ETag"), made.header("ETag"));
  EXPECT_EQ(read.header("ETag").substr(0, 1), "\"") << "strong, and there";
  EXPECT_EQ(read.header("Cache-Control"), "no-store");
}

TEST_F(AdminProjects, ANameTakenIsDuplicateAndTheFirstIsKept) {
  make("web", "first");
  const auto again = send("POST", "/api/v1/projects", "admin", R"({"name":"web","description":"second"})");
  EXPECT_EQ(again.status, 409u);
  EXPECT_EQ(again.code(), "duplicate");
  EXPECT_EQ(send("GET", "/api/v1/projects/web", "admin").at("description"), "first");
}

TEST_F(AdminProjects, ABodyThatIsNotUnderstoodIsInvalidAndMakesNothing) {
  for (const char* body : {R"({"name":"web","colour":"red"})", R"({"name":"Not A Name"})", R"({"description":"no name"})", R"({"name":7})", "[]", "{"}) {
    const auto reply = send("POST", "/api/v1/projects", "admin", body);
    EXPECT_EQ(reply.status, 400u) << body;
    EXPECT_EQ(reply.code(), "invalid") << body;
  }
  EXPECT_EQ(send("GET", "/api/v1/projects", "admin").names(), "");
}

TEST_F(AdminProjects, AChangeNeedsTheETagItWasReadWith) {
  make("web", "one");
  const auto tag = send("GET", "/api/v1/projects/web", "admin").header("ETag");
  ASSERT_FALSE(tag.empty());

  const auto without = send("PUT", "/api/v1/projects/web", "admin", R"({"description":"two"})");
  EXPECT_EQ(without.status, 428u);
  EXPECT_EQ(without.code(), "if_match_required");
  EXPECT_EQ(send("GET", "/api/v1/projects/web", "admin").at("description"), "one");

  const auto changed = send("PUT", "/api/v1/projects/web", "admin", R"({"description":"two"})", tag);
  ASSERT_EQ(changed.status, 200u);
  EXPECT_EQ(changed.at("description"), "two");
  EXPECT_NE(changed.header("ETag"), tag);
  EXPECT_EQ(changed.header("ETag"), send("GET", "/api/v1/projects/web", "admin").header("ETag"));

  const auto stale = send("PUT", "/api/v1/projects/web", "admin", R"({"description":"three"})", tag);
  EXPECT_EQ(stale.status, 412u);
  EXPECT_EQ(stale.code(), "changed");
  EXPECT_EQ(send("GET", "/api/v1/projects/web", "admin").at("description"), "two");
}

TEST_F(AdminProjects, OfTwoChangesAtOnceTheSecondIsRefusedAndTheFirstIsKept) {
  make("web", "one");
  const auto tag = send("GET", "/api/v1/projects/web", "admin").header("ETag");
  ASSERT_FALSE(tag.empty()) << "or the first change below never reaches the store";
  store.hold();
  Reply first;
  std::thread changing([&] { first = send("PUT", "/api/v1/projects/web", "admin", R"({"description":"two"})", tag); });
  store.wait_for_a_write();
  const auto second = send("PUT", "/api/v1/projects/web", "admin", R"({"description":"three"})", tag);
  store.release();
  changing.join();
  EXPECT_EQ(second.status, 503u) << "both name the version neither has replaced yet";
  EXPECT_EQ(second.code(), "busy");
  EXPECT_EQ(first.status, 200u);
  const auto now = send("GET", "/api/v1/projects/web", "admin");
  EXPECT_EQ(now.at("description"), "two");
  EXPECT_EQ(send("PUT", "/api/v1/projects/web", "admin", R"({"description":"four"})", now.header("ETag")).status, 200u) << "and it is let go";
}

TEST_F(AdminProjects, AChangeKeepsWhenTheProjectWasMade) {
  make("web");
  const auto read = send("GET", "/api/v1/projects/web", "admin");
  wall.advance(std::chrono::hours(1));
  const auto changed = send("PUT", "/api/v1/projects/web", "admin", R"({"description":"later"})", read.header("ETag"));
  ASSERT_EQ(changed.status, 200u);
  EXPECT_EQ(changed.at("created_unix_ms"), read.at("created_unix_ms"));
}

TEST_F(AdminProjects, PutMakesNoProject) {
  const auto reply = send("PUT", "/api/v1/projects/web", "admin", R"({"description":"new"})", "\"0123\"");
  EXPECT_EQ(reply.status, 404u);
  EXPECT_EQ(reply.code(), "not_found");
  EXPECT_EQ(send("GET", "/api/v1/projects/web", "admin").status, 404u);
}

TEST_F(AdminProjects, AListIsReadInPagesSortedAndFilteredByTheService) {
  make("alpha", "red");
  make("beta", "blue");
  make("gamma", "red");
  const auto first = send("GET", "/api/v1/projects?limit=2", "admin");
  ASSERT_EQ(first.status, 200u);
  EXPECT_EQ(first.names(), "alpha,beta");
  ASSERT_TRUE(first.at("next").is_string());
  const auto rest = send("GET", "/api/v1/projects?limit=2&cursor=" + std::string(first.at("next").as_string()), "admin");
  EXPECT_EQ(rest.names(), "gamma");
  EXPECT_TRUE(rest.body.is_object() && rest.body.as_object().contains("next") && rest.at("next").is_null());
  EXPECT_EQ(send("GET", "/api/v1/projects?sort=-name", "admin").names(), "gamma,beta,alpha");
  EXPECT_EQ(send("GET", "/api/v1/projects?filter%5Bdescription%5D=red", "admin").names(), "alpha,gamma");
  EXPECT_EQ(send("GET", "/api/v1/projects?q=BET", "admin").names(), "beta");
  EXPECT_EQ(send("GET", "/api/v1/projects?sort=colour", "admin").code(), "invalid");
}

TEST_F(AdminProjects, AListShowsOnlyTheProjectsTheCallerHoldsAScopeIn) {
  make("api");
  make("web");
  EXPECT_EQ(send("GET", "/api/v1/projects", "admin").names(), "api,web");
  EXPECT_EQ(send("GET", "/api/v1/projects", "reader").names(), "web");
  EXPECT_EQ(send("GET", "/api/v1/projects", "runner").names(), "web");
}

TEST_F(AdminProjects, WhatACallerMayNotSeeIsForbiddenWhetherOrNotItExists) {
  make("api");
  make("web");
  EXPECT_EQ(send("GET", "/api/v1/projects/web", "reader").status, 200u);
  for (const char* path : {"/api/v1/projects/api", "/api/v1/projects/none", "/api/v1/projects/api/quota", "/api/v1/projects/none/quota"}) {
    const auto reply = send("GET", path, "reader");
    EXPECT_EQ(reply.status, 403u) << path;
    EXPECT_EQ(reply.code(), "forbidden") << path;
  }
  EXPECT_EQ(send("GET", "/api/v1/projects/web", "nodes").status, 403u) << "louhi:read shows no project";
  EXPECT_EQ(send("GET", "/api/v1/projects", "nodes").status, 403u);
}

TEST_F(AdminProjects, OnlyAnAdministratorChangesAProjectOrItsQuota) {
  make("web", "kept");
  const auto tag = send("GET", "/api/v1/projects/web", "reader").header("ETag");
  EXPECT_EQ(send("POST", "/api/v1/projects", "reader", R"({"name":"mine"})").code(), "forbidden");
  EXPECT_EQ(send("PUT", "/api/v1/projects/web", "reader", R"({"description":"x"})", tag).code(), "forbidden");
  const auto quota = send("GET", "/api/v1/projects/web/quota", "reader").header("ETag");
  EXPECT_EQ(send("PUT", "/api/v1/projects/web/quota", "reader", R"({"max_tasks":9})", quota).code(), "forbidden");
  EXPECT_EQ(send("GET", "/api/v1/projects/web", "admin").at("description"), "kept");
}

TEST_F(AdminProjects, AProjectWithNoQuotaReadsAsAllowingNothingAndItsFirstQuotaIsAChange) {
  make("web");
  const auto unset = send("GET", "/api/v1/projects/web/quota", "admin");
  ASSERT_EQ(unset.status, 200u);
  EXPECT_EQ(unset.at("project"), "web");
  EXPECT_EQ(unset.at("max_tasks"), 0);
  EXPECT_EQ(send("PUT", "/api/v1/projects/web/quota", "admin", R"({"max_tasks":3})").code(), "if_match_required");

  const auto set = send("PUT", "/api/v1/projects/web/quota", "admin", R"({"max_tasks":3})", unset.header("ETag"));
  ASSERT_EQ(set.status, 200u);
  EXPECT_EQ(set.at("max_tasks"), 3);
  EXPECT_NE(set.header("ETag"), unset.header("ETag"));
  EXPECT_EQ(send("PUT", "/api/v1/projects/web/quota", "admin", R"({"max_tasks":4})", unset.header("ETag")).code(), "changed");
  EXPECT_EQ(send("GET", "/api/v1/projects/web/quota", "admin").at("max_tasks"), 3);
  EXPECT_EQ(send("GET", "/api/v1/projects/none/quota", "admin").code(), "not_found");
}

TEST_F(AdminProjects, AProjectChangedInTwoPlacesShowsBothAndIsChangedOnlyByNamingThem) {
  make("web", "one");
  EXPECT_FALSE(send("GET", "/api/v1/projects/web", "admin").body.as_object().contains("conflict")) << "one version is no conflict";
  store.conflict("project/web", {project_of("web", "left"), project_of("web", "right")});
  const auto read = send("GET", "/api/v1/projects/web", "reader");
  ASSERT_EQ(read.status, 200u);
  EXPECT_EQ(read.at("description"), "left");
  EXPECT_EQ(each(read.at("conflict"), "description"), (std::vector<json::value>{"left", "right"}));
  const std::string token = token_of(read.at("conflict"));
  ASSERT_FALSE(token.empty());

  const auto plain = send("PUT", "/api/v1/projects/web", "admin", R"({"description":"mine"})", read.header("ETag"));
  EXPECT_EQ(plain.status, 409u);
  EXPECT_EQ(plain.code(), "louhi.conflicted");
  EXPECT_EQ(refused_conflict(plain), read.at("conflict")) << "what to show, without another read";
  EXPECT_EQ(store.versions("project/web").size(), 2u) << "and nothing was written";

  const auto body = json::serialize(json::object{{"description", "both"}, {"settles", token}});
  EXPECT_EQ(send("PUT", "/api/v1/projects/web", "admin", body).code(), "if_match_required");
  const auto settled = send("PUT", "/api/v1/projects/web", "admin", body, read.header("ETag"));
  ASSERT_EQ(settled.status, 200u);
  EXPECT_EQ(settled.at("description"), "both");
  EXPECT_FALSE(settled.body.as_object().contains("conflict"));
  EXPECT_TRUE(store.versions("project/web").empty());
  const auto now = send("GET", "/api/v1/projects/web", "admin");
  EXPECT_EQ(now.body, settled.body);
  EXPECT_EQ(now.header("ETag"), settled.header("ETag"));
}

TEST_F(AdminProjects, ATokenGoneStaleIsRefusedWithTheNewVersions) {
  store.conflict("project/web", {project_of("web", "left"), project_of("web", "right")});
  const auto read = send("GET", "/api/v1/projects/web", "admin");
  const std::string token = token_of(read.at("conflict"));
  ASSERT_FALSE(token.empty());
  store.conflict("project/web", {project_of("web", "left"), project_of("web", "right"), project_of("web", "third")});
  const auto body = json::serialize(json::object{{"description", "both"}, {"settles", token}});
  const auto stale = send("PUT", "/api/v1/projects/web", "admin", body, read.header("ETag"));
  EXPECT_EQ(stale.status, 409u);
  EXPECT_EQ(stale.code(), "louhi.conflicted");
  EXPECT_EQ(each(refused_conflict(stale), "description"), (std::vector<json::value>{"left", "right", "third"}));
  EXPECT_NE(token_of(refused_conflict(stale)), token);
  EXPECT_EQ(store.versions("project/web").size(), 3u);

  const auto again = json::serialize(json::object{{"description", "all"}, {"settles", token_of(refused_conflict(stale))}});
  ASSERT_EQ(send("PUT", "/api/v1/projects/web", "admin", again, send("GET", "/api/v1/projects/web", "admin").header("ETag")).status, 200u);
  // Settled by now: a token names versions that are not there to settle.
  const auto late = send("PUT", "/api/v1/projects/web", "admin", again, send("GET", "/api/v1/projects/web", "admin").header("ETag"));
  EXPECT_EQ(late.status, 412u);
  EXPECT_EQ(late.code(), "changed");
  EXPECT_EQ(send("GET", "/api/v1/projects/web", "admin").at("description"), "all");
}

TEST_F(AdminProjects, AQuotaSetInTwoPlacesIsSettledTheSameWay) {
  make("web");
  store.conflict("quota/web", {quota_of("web", 3), quota_of("web", 5)});
  const auto read = send("GET", "/api/v1/projects/web/quota", "admin");
  ASSERT_EQ(read.status, 200u);
  EXPECT_EQ(read.at("max_tasks"), 3);
  EXPECT_EQ(each(read.at("conflict"), "max_tasks"), (std::vector<json::value>{3, 5}));
  const std::string token = token_of(read.at("conflict"));
  ASSERT_FALSE(token.empty());

  const auto plain = send("PUT", "/api/v1/projects/web/quota", "admin", R"({"max_tasks":4})", read.header("ETag"));
  EXPECT_EQ(plain.status, 409u);
  EXPECT_EQ(refused_conflict(plain), read.at("conflict"));
  const auto body = json::serialize(json::object{{"max_tasks", 4}, {"settles", token}});
  const auto settled = send("PUT", "/api/v1/projects/web/quota", "admin", body, read.header("ETag"));
  ASSERT_EQ(settled.status, 200u);
  EXPECT_EQ(settled.at("max_tasks"), 4);
  EXPECT_TRUE(store.versions("quota/web").empty());
}

TEST_F(AdminProjects, AVersionThatDoesNotDecodeIsNamedAndCanBeSettled) {
  store.conflict("project/web", {project_of("web", "left"), store::Bytes{0xff}});
  const auto read = send("GET", "/api/v1/projects/web", "admin");
  ASSERT_EQ(read.status, 200u);
  const json::value conflict = read.at("conflict");
  ASSERT_TRUE(conflict.is_object());
  ASSERT_EQ(conflict.at("versions").as_array().size(), 2u);
  EXPECT_TRUE(conflict.at("versions").at(1).at("value").is_null());
  EXPECT_TRUE(conflict.at("versions").at(1).at("unreadable").is_string()) << "and why, or it would pass for a removal";
  const auto body = json::serialize(json::object{{"description", "left"}, {"settles", token_of(conflict)}});
  EXPECT_EQ(send("PUT", "/api/v1/projects/web", "admin", body, read.header("ETag")).status, 200u);
}

TEST_F(AdminProjects, WhatIsUnsettledIsListedForAnAdministratorAlone) {
  make("api");
  const auto none = send("GET", "/api/v1/unsettled", "admin");
  ASSERT_EQ(none.status, 200u);
  EXPECT_EQ(none.at("items"), json::array());
  store.conflict("quota/web", {quota_of("web", 3), quota_of("web", 5)});
  store.conflict("project/web", {std::nullopt, project_of("web", "right"), project_of("web", "left")});
  const auto all = send("GET", "/api/v1/unsettled", "admin");
  ASSERT_EQ(all.status, 200u);
  const json::value items = all.at("items");
  ASSERT_EQ(items.as_array().size(), 2u);
  EXPECT_EQ(items.at(0).at("key"), "project/web") << "though it reads as absent";
  EXPECT_EQ(items.at(0).at("kind"), "project");
  EXPECT_EQ(items.at(0).at("versions"), 3);
  EXPECT_EQ(items.at(1).at("key"), "quota/web");
  const json::value one = send("GET", "/api/v1/unsettled?filter%5Bkind%5D=quota", "admin").at("items");
  ASSERT_EQ(one.as_array().size(), 1u);
  EXPECT_EQ(one.at(0).at("key"), "quota/web");
  for (const char* token : {"reader", "nodes"}) EXPECT_EQ(send("GET", "/api/v1/unsettled", token).code(), "forbidden") << token;
}

TEST_F(AdminProjects, NoCredentialIsUnauthorizedWithTheChallengeAndTheNestedError) {
  const auto reply = send("GET", "/api/v1/projects", "");
  EXPECT_EQ(reply.status, 401u);
  EXPECT_EQ(reply.code(), "unauthorized");
  EXPECT_NE(reply.header("WWW-Authenticate").find("Bearer realm=\"louhi\""), std::string::npos);
  EXPECT_EQ(send("GET", "/api/v1/nothing-here", "admin").code(), "not_found");
}

TEST_F(AdminProjects, TheOldApiAnswersBesideItAsItDid) {
  make("web");
  const auto list = send("GET", "/v1/projects", "admin");
  ASSERT_EQ(list.status, 200u);
  EXPECT_TRUE(list.at("projects").is_array());
  const auto missing = send("GET", "/v1/projects/none", "admin");
  EXPECT_EQ(missing.status, 404u);
  EXPECT_EQ(missing.at("error"), "not_found") << "the flat error its callers read";
  EXPECT_EQ(send("GET", "/v1/projects", "").at("error"), "unauthenticated");
  EXPECT_EQ(send("PATCH", "/v1/projects/web", "admin").at("error"), "method_not_allowed");
  const auto large = send("PUT", "/v1/projects/web", "admin", json::serialize(json::object{{"description", std::string(2000, 'a')}}));
  EXPECT_EQ(large.status, 413u);
  EXPECT_EQ(large.at("error"), "too_large");
}
