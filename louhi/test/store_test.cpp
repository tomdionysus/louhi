//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The store as Louhi uses it (store/store.h), in memory: records by key,
// listed by prefix in key order, written with a completion posted to the
// caller's executor, and watched by prefix with a prompt, never the record.
// And the agent over it (agent/store_bindings.h): the tasks placed on this
// node with their revisions are what it runs; a task whose revision is
// missing or a record that does not decode is left out; what it observes is
// written under the status's own key.

#include <gtest/gtest.h>

#include <algorithm>
#include <boost/asio/io_context.hpp>
#include <optional>
#include <string>
#include <vector>

#include "dannan/status/log.h"
#include "dannan/test/fixtures/stepped_time.h"
#include "louhi/agent/store_bindings.h"
#include "louhi/model/keys.h"
#include "louhi/store/memory_store.h"
#include "louhi/test/fixtures/fake_driver.h"
#include "louhi/test/fixtures/records.h"

using namespace louhi;
namespace asio = boost::asio;

namespace {

void settle(asio::io_context& io) {
  io.restart();
  while (io.poll() > 0) {
  }
}

void put(store::Store& s, asio::io_context& io, const std::string& key, model::Bytes value) {
  bool done = false;
  s.put(key, std::move(value), store::Deadline(1000), io.get_executor(), [&](runtime::Result<runtime::Done> r) { done = r.ok(); });
  settle(io);
  ASSERT_TRUE(done);
}

// What a write was answered, once it has been.
struct Answer {
  std::optional<runtime::Result<store::Done>> got;
  store::Completion<store::Done> take() {
    return [this](runtime::Result<store::Done> r) { got = std::move(r); };
  }
  bool ok() const { return got && got->ok(); }
  bool failed(runtime::Error::Kind kind) const { return got && !got->ok() && got->error().kind == kind; }
};

std::vector<store::Token> tokens_of(const std::vector<store::Version>& versions) {
  std::vector<store::Token> out;
  for (const auto& version : versions) out.push_back(version.token);
  return out;
}

dannan::status::ScopedLogger quiet() { return dannan::status::ScopedLogger(std::make_shared<dannan::status::NullSink>(), "test"); }

}  // namespace

// A node's store in memory remembers nothing across a restart, so it is never
// whole: an agent over it must not take an empty store for "nothing wanted"
// and remove the tasks still running from before (discipline 3).
TEST(MemoryStore, ANodesStoreIsNeverWhole) {
  asio::io_context io;
  store::MemoryStore s(store::MemoryStore::Whole::never);
  EXPECT_FALSE(s.ready());
  put(s, io, "a/1", {1});
  EXPECT_FALSE(s.ready()) << "what was written since start is not the whole";
  EXPECT_EQ(s.get("a/1"), model::Bytes({1}));
  agent::StoreDesired desired(s, test::node_id(1), quiet());
  EXPECT_FALSE(desired.ready());
}

TEST(MemoryStore, GetListPutErase) {
  asio::io_context io;
  store::MemoryStore s;
  EXPECT_TRUE(s.ready());
  EXPECT_FALSE(s.get("a/1"));
  put(s, io, "a/2", {2});
  put(s, io, "a/1", {1});
  put(s, io, "b/1", {3});
  EXPECT_EQ(s.get("a/1"), (model::Bytes{1}));
  const auto listed = s.list("a/");
  ASSERT_EQ(listed.size(), 2u);
  EXPECT_EQ(listed[0].first, "a/1");
  EXPECT_EQ(listed[1].first, "a/2");
  EXPECT_EQ(s.list("").size(), 3u);
  bool erased = false;
  s.erase("a/1", store::Deadline(1000), io.get_executor(), [&](runtime::Result<runtime::Done> r) { erased = r.ok(); });
  s.erase("never", store::Deadline(1000), io.get_executor(), [&](runtime::Result<runtime::Done> r) { EXPECT_TRUE(r.ok()); });
  settle(io);
  EXPECT_TRUE(erased);
  EXPECT_FALSE(s.get("a/1"));
}

TEST(MemoryStore, WatchesPromptByPrefixOnly) {
  asio::io_context io;
  store::MemoryStore s;
  int a = 0;
  int b = 0;
  const uint64_t wa = s.watch("a/", io.get_executor(), [&] { ++a; });
  s.watch("b/", io.get_executor(), [&] { ++b; });
  put(s, io, "a/1", {1});
  EXPECT_EQ(a, 1);
  EXPECT_EQ(b, 0);
  s.unwatch(wa);
  put(s, io, "a/2", {1});
  EXPECT_EQ(a, 1);
}

