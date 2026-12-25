//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// Task definitions, tasks and nodes under /api/v1 (api/admin_task_routes.h),
// over HTTP, as the admin contract has them (Tir Admin's docs/admin-api.md):
// what is made is 201, a list is {"items","next"}, errors are nested, and what a
// caller may not see is refused before anything is said of it. Admission is the
// one /v1 has: a task run through either counts against the same quota.

#include <gtest/gtest.h>

#include <boost/json.hpp>
#include <string>

#include "louhi/api/admin_task_routes.h"
#include "louhi/api/api.h"
#include "louhi/model/codec.h"
#include "louhi/model/keys.h"
#include "louhi/store/memory_store.h"
#include "louhi/test/fixtures/admin_server.h"
#include "louhi/test/fixtures/fake_driver.h"
#include "louhi/test/fixtures/records.h"

using namespace louhi;
namespace json = boost::json;
using test::Reply;

namespace {

const std::string definitions = "/api/v1/projects/web/task-definitions";
const std::string tasks = "/api/v1/projects/web/tasks";

std::string definition(const std::string& family, int cpu = 250) {
  return R"({"family":")" + family + R"(","cpu_millis":)" + std::to_string(cpu) + R"(,"memory_mib":128,"containers":[{"name":"app","image":"alpine:3.20"}]})";
}

struct AdminTasks : test::AdminServer {
  store::MemoryStore store;
  test::FakeDriver images;
  const model::NodeId self = test::node_id(1);
  api::Api v1{store, wall, self, images, io.get_executor(), logger};
  api::AdminTaskRoutes routes{store, v1, logger};

  AdminTasks() {
    images.digests = {{"alpine:3.20", "sha256:" + std::string(64, 'b')}};
    routes.add(admin);
    start(v1);
    // A project that may run two tasks, on a node with room for them.
    EXPECT_EQ(send("PUT", "/v1/projects/web", "admin", "{}").status, 200u);
    EXPECT_EQ(send("PUT", "/v1/projects/web/quota", "admin", R"({"max_tasks":2,"max_cpu_millis":1000,"max_memory_mib":1024})").status, 200u);
    auto report = test::node_status();
    report.node = self;
    report.total = {64'000, 65'536};
    store.put(model::key(report), model::encode(report), store::Deadline(1000), io.get_executor(), [](auto) {});
  }
  ~AdminTasks() override { stop(); }

  std::string run(const std::string& body = R"({"family":"front"})") {
    const auto reply = send("POST", tasks, "runner", body);
    EXPECT_EQ(reply.status, 201u) << json::serialize(reply.body);
    const json::value made = reply.at("tasks");
    return made.is_array() && !made.as_array().empty() ? std::string(made.as_array()[0].at("id").as_string()) : std::string();
  }
  static size_t count(const Reply& list) {
    const json::value items = list.at("items");
    return items.is_array() ? items.as_array().size() : 999;
  }
};

}  // namespace

TEST_F(AdminTasks, ADefinitionIsMadeByPostWithTheNextRevisionAndReadBack) {
  const auto first = send("POST", definitions, "maker", definition("front"));
  ASSERT_EQ(first.status, 201u) << json::serialize(first.body);
  EXPECT_EQ(first.at("revision"), 1);
  EXPECT_EQ(send("POST", definitions, "maker", definition("front", 300)).at("revision"), 2);
  const auto read = send("GET", definitions + "/front/1", "reader");
  ASSERT_EQ(read.status, 200u);
  EXPECT_EQ(read.body, first.body);
  EXPECT_EQ(send("GET", definitions + "/front/3", "reader").code(), "not_found");
  EXPECT_EQ(send("GET", definitions + "/front/zero", "reader").code(), "not_found");
}

TEST_F(AdminTasks, ADefinitionNotUnderstoodIsInvalid) {
  for (const std::string body : {R"({"family":"front","colour":"red"})", R"({"family":"front"})", "[]", "{"}) {
    const auto reply = send("POST", definitions, "maker", body);
    EXPECT_EQ(reply.status, 400u) << body;
    EXPECT_EQ(reply.code(), "invalid") << body;
  }
  EXPECT_EQ(count(send("GET", definitions, "reader")), 0u);
}

TEST_F(AdminTasks, DefinitionsAreOneListFilteredByFamilyInOrderOfRevision) {
  // Past nine, where revisions as text would sort 10 before 2.
  for (int i = 0; i < 10; ++i) ASSERT_EQ(send("POST", definitions, "maker", definition("front")).status, 201u);
  ASSERT_EQ(send("POST", definitions, "maker", definition("back")).status, 201u);
  EXPECT_EQ(count(send("GET", definitions, "reader")), 11u);
  const auto front = send("GET", definitions + "?filter%5Bfamily%5D=front&sort=-revision&limit=2", "reader");
  ASSERT_EQ(count(front), 2u);
  EXPECT_EQ(front.at("items").as_array()[0].at("revision"), 10);
  EXPECT_EQ(front.at("items").as_array()[1].at("revision"), 9);
  EXPECT_TRUE(front.at("next").is_string());
}

