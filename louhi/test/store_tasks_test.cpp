//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// A task as wanted (store/tasks.h): its record with its stop applied. The stop
// is a record of its own, so it absorbs: a write of the task arriving after it
// (a peer's older copy, or any later write of the running task) never makes
// the task wanted running again (the maintainer, 2026-11-23). A stop that does
// not decode still stops; a task record that does not decode is skipped and
// told.

#include <gtest/gtest.h>

#include <boost/asio/io_context.hpp>
#include <string>
#include <vector>

#include "louhi/model/codec.h"
#include "louhi/model/keys.h"
#include "louhi/store/memory_store.h"
#include "louhi/store/tasks.h"
#include "louhi/test/fixtures/records.h"

using namespace louhi;

namespace {

struct StoreTasksTest : ::testing::Test {
  boost::asio::io_context io;
  store::MemoryStore store;

  void put(const std::string& key, store::Bytes bytes) {
    bool written = false;
    store.put(key, std::move(bytes), store::Deadline(1000), io.get_executor(), [&](auto r) { written = r.ok(); });
    io.restart();
    io.run();
    ASSERT_TRUE(written) << key;
  }

  model::Task task(uint8_t id) {
    auto t = test::task();
    t.id = test::task_id(id);
    return t;
  }

  model::TaskStop stop_of(const model::Task& t, const std::string& reason) {
    model::TaskStop stop;
    stop.task = t.id;
    stop.project = t.project;
    stop.reason = reason;
    stop.requested_by = "alice";
    stop.requested_unix_ms = 1;
    return stop;
  }
};

}  // namespace

TEST_F(StoreTasksTest, AStopAbsorbsALaterWriteOfTheRunningTask) {
  const auto t = task(1);
  put(model::key(t), model::encode(t));
  EXPECT_EQ(store::read_task(store, t.project, t.id)->desired, model::DesiredState::running);
  auto [key, bytes] = store::stop_record(stop_of(t, "scaled in"));
  put(key, bytes);
  // A write of the task as running, after the stop: a peer's older copy, or
  // any writer that has not seen the stop.
  put(model::key(t), model::encode(t));
  const auto read = store::read_task(store, t.project, t.id);
  ASSERT_TRUE(read);
  EXPECT_EQ(read->desired, model::DesiredState::stopped);
  EXPECT_EQ(read->stop_reason, "scaled in");
}

TEST_F(StoreTasksTest, AListingJoinsEachTaskWithItsStopAndSkipsWhatDoesNotDecode) {
  const auto running = task(1);
  const auto stopped = task(2);
  put(model::key(running), model::encode(running));
  put(model::key(stopped), model::encode(stopped));
  auto [key, bytes] = store::stop_record(stop_of(stopped, "done"));
  put(key, bytes);
  auto broken = task(3);
  put(model::key(broken), store::Bytes{0xff});
  std::vector<std::string> skipped;
  const auto tasks = store::read_tasks(store, "web", [&](const std::string& k, const std::string&) { skipped.push_back(k); });
  ASSERT_EQ(tasks.size(), 2u);
  EXPECT_EQ(tasks[0].second.desired, model::DesiredState::running);
  EXPECT_EQ(tasks[1].second.desired, model::DesiredState::stopped);
  EXPECT_EQ(skipped, (std::vector<std::string>{model::key(broken)}));
  EXPECT_EQ(store::read_tasks(store, "", {}).size(), 2u) << "every project's";
}

TEST_F(StoreTasksTest, AStopThatDoesNotDecodeStillStops) {
  const auto t = task(1);
  put(model::key(t), model::encode(t));
  put(model::key(stop_of(t, "x")), store::Bytes{0x0c, 0x02});
  const auto read = store::read_task(store, t.project, t.id);
  ASSERT_TRUE(read);
  EXPECT_EQ(read->desired, model::DesiredState::stopped);
  EXPECT_NE(read->stop_reason.find("does not decode"), std::string::npos);
}

TEST_F(StoreTasksTest, NoRecordIsNoTaskEvenWithAStop) {
  const auto t = task(1);
  auto [key, bytes] = store::stop_record(stop_of(t, "x"));
  put(key, bytes);
  EXPECT_FALSE(store::read_task(store, t.project, t.id));
  EXPECT_TRUE(store::read_tasks(store, "web", {}).empty());
}

TEST(TaskStops, ApplyOnlyToTheirOwnTask) {
  auto t = louhi::test::task();
  model::TaskStop other;
  other.task = louhi::test::task_id(0x99);
  other.project = t.project;
  EXPECT_EQ(model::with_stop(t, other).desired, model::DesiredState::running);
  other.task = t.id;
  other.project = "shop";
  EXPECT_EQ(model::with_stop(t, other).desired, model::DesiredState::running);
  EXPECT_EQ(model::with_stop(t, std::nullopt), t);
}
