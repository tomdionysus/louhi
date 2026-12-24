//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The node settling what means the same (node/settler.h;
// TODO/2026-12-24-settling-records.md):
// - versions alike but for their times are settled on being seen, at the start
//   or arriving after it, and a task's stops always;
// - versions that differ are left for a person and said once;
// - a definition's versions are always left for a person;
// - a task record in conflict is a fault, logged and left;
// - this node's own task status is not chosen here: the agent is asked for it,
//   and another node's is left to that node;
// - one set of versions is acted on once, and again only after the interval;
// - once stopped, nothing more is written or asked.
// Driven by a stepped clock: no sleep anywhere.

#include <gtest/gtest.h>

#include <algorithm>
#include <boost/asio/io_context.hpp>
#include <boost/asio/post.hpp>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "dannan/status/log.h"
#include "dannan/test/fixtures/stepped_time.h"
#include "louhi/model/codec.h"
#include "louhi/model/keys.h"
#include "louhi/node/settler.h"
#include "louhi/store/memory_store.h"
#include "louhi/test/fixtures/records.h"
#include "louhi/test/fixtures/timers.h"

using namespace louhi;
using std::chrono::milliseconds;
using std::chrono::seconds;

namespace {

class Lines final : public dannan::status::LogSink {
 public:
  bool enabled(dannan::status::LogLevel) const noexcept override { return true; }
  void write(dannan::status::LogLevel level, std::string_view, std::string_view message) override { _lines.emplace_back(level, message); }
  // How many lines of `level` hold `part`.
  size_t count(dannan::status::LogLevel level, const std::string& part) const {
    return static_cast<size_t>(
        std::count_if(_lines.begin(), _lines.end(), [&](const auto& line) { return line.first == level && line.second.find(part) != std::string::npos; }));
  }

 private:
  std::vector<std::pair<dannan::status::LogLevel, std::string>> _lines;
};

// A memory store that counts settles, and may lose them: answered as timed out
// with nothing written.
class CountingStore final : public store::Store {
 public:
  bool lose = false;
  size_t settles = 0;
  store::MemoryStore inner;

  bool ready() const override { return inner.ready(); }
  std::optional<store::Bytes> get(const std::string& key) const override { return inner.get(key); }
  std::vector<std::pair<std::string, store::Bytes>> list(const std::string& prefix) const override { return inner.list(prefix); }
  void put(const std::string& key, store::Bytes value, store::Deadline deadline, store::Executor executor, store::Completion<store::Done> done) override {
    inner.put(key, std::move(value), deadline, std::move(executor), std::move(done));
  }
  void erase(const std::string& key, store::Deadline deadline, store::Executor executor, store::Completion<store::Done> done) override {
    inner.erase(key, deadline, std::move(executor), std::move(done));
  }
  std::vector<store::Version> versions(const std::string& key) const override { return inner.versions(key); }
  std::vector<std::string> unsettled(const std::string& prefix) const override { return inner.unsettled(prefix); }
  void settle(const std::string& key, std::vector<store::Token> tokens, std::optional<store::Bytes> value, store::Deadline deadline, store::Executor executor,
              store::Completion<store::Done> done) override {
    ++settles;
    if (lose) {
      boost::asio::post(executor, [done] { done(runtime::Error{runtime::Error::Kind::timed_out, "no answer"}); });
      return;
    }
    inner.settle(key, std::move(tokens), std::move(value), deadline, std::move(executor), std::move(done));
  }
  uint64_t watch(const std::string& prefix, store::Executor executor, std::function<void()> changed) override {
    return inner.watch(prefix, std::move(executor), std::move(changed));
  }
  void unwatch(uint64_t id) override { inner.unwatch(id); }
};

model::Project project(std::string description, uint64_t created) {
  model::Project out;
  out.name = "web";
  out.description = std::move(description);
  out.created_unix_ms = created;
  return out;
}

model::Quota quota(uint32_t max_tasks, uint64_t updated) {
  model::Quota out;
  out.project = "web";
  out.max_tasks = max_tasks;
  out.updated_unix_ms = updated;
  return out;
}

model::TaskStop task_stop(std::string by, std::string reason, uint64_t requested) {
  model::TaskStop out;
  out.task = test::task_id(1);
  out.project = "web";
  out.requested_by = std::move(by);
  out.reason = std::move(reason);
  out.requested_unix_ms = requested;
  return out;
}

struct NodeSettler : ::testing::Test {
  boost::asio::io_context io;
  CountingStore store;
  dannan::test::SteppedTime time;
  test::Timers timers{time};
  std::shared_ptr<Lines> log = std::make_shared<Lines>();
  const model::NodeId self = test::node_id(0x22);
  size_t restated = 0;
  std::shared_ptr<node::Settler> settler = std::make_shared<node::Settler>(
      store, self, [this](milliseconds delay, std::function<void()> fn) { timers.after(delay, std::move(fn)); }, io.get_executor(),
      dannan::status::ScopedLogger(log, "settler"), [this] { ++restated; });

  void run() {
    io.restart();
    while (io.poll() > 0) {
    }
  }
  void start() {
    settler->start();
    run();
  }
  void advance(milliseconds by) {
    time.advance(by);
    timers.fire_due();
    run();
  }
  template <class T>
  void conflict(const std::vector<T>& versions) {
    std::vector<std::optional<store::Bytes>> values;
    for (const auto& each : versions) values.emplace_back(model::encode(each));
    store.inner.conflict(model::key(versions.front()), std::move(values));
  }
  template <class T>
  bool settled_to(const T& record) {
    const auto key = model::key(record);
    return store.versions(key).empty() && store.get(key) == model::encode(record);
  }
  model::TaskStatus status_on(model::NodeId node, uint64_t sequence) {
    auto out = test::task_status();
    out.task = test::task_id(1);
    out.node = node;
    out.sequence = sequence;
    return out;
  }
};

using dannan::status::LogLevel;

}  // namespace