TEST_F(AdminTasks, ATaskIsRunListedReadAndStopped) {
  ASSERT_EQ(send("POST", definitions, "maker", definition("front")).status, 201u);
  const std::string id = run();
  ASSERT_FALSE(id.empty());
  const auto list = send("GET", tasks, "reader");
  ASSERT_EQ(count(list), 1u);
  EXPECT_EQ(list.at("items").as_array()[0].at("id"), id.c_str());
  const auto read = send("GET", tasks + "/" + id, "reader");
  ASSERT_EQ(read.status, 200u);
  EXPECT_EQ(read.at("desired"), "running");
  EXPECT_EQ(read.at("started_by"), "run");
  EXPECT_TRUE(read.at("statuses").is_array());

  const auto stopped = send("POST", tasks + "/" + id + "/stop", "runner", R"({"reason":"done with it"})");
  ASSERT_EQ(stopped.status, 200u);
  EXPECT_EQ(stopped.at("stop_reason"), "done with it");
  EXPECT_EQ(send("GET", tasks + "/" + id, "reader").at("desired"), "stopped");
  EXPECT_EQ(count(send("GET", tasks + "?filter%5Bdesired%5D=running", "reader")), 0u);
}

TEST_F(AdminTasks, ATaskRunThroughEitherApiCountsAgainstTheOneQuota) {
  ASSERT_EQ(send("POST", definitions, "maker", definition("front")).status, 201u);
  EXPECT_EQ(send("POST", "/v1/projects/web/tasks", "runner", R"({"family":"front"})").status, 200u);
  run();
  const auto over = send("POST", tasks, "runner", R"({"family":"front"})");
  EXPECT_EQ(over.status, 409u);
  EXPECT_EQ(over.code(), "louhi.quota");
  EXPECT_EQ(count(send("GET", tasks, "reader")), 2u);
}

TEST_F(AdminTasks, ARunRepeatedWithItsClientTokenMakesNoSecondTask) {
  ASSERT_EQ(send("POST", definitions, "maker", definition("front")).status, 201u);
  const std::string body = R"({"family":"front","client_token":"once"})";
  const std::string first = run(body);
  EXPECT_EQ(run(body), first);
  EXPECT_EQ(count(send("GET", tasks, "reader")), 1u);
}

TEST_F(AdminTasks, EachActionNeedsItsOwnScopeInTheProject) {
  ASSERT_EQ(send("POST", definitions, "maker", definition("front")).status, 201u);
  const std::string id = run();
  EXPECT_EQ(send("POST", definitions, "runner", definition("front")).code(), "forbidden");
  EXPECT_EQ(send("POST", tasks, "reader", R"({"family":"front"})").code(), "forbidden");
  EXPECT_EQ(send("POST", tasks + "/" + id + "/stop", "reader", "{}").code(), "forbidden");
  EXPECT_EQ(send("GET", tasks, "runner").code(), "forbidden");
  EXPECT_EQ(send("GET", tasks + "/" + id, "reader").at("desired"), "running");
}

TEST_F(AdminTasks, AnotherProjectIsForbiddenWhetherOrNotItExists) {
  ASSERT_EQ(send("PUT", "/v1/projects/api", "admin", "{}").status, 200u);
  for (const std::string project : {"api", "none"})
    for (const std::string path : {"/tasks", "/task-definitions", "/task-definitions/front/1", "/tasks/none", "/tasks/none/logs"}) {
      const auto reply = send("GET", "/api/v1/projects/" + project + path, "reader");
      EXPECT_EQ(reply.status, 403u) << project << path;
      EXPECT_EQ(reply.code(), "forbidden") << project << path;
    }
  EXPECT_EQ(send("GET", "/api/v1/projects/none/tasks", "admin").code(), "not_found");
  EXPECT_EQ(send("GET", tasks + "/none", "reader").code(), "not_found");
}

TEST_F(AdminTasks, LogsOfATaskThatWasNeverLaunchedAreNotFoundAndABadTailIsInvalid) {
  ASSERT_EQ(send("POST", definitions, "maker", definition("front")).status, 201u);
  const std::string id = run();
  EXPECT_EQ(send("GET", tasks + "/" + id + "/logs", "reader").code(), "not_found");
  EXPECT_EQ(send("GET", tasks + "/" + id + "/logs?tail=none", "reader").code(), "invalid") << "the query reaches it";
}

TEST_F(AdminTasks, ASlashEscapedInATasksNameReachesNoOtherRoute) {
  ASSERT_EQ(send("POST", definitions, "maker", definition("front")).status, 201u);
  // As the logs route, a tail that is not a number would be invalid.
  EXPECT_EQ(send("GET", tasks + "/" + run() + "%2Flogs?tail=none", "reader").code(), "not_found");
}

TEST_F(AdminTasks, NodesAreShownToThoseWhoMayReadTheClusterAndNoProjectGivesThat) {
  const auto list = send("GET", "/api/v1/nodes", "nodes");
  ASSERT_EQ(count(list), 1u);
  EXPECT_EQ(list.at("items").as_array()[0].at("node"), dannan::identity::to_string(self).c_str());
  EXPECT_EQ(count(send("GET", "/api/v1/nodes", "admin")), 1u);
  EXPECT_EQ(send("GET", "/api/v1/nodes", "reader").code(), "forbidden");
}
