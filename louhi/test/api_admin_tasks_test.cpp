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

TEST_F(AdminTasks, ANodeIsReadAsItLastReportedItselfWithTheTasksPlacedOnIt) {
  ASSERT_EQ(send("POST", definitions, "maker", definition("front")).status, 201u);
  const std::string id = run();
  auto elsewhere = test::task();
  elsewhere.node = test::node_id(2);
  store.put(model::key(elsewhere), model::encode(elsewhere), store::Deadline(1000), io.get_executor(), [](auto) {});

  const auto node = send("GET", "/api/v1/nodes/" + dannan::identity::to_string(self), "admin");
  ASSERT_EQ(node.status, 200u) << json::serialize(node.body);
  EXPECT_EQ(node.at("node"), dannan::identity::to_string(self).c_str());
  EXPECT_EQ(node.at("ready"), true);
  const json::value placed = node.at("placed");
  ASSERT_TRUE(placed.is_array());
  ASSERT_EQ(placed.as_array().size(), 1u);
  EXPECT_EQ(placed.as_array()[0].at("id"), id.c_str());
}

TEST_F(AdminTasks, ATaskIsOnItsNodeUntilTheNodeReportsItStopped) {
  ASSERT_EQ(send("POST", definitions, "maker", definition("front")).status, 201u);
  const std::string id = run();
  const std::string path = "/api/v1/nodes/" + dannan::identity::to_string(self);
  ASSERT_EQ(send("POST", tasks + "/" + id + "/stop", "runner", "{}").status, 200u);
  const json::value stopping = send("GET", path, "admin").at("placed");
  ASSERT_TRUE(stopping.is_array());
  ASSERT_EQ(stopping.as_array().size(), 1u) << "asked to stop, and not yet stopped";
  EXPECT_EQ(stopping.as_array()[0].at("desired"), "stopped");

  auto report = test::task_status();
  report.task = *model::TaskId::parse(id);
  report.node = self;
  report.state = model::TaskState::stopped;
  store.put(model::key(report), model::encode(report), store::Deadline(1000), io.get_executor(), [](auto) {});
  const json::value after = send("GET", path, "admin").at("placed");
  ASSERT_TRUE(after.is_array());
  EXPECT_TRUE(after.as_array().empty());
}

TEST_F(AdminTasks, ANodesTasksAreOnlyThoseOfProjectsTheCallerMayRead) {
  ASSERT_EQ(send("POST", definitions, "maker", definition("front")).status, 201u);
  ASSERT_FALSE(run().empty());
  const std::string path = "/api/v1/nodes/" + dannan::identity::to_string(self);
  const auto node = send("GET", path, "nodes");
  ASSERT_EQ(node.status, 200u);
  const json::value placed = node.at("placed");
  ASSERT_TRUE(placed.is_array());
  EXPECT_TRUE(placed.as_array().empty()) << "louhi:read gives no project";
  EXPECT_EQ(send("GET", path, "reader").code(), "forbidden");
}

TEST_F(AdminTasks, ANodeThatNeverReportedOrIsNoIdIsNotFound) {
  for (const std::string& node : {dannan::identity::to_string(test::node_id(9)), std::string("none")}) {
    const auto reply = send("GET", "/api/v1/nodes/" + node, "nodes");
    EXPECT_EQ(reply.status, 404u) << node;
    EXPECT_EQ(reply.at("error").is_object() ? json::value_to<std::string>(reply.at("error").at("message")) : "", "the node does not exist") << node;
  }
}

TEST_F(AdminTasks, ATasksEventsAreItsRunItsStopAndWhatItsNodeReportedInOrderOfTime) {
  const auto put = [this](const auto& record) { store.put(model::key(record), model::encode(record), store::Deadline(1000), io.get_executor(), [](auto) {}); };
  const auto task = test::task();
  put(task);
  model::TaskStop stop;
  stop.task = task.id;
  stop.project = task.project;
  stop.reason = "enough";
  stop.requested_by = "bob";
  stop.requested_unix_ms = 1'700'000'000'008;
  put(stop);
  auto status = test::task_status();
  status.state = model::TaskState::stopped;
  status.reason = "exited 0";
  status.stopped_unix_ms = 1'700'000'000'009;
  status.observed_unix_ms = 1'700'000'000'020;
  put(status);

  const std::string node = dannan::identity::to_string(status.node);
  const std::string path = tasks + "/" + model::to_string(task.id) + "/events";
  const auto all = send("GET", path, "reader");
  ASSERT_EQ(all.status, 200u) << json::serialize(all.body);
  const json::array wanted{
      json::object{{"event", "task.run"}, {"at", 1'700'000'000'004}, {"by", "service:frontend"}},
      json::object{{"event", "task.started"}, {"at", 1'700'000'000'005}, {"node", node}},
      json::object{{"event", "task.stop_requested"}, {"at", 1'700'000'000'008}, {"by", "bob"}, {"reason", "enough"}},
      json::object{{"event", "task.stopped"}, {"at", 1'700'000'000'009}, {"node", node}, {"reason", "exited 0"}},
  };
  EXPECT_EQ(all.at("items"), json::value(wanted)) << json::serialize(all.body);

  const auto last = send("GET", path + "?sort=-at&limit=1", "reader");
  ASSERT_EQ(count(last), 1u);
  EXPECT_EQ(last.at("items").as_array()[0].at("event"), "task.stopped");
  EXPECT_TRUE(last.at("next").is_string());
}

TEST_F(AdminTasks, ATaskNotYetStartedHasOnlyItsRunAndAParkedOneSaysWhenItWasSeenParked) {
  const auto put = [this](const auto& record) { store.put(model::key(record), model::encode(record), store::Deadline(1000), io.get_executor(), [](auto) {}); };
  const auto task = test::task();
  put(task);
  auto status = test::task_status();
  status.state = model::TaskState::pulling;
  status.started_unix_ms = 0;
  put(status);
  const std::string path = tasks + "/" + model::to_string(task.id) + "/events";
  const auto pulling = send("GET", path, "reader");
  ASSERT_EQ(count(pulling), 1u);
  EXPECT_EQ(pulling.at("items").as_array()[0].at("event"), "task.run");

  status.sequence += 1;
  status.state = model::TaskState::parked;
  status.reason = "its image could not be pulled";
  put(status);
  const auto parked = send("GET", path, "reader");
  ASSERT_EQ(count(parked), 2u);
  const json::value event = parked.at("items").as_array()[1];
  EXPECT_EQ(event.at("event"), "task.parked");
  EXPECT_EQ(event.at("at"), 1'700'000'000'006);
  EXPECT_EQ(event.at("reason"), "its image could not be pulled");
}

TEST_F(AdminTasks, TheEventsOfNoTaskAreNotFoundAndAnothersAreForbidden) {
  const auto message = [](const Reply& reply) {
    return reply.at("error").is_object() ? json::value_to<std::string>(reply.at("error").at("message")) : std::string();
  };
  for (const std::string& task : {model::to_string(test::task_id(9)), std::string("none")}) {
    const auto reply = send("GET", tasks + "/" + task + "/events", "reader");
    EXPECT_EQ(reply.status, 404u) << task;
    EXPECT_EQ(message(reply), "the task does not exist") << task;
  }
  EXPECT_EQ(message(send("GET", "/api/v1/projects/none/tasks/none/events", "admin")), "the project does not exist");
  EXPECT_EQ(send("GET", "/api/v1/projects/api/tasks/none/events", "reader").code(), "forbidden");
}