TEST_F(NodeSettler, WhatIsUnsettledAtTheStartIsSettled) {
  conflict<model::Project>({project("shop", 30), project("shop", 10)});
  start();
  EXPECT_TRUE(settled_to(project("shop", 10)));
}

TEST_F(NodeSettler, WhatArrivesAfterTheStartIsSettled) {
  start();
  conflict<model::Quota>({quota(5, 10), quota(5, 30)});
  run();
  EXPECT_TRUE(settled_to(quota(5, 30)));
}

TEST_F(NodeSettler, TwoStopsOfOneTaskKeepTheEarliestAndTheOtherIsLogged) {
  start();
  conflict<model::TaskStop>({task_stop("bo", "too slow", 30), task_stop("ann", "done with", 10)});
  run();
  EXPECT_TRUE(settled_to(task_stop("ann", "done with", 10)));
  EXPECT_EQ(log->count(LogLevel::info, "bo"), 1u);
  EXPECT_EQ(log->count(LogLevel::info, "too slow"), 1u);
}

TEST_F(NodeSettler, RecordsThatDifferAreLeftForAPersonAndSaidOnce) {
  start();
  conflict<model::Quota>({quota(5, 10), quota(6, 30)});
  run();
  conflict<model::Project>({project("shop", 30), project("shop", 10)});  // Another prompt.
  run();
  advance(seconds(60));
  EXPECT_EQ(store.versions(model::key(quota(5, 10))).size(), 2u);
  EXPECT_EQ(log->count(LogLevel::warn, "quota/web"), 1u);
}

TEST_F(NodeSettler, AVersionThatIsARemovalOrDoesNotDecodeIsLeftForAPerson) {
  store.inner.conflict("project/web", {std::nullopt, model::encode(project("shop", 10))});
  store.inner.conflict("quota/web", {store::Bytes{0xff, 0x00}, model::encode(quota(5, 10))});
  start();
  EXPECT_EQ(store.settles, 0u);
  EXPECT_EQ(log->count(LogLevel::warn, "project/web"), 1u);
  EXPECT_EQ(log->count(LogLevel::warn, "quota/web"), 1u);
}

TEST_F(NodeSettler, ADefinitionsVersionsAreLeftForAPersonAndSaidOnce) {
  start();
  auto one = test::task_definition();
  auto later = one;
  later.registered_unix_ms += 1;  // Tasks of each name its own digest.
  conflict<model::TaskDefinition>({one, later});
  run();
  conflict<model::Project>({project("shop", 30), project("shop", 10)});  // Another prompt.
  run();
  advance(seconds(60));
  EXPECT_EQ(store.versions(model::key(one)).size(), 2u);
  EXPECT_EQ(log->count(LogLevel::warn, model::key(one)), 1u);
}

TEST_F(NodeSettler, ATaskRecordInConflictIsAFaultAndLeft) {
  auto one = test::task();
  auto other = one;
  other.node = test::node_id(0x77);
  conflict<model::Task>({one, other});
  start();
  EXPECT_EQ(store.settles, 0u);
  EXPECT_EQ(log->count(LogLevel::error, model::key(one)), 1u);
}

TEST_F(NodeSettler, ThisNodesOwnStatusIsAskedForAndAnotherNodesIsLeft) {
  start();
  conflict<model::TaskStatus>({status_on(test::node_id(0x77), 1), status_on(test::node_id(0x77), 2)});
  run();
  EXPECT_EQ(restated, 0u);
  conflict<model::TaskStatus>({status_on(self, 1), status_on(self, 2)});
  run();
  EXPECT_EQ(restated, 1u);
  EXPECT_EQ(store.settles, 0u) << "only the agent knows which is true";
  advance(seconds(10));
  EXPECT_EQ(restated, 2u) << "still unsettled";
}

TEST_F(NodeSettler, ASettleThatIsLostIsMadeAgainAfterTheIntervalAndNotBefore) {
  store.lose = true;
  start();
  conflict<model::Project>({project("shop", 30), project("shop", 10)});
  run();
  EXPECT_EQ(store.settles, 1u);
  conflict<model::Quota>({quota(5, 10), quota(6, 30)});  // Another prompt.
  run();
  EXPECT_EQ(store.settles, 1u);
  store.lose = false;
  advance(milliseconds(9'999));
  EXPECT_EQ(store.settles, 1u);
  advance(milliseconds(1));
  EXPECT_EQ(store.settles, 2u);
  EXPECT_TRUE(settled_to(project("shop", 10)));
  advance(seconds(60));
  EXPECT_EQ(store.settles, 2u);
}

TEST_F(NodeSettler, OnceStoppedNothingIsWrittenOrAsked) {
  store.lose = true;
  conflict<model::Project>({project("shop", 30), project("shop", 10)});
  start();
  ASSERT_EQ(store.settles, 1u);
  settler->stop();
  conflict<model::TaskStatus>({status_on(self, 1), status_on(self, 2)});
  run();
  advance(seconds(60));
  EXPECT_EQ(store.settles, 1u);
  EXPECT_EQ(restated, 0u);
}
