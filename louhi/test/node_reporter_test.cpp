//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The node's report of itself, kept current (node/reporter.h; design, "The
// node"):
// - the first report is written and published at once, with no wait;
// - the runtime is asked again every interval, and nothing is written or
//   published while the report says nothing new;
// - a report that says something new is, each with a higher sequence;
// - a runtime that does not answer is reported so, and so is its return;
// - a report the store did not take is written again;
// - every answer is given to the node's health as two checks, louhi.runtime and
//   louhi.store, and a reporter that stops answering reads as not ready;
// - once stopped, nothing more is asked, written or published, whatever was
//   still to come.
// Driven by a fake runtime and stepped clocks: no sleep anywhere.

#include <gtest/gtest.h>

#include <algorithm>
#include <boost/asio/io_context.hpp>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "dannan/status/log.h"
#include "dannan/test/fixtures/stepped_time.h"
#include "louhi/model/codec.h"
#include "louhi/model/keys.h"
#include "louhi/node/reporter.h"
#include "louhi/test/fixtures/fake_desired.h"
#include "louhi/test/fixtures/fake_driver.h"
#include "louhi/test/fixtures/held_store.h"
#include "louhi/test/fixtures/records.h"
#include "louhi/test/fixtures/timers.h"

using namespace louhi;
using dannan::status::Health;
using std::chrono::milliseconds;
using std::chrono::seconds;

namespace {

struct NodeReporter : ::testing::Test {
  boost::asio::io_context io;
  test::FakeDriver driver;
  test::FakeDesired desired;
  test::HeldStore store;
  dannan::test::SteppedTime time;
  dannan::test::SteppedWall wall{1'800'000'000'000};
  test::Timers timers{time};
  std::vector<model::NodeStatus> published;
  dannan::status::Readiness readiness{&wall};
  node::Facts fixed;
  std::shared_ptr<node::StatusReporter> reporter;

  NodeReporter() { fixed.self = test::node_id(0x22); }

  void settle() {
    io.restart();
    while (io.poll() > 0) {
    }
  }
  void make() {
    agent::Clock clock{&time, &wall, [this](milliseconds delay, std::function<void()> fn) { timers.after(delay, std::move(fn)); }};
    reporter = std::make_shared<node::StatusReporter>(
        driver, desired, store, fixed, clock, io.get_executor(), dannan::status::ScopedLogger(std::make_shared<dannan::status::NullSink>(), "node"),
        [this](const model::NodeStatus& status) { published.push_back(status); },
        [this](const node::Check& check, milliseconds valid_for) { readiness.set(check.name, check.health, check.reason, valid_for); });
  }
  dannan::status::CheckState check(const std::string& name) const {
    for (const auto& each : readiness.checks()) {
      if (each.name == name) return each;
    }
    ADD_FAILURE() << "no check " << name;
    return {};
  }
  void start() {
    make();
    reporter->start();
    settle();
  }
  void advance(milliseconds by) {
    time.advance(by);
    wall.advance(by);
    timers.fire_due();
    settle();
  }
  // The record in the store, if any.
  std::optional<model::NodeStatus> stored() const {
    model::NodeStatus key;
    key.node = fixed.self;
    const auto bytes = store.get(model::key(key));
    if (!bytes) return std::nullopt;
    return model::decode_node_status(*bytes);
  }
  size_t asked() {
    const auto calls = driver.calls();
    return static_cast<size_t>(std::count(calls.begin(), calls.end(), "describe"));
  }
};

}  // namespace

TEST_F(NodeReporter, TheFirstReportIsWrittenAndPublishedAtOnce) {
  fixed.offer_cpu_millis = 1500;
  make();
  EXPECT_FALSE(reporter->last());
  reporter->start();
  settle();

  const auto record = stored();
  ASSERT_TRUE(record);
  EXPECT_EQ(record->node, fixed.self);
  EXPECT_EQ(record->sequence, 1u);
  EXPECT_EQ(record->observed_unix_ms, 1'800'000'000'000u);
  EXPECT_TRUE(record->ready);
  EXPECT_EQ(record->total.cpu_millis, 1500u);
  EXPECT_EQ(published, (std::vector<model::NodeStatus>{*record}));
  EXPECT_EQ(reporter->last(), record);
}

TEST_F(NodeReporter, NothingNewIsNotWrittenOrPublishedAgain) {
  start();
  ASSERT_EQ(asked(), 1u);
  advance(seconds(9));
  EXPECT_EQ(asked(), 1u);
  advance(seconds(1));
  EXPECT_EQ(asked(), 2u);
  advance(seconds(10));
  EXPECT_EQ(asked(), 3u);

  EXPECT_EQ(published.size(), 1u);
  ASSERT_TRUE(stored());
  EXPECT_EQ(stored()->sequence, 1u);
}