// A key two writes left unsettled gives every version, refuses a plain write and
// is settled by naming exactly the versions it holds.
TEST(MemoryStore, AnUnsettledKeyReadsAsItsFirstVersionAndGivesThemAll) {
  asio::io_context io;
  store::MemoryStore s;
  int prompted = 0;
  s.watch("a/", io.get_executor(), [&] { ++prompted; });
  put(s, io, "a/2", {9});
  ASSERT_EQ(prompted, 1);
  s.conflict("a/1", {model::Bytes{1}, model::Bytes{2}});
  settle(io);
  EXPECT_EQ(prompted, 2);
  EXPECT_EQ(s.get("a/1"), (model::Bytes{1}));
  const auto versions = s.versions("a/1");
  ASSERT_EQ(versions.size(), 2u);
  EXPECT_EQ(versions[0].value, (model::Bytes{1}));
  EXPECT_EQ(versions[1].value, (model::Bytes{2}));
  EXPECT_NE(versions[0].token, versions[1].token);
  EXPECT_EQ(s.unsettled("a/"), (std::vector<std::string>{"a/1"}));
  EXPECT_TRUE(s.unsettled("b/").empty());
  EXPECT_TRUE(s.versions("a/2").empty()) << "it holds one";
  EXPECT_TRUE(s.versions("never").empty());
}

TEST(MemoryStore, ARemovalReadFirstLeavesTheKeyAbsentAndStillUnsettled) {
  store::MemoryStore s;
  s.conflict("a/1", {std::nullopt, model::Bytes{2}});
  EXPECT_FALSE(s.get("a/1"));
  EXPECT_TRUE(s.list("a/").empty());
  EXPECT_EQ(s.unsettled(""), (std::vector<std::string>{"a/1"}));
  const auto versions = s.versions("a/1");
  ASSERT_EQ(versions.size(), 2u);
  EXPECT_FALSE(versions[0].value);
  EXPECT_EQ(versions[1].value, (model::Bytes{2}));
}

TEST(MemoryStore, AnUnsettledKeyRefusesAPlainWriteAndKeepsWhatItHolds) {
  asio::io_context io;
  store::MemoryStore s;
  s.conflict("a/1", {model::Bytes{1}, model::Bytes{2}});
  const auto before = s.versions("a/1");
  ASSERT_EQ(before.size(), 2u);
  Answer written, erased;
  s.put("a/1", {3}, store::Deadline(1000), io.get_executor(), written.take());
  s.erase("a/1", store::Deadline(1000), io.get_executor(), erased.take());
  settle(io);
  EXPECT_TRUE(written.failed(runtime::Error::Kind::conflicted));
  EXPECT_TRUE(erased.failed(runtime::Error::Kind::conflicted));
  EXPECT_EQ(s.versions("a/1"), before);
}

TEST(MemoryStore, SettlingReplacesExactlyTheVersionsNamed) {
  asio::io_context io;
  store::MemoryStore s;
  s.conflict("a/1", {model::Bytes{1}, model::Bytes{2}});
  const auto stale = tokens_of(s.versions("a/1"));
  s.conflict("a/1", {model::Bytes{1}, model::Bytes{2}, model::Bytes{3}});
  auto held = tokens_of(s.versions("a/1"));
  ASSERT_EQ(held.size(), 3u);

  Answer none, old, part;
  s.settle("a/1", {}, model::Bytes{4}, store::Deadline(1000), io.get_executor(), none.take());
  s.settle("a/1", stale, model::Bytes{4}, store::Deadline(1000), io.get_executor(), old.take());
  s.settle("a/1", {held[0], held[1]}, model::Bytes{4}, store::Deadline(1000), io.get_executor(), part.take());
  settle(io);
  EXPECT_TRUE(none.failed(runtime::Error::Kind::refused)) << "it names nothing";
  EXPECT_TRUE(old.failed(runtime::Error::Kind::conflicted));
  EXPECT_TRUE(part.failed(runtime::Error::Kind::conflicted)) << "a version not named would be lost unseen";
  EXPECT_EQ(s.versions("a/1").size(), 3u);

  std::reverse(held.begin(), held.end());
  int prompted = 0;
  s.watch("a/", io.get_executor(), [&] { ++prompted; });
  Answer settled;
  s.settle("a/1", held, model::Bytes{4}, store::Deadline(1000), io.get_executor(), settled.take());
  settle(io);
  EXPECT_TRUE(settled.ok()) << "in any order";
  EXPECT_EQ(prompted, 1);
  EXPECT_EQ(s.get("a/1"), (model::Bytes{4}));
  EXPECT_TRUE(s.versions("a/1").empty());
  EXPECT_TRUE(s.unsettled("").empty());
  put(s, io, "a/1", {5});
}

TEST(MemoryStore, AKeyCanBeSettledAsRemoved) {
  asio::io_context io;
  store::MemoryStore s;
  s.conflict("a/1", {model::Bytes{1}, model::Bytes{2}});
  Answer settled;
  s.settle("a/1", tokens_of(s.versions("a/1")), std::nullopt, store::Deadline(1000), io.get_executor(), settled.take());
  settle(io);
  EXPECT_TRUE(settled.ok());
  EXPECT_FALSE(s.get("a/1"));
  EXPECT_TRUE(s.unsettled("").empty());
}

TEST(StoreDesired, RunsWhatIsPlacedHereWithItsRevision) {
  asio::io_context io;
  store::MemoryStore s;
  const auto definition = test::task_definition();
  auto here = test::task();
  here.node = test::node_id(0x22);
  auto elsewhere = test::task();
  elsewhere.id = test::task_id(0x33);
  elsewhere.node = test::node_id(0x44);
  auto missing_revision = test::task();
  missing_revision.id = test::task_id(0x55);
  missing_revision.revision = 99;
  missing_revision.node = here.node;
  put(s, io, model::key(definition), model::encode(definition));
  put(s, io, model::key(here), model::encode(here));
  put(s, io, model::key(elsewhere), model::encode(elsewhere));
  put(s, io, model::key(missing_revision), model::encode(missing_revision));
  put(s, io, "task/web/" + std::string(32, '9'), {0xff, 0x00});
  // A task here whose revision's record does not decode is skipped too.
  auto broken_revision = test::task();
  broken_revision.id = test::task_id(0x66);
  broken_revision.revision = 7;
  broken_revision.node = here.node;
  put(s, io, model::key(broken_revision), model::encode(broken_revision));
  put(s, io, model::task_definition_key("web", "frontend", 7), {0xff, 0x00});

  agent::StoreDesired desired(s, test::node_id(0x22), quiet());
  EXPECT_TRUE(desired.ready());
  const auto assignments = desired.assignments();
  ASSERT_EQ(assignments.size(), 1u);
  EXPECT_EQ(assignments[0].task, here);
  EXPECT_EQ(assignments[0].definition, definition);
}

TEST(StoreReports, WritesUnderTheStatusKey) {
  asio::io_context io;
  store::MemoryStore s;
  agent::StoreReports reports(s, io.get_executor(), quiet());
  const auto status = test::task_status();
  reports.report(status);
  settle(io);
  const auto stored = s.get(model::key(status));
  ASSERT_TRUE(stored);
  EXPECT_EQ(model::decode_task_status(*stored), status);
}

TEST(AgentOverTheStore, ATaskWrittenToTheStoreRunsAndItsStatusComesBack) {
  asio::io_context io;
  store::MemoryStore s;
  test::FakeDriver driver;
  dannan::test::SteppedTime time;
  dannan::test::SteppedWall wall;
  const model::NodeId self = test::node_id(0x22);
  agent::StoreDesired desired(s, self, quiet());
  agent::StoreReports reports(s, io.get_executor(), quiet());
  agent::Clock clock{&time, &wall, [](std::chrono::milliseconds, std::function<void()>) {}};
  auto a = std::make_shared<agent::Agent>(driver, desired, reports, self, clock, io.get_executor(), quiet(), agent::Policy{});
  s.watch("task/", io.get_executor(), [a] { a->poke(); });
  a->start();
  settle(io);
  EXPECT_TRUE(driver.containers().empty());

  const auto definition = test::task_definition();
  auto task = test::task();
  task.node = self;
  put(s, io, model::key(definition), model::encode(definition));
  put(s, io, model::key(task), model::encode(task));
  settle(io);

  EXPECT_EQ(driver.containers().size(), 2u);
  model::TaskStatus probe;
  probe.task = task.id;
  probe.node = self;
  const auto stored = s.get(model::key(probe));
  ASSERT_TRUE(stored);
  EXPECT_EQ(model::decode_task_status(*stored).state, model::TaskState::running);
}