TEST_F(NodeReporter, ATaskPlacedHereIsANewReportWithAHigherSequence) {
  start();
  agent::Assignment placed{test::task(), test::task_definition()};
  placed.task.node = fixed.self;
  desired.set({placed});
  advance(seconds(10));

  ASSERT_TRUE(stored());
  EXPECT_EQ(stored()->sequence, 2u);
  EXPECT_EQ(stored()->tasks, 1u);
  EXPECT_EQ(stored()->allocated.cpu_millis, placed.definition.cpu_millis);
  EXPECT_EQ(published.size(), 2u);
  EXPECT_EQ(reporter->last(), stored());
}

TEST_F(NodeReporter, ARuntimeThatDoesNotAnswerIsReportedAndSoIsItsReturn) {
  driver.fail_next("describe", {runtime::Error::Kind::unavailable, "no such socket"});
  start();
  ASSERT_TRUE(stored());
  EXPECT_FALSE(stored()->ready);
  EXPECT_EQ(stored()->conditions, (std::vector<std::string>{"runtime unreachable: no such socket"}));

  advance(seconds(10));
  EXPECT_TRUE(stored()->ready);
  EXPECT_TRUE(stored()->conditions.empty());
  EXPECT_EQ(stored()->sequence, 2u);
}

TEST_F(NodeReporter, AStoreNotYetWholeIsACondition) {
  store.unready = true;
  start();
  ASSERT_TRUE(stored());
  EXPECT_EQ(stored()->conditions.size(), 1u);

  store.unready = false;
  advance(seconds(10));
  EXPECT_TRUE(stored()->conditions.empty());
}

TEST_F(NodeReporter, AReportTheStoreDidNotTakeIsWrittenAgain) {
  store.fail = true;
  start();
  ASSERT_FALSE(stored());

  store.fail = false;
  advance(seconds(10));
  ASSERT_TRUE(stored());
  EXPECT_TRUE(stored()->ready);
  EXPECT_GT(stored()->sequence, 1u);

  // And then no more.
  const auto sequence = stored()->sequence;
  advance(seconds(10));
  EXPECT_EQ(stored()->sequence, sequence);
}

TEST_F(NodeReporter, ANodeWithNothingWrongIsHealthy) {
  start();
  EXPECT_EQ(check("louhi.runtime").health, Health::ready);
  EXPECT_EQ(check("louhi.store").health, Health::ready);
}

TEST_F(NodeReporter, ARuntimeThatDoesNotAnswerMakesTheNodeNotReadyUntilItDoes) {
  driver.fail_next("describe", {runtime::Error::Kind::unavailable, "no such socket"});
  start();
  EXPECT_EQ(check("louhi.runtime").health, Health::not_ready);
  EXPECT_EQ(check("louhi.runtime").reason, "runtime unreachable: no such socket");
  EXPECT_EQ(check("louhi.store").health, Health::ready);

  advance(seconds(10));
  EXPECT_EQ(check("louhi.runtime").health, Health::ready);
}

TEST_F(NodeReporter, AStoreNotYetWholeDegradesTheNode) {
  store.unready = true;
  start();
  EXPECT_EQ(check("louhi.store").health, Health::degraded);
  EXPECT_EQ(check("louhi.store").reason, "the store holds only what was declared since this node started");
  EXPECT_EQ(check("louhi.runtime").health, Health::ready);

  store.unready = false;
  advance(seconds(10));
  EXPECT_EQ(check("louhi.store").health, Health::ready);
}

// Two intervals and the runtime's deadline: one answer may come late.
TEST_F(NodeReporter, HealthNotGivenAgainIsNotReady) {
  start();
  for (int i = 0; i < 10; ++i) advance(seconds(10));
  EXPECT_EQ(check("louhi.runtime").health, Health::ready);

  reporter->stop();
  advance(seconds(29));
  EXPECT_EQ(check("louhi.runtime").health, Health::ready);
  advance(seconds(2));
  EXPECT_EQ(check("louhi.runtime").health, Health::not_ready);
  EXPECT_EQ(check("louhi.store").health, Health::not_ready);
}

TEST_F(NodeReporter, OnceStoppedItAsksNothingMore) {
  start();
  reporter->stop();
  desired.set({}, false);
  advance(seconds(60));
  EXPECT_EQ(asked(), 1u);
  EXPECT_EQ(timers.pending(), 0u);
}

TEST_F(NodeReporter, AnAnswerAfterTheStopIsDropped) {
  make();
  reporter->start();
  reporter->stop();
  settle();
  EXPECT_EQ(asked(), 1u);
  EXPECT_FALSE(stored());
  EXPECT_TRUE(published.empty());
  EXPECT_FALSE(reporter->last());
  EXPECT_EQ(timers.pending(), 0u);
}

TEST_F(NodeReporter, AnOlderReportFoundBesideItsOwnIsReplacedAtTheNextInterval) {
  start();
  const auto own = stored();
  ASSERT_TRUE(own);
  auto old = *own;
  old.sequence = 40;
  old.ready = false;
  store.conflict(model::key(old), {model::encode(old), model::encode(*own)});
  advance(seconds(10));
  EXPECT_TRUE(store.versions(model::key(old)).empty());
  ASSERT_TRUE(stored());
  EXPECT_TRUE(stored()->ready);
  EXPECT_EQ(stored(), reporter->last());
}
