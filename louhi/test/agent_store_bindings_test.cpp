//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The agent's inputs over the store (agent/store_bindings.h): the tasks placed
// on this node, each with its revision and this node's last status of it, so
// what the agent and the node's report decide by comes from the records
// (disciplines 1 and 3), never from memory a restart loses.

#include <gtest/gtest.h>

#include <boost/asio/io_context.hpp>

#include "dannan/status/log.h"
#include "louhi/agent/store_bindings.h"
#include "louhi/model/codec.h"
#include "louhi/model/keys.h"
#include "louhi/store/memory_store.h"
#include "louhi/test/fixtures/records.h"

using namespace louhi;
namespace asio = boost::asio;

namespace {

dannan::status::ScopedLogger quiet() { return dannan::status::ScopedLogger(std::make_shared<dannan::status::NullSink>(), "test"); }

struct StoreDesiredTest : ::testing::Test {
  asio::io_context io;
  store::MemoryStore store;
  model::NodeId self = test::node_id(0x22);
  agent::StoreDesired desired{store, self, quiet()};

  void put(const std::string& key, store::Bytes bytes) {
    bool written = false;
    store.put(key, std::move(bytes), store::Deadline(1000), io.get_executor(), [&](auto r) { written = r.ok(); });
    io.restart();
    io.run();
    ASSERT_TRUE(written) << key;
  }

  model::Task placed(uint8_t id, model::NodeId node) {
    auto t = test::task();
    t.id = test::task_id(id);
    t.node = node;
    put(model::key(t), model::encode(t));
    return t;
  }
};

}  // namespace

TEST_F(StoreDesiredTest, AssignmentsAreTheTasksPlacedHereWithTheirRevisions) {
  put(model::key(test::task_definition()), model::encode(test::task_definition()));
  placed(1, self);
  placed(2, test::node_id(0x77));
  const auto got = desired.assignments();
  ASSERT_EQ(got.size(), 1u);
  EXPECT_EQ(got[0].task.id, test::task_id(1));
  EXPECT_EQ(got[0].definition, test::task_definition());
  EXPECT_FALSE(got[0].status) << "nothing reported yet";
}

TEST_F(StoreDesiredTest, AnAssignmentCarriesThisNodesStatusOfItAndNoOther) {
  put(model::key(test::task_definition()), model::encode(test::task_definition()));
  placed(1, self);
  auto mine = test::task_status();
  mine.task = test::task_id(1);
  mine.node = self;
  mine.state = model::TaskState::stopped;
  mine.containers.clear();
  auto theirs = mine;
  theirs.node = test::node_id(0x77);
  theirs.state = model::TaskState::running;
  put(model::key(theirs), model::encode(theirs));
  ASSERT_FALSE(desired.assignments().at(0).status) << "another node's status is not this node's";
  put(model::key(mine), model::encode(mine));
  const auto got = desired.assignments();
  ASSERT_EQ(got.size(), 1u);
  ASSERT_TRUE(got[0].status);
  EXPECT_EQ(*got[0].status, mine);
}

TEST_F(StoreDesiredTest, AStatusThatDoesNotDecodeIsLeftOutAndTheTaskKept) {
  put(model::key(test::task_definition()), model::encode(test::task_definition()));
  placed(1, self);
  auto mine = test::task_status();
  mine.task = test::task_id(1);
  mine.node = self;
  put(model::key(mine), store::Bytes{0xff, 0x00});
  const auto got = desired.assignments();
  ASSERT_EQ(got.size(), 1u);
  EXPECT_FALSE(got[0].status);
}

// Two sides of a split cluster can each register one revision number, and only
// one of the two is what a task was made from.
struct StoreDesiredDigestTest : StoreDesiredTest {
  model::TaskDefinition own = test::task_definition();

  model::Task placed_naming_own() {
    auto t = test::task();
    t.id = test::task_id(1);
    t.node = self;
    t.definition_digest = model::definition_digest(model::encode(own));
    put(model::key(t), model::encode(t));
    return t;
  }
};

TEST_F(StoreDesiredDigestTest, ATaskIsGivenTheDefinitionItNames) {
  put(model::key(own), model::encode(own));
  placed_naming_own();
  const auto got = desired.assignments();
  ASSERT_EQ(got.size(), 1u);
  EXPECT_EQ(got[0].definition, own);
  EXPECT_EQ(got[0].withheld, "");
}

TEST_F(StoreDesiredDigestTest, AnotherDefinitionUnderItsRevisionIsWithheld) {
  auto other = own;
  other.containers[0].image = "registry.example.net:5000/team/frontend:9.9.9";
  put(model::key(other), model::encode(other));
  const auto task = placed_naming_own();
  const auto got = desired.assignments();
  ASSERT_EQ(got.size(), 1u) << "still placed here: left out, the agent would remove what runs of it";
  EXPECT_EQ(got[0].task, task);
  EXPECT_EQ(got[0].definition, model::TaskDefinition{});
  EXPECT_EQ(got[0].withheld, "revision frontend:3 in the store is not the one this task was made from");
}

TEST_F(StoreDesiredDigestTest, ATaskIsGivenTheDefinitionItNamesFromTheVersionsKept) {
  auto other = own;
  other.containers[0].image = "registry.example.net:5000/team/frontend:9.9.9";
  store.conflict(model::key(own), {model::encode(other), model::encode(own)});
  placed_naming_own();
  const auto got = desired.assignments();
  ASSERT_EQ(got.size(), 1u);
  EXPECT_EQ(got[0].definition, own);
  EXPECT_EQ(got[0].withheld, "");
}

TEST_F(StoreDesiredDigestTest, ARevisionNotInTheStoreIsWithheld) {
  placed_naming_own();
  const auto got = desired.assignments();
  ASSERT_EQ(got.size(), 1u);
  EXPECT_EQ(got[0].withheld, "revision frontend:3 is not in the store");
}

TEST_F(StoreDesiredDigestTest, ATaskThatNamesNoDigestIsReadByItsRevisionAlone) {
  auto other = own;
  other.containers[0].image = "registry.example.net:5000/team/frontend:9.9.9";
  put(model::key(other), model::encode(other));
  placed(1, self);
  const auto got = desired.assignments();
  ASSERT_EQ(got.size(), 1u);
  EXPECT_EQ(got[0].definition, other);
  EXPECT_EQ(got[0].withheld, "");
}

// A node that lost its disk writes its statuses as a new author, and its old
// ones, held by a peer, arrive beside them.
struct OwnStatusUnsettled : StoreDesiredTest {
  model::TaskStatus older = status(5, model::TaskState::stopped);
  model::TaskStatus newer = status(9, model::TaskState::running);

  model::TaskStatus status(uint64_t sequence, model::TaskState state) {
    auto out = test::task_status();
    out.task = test::task_id(1);
    out.node = self;
    out.sequence = sequence;
    out.state = state;
    out.containers.clear();
    return out;
  }
  void SetUp() override {
    put(model::key(test::task_definition()), model::encode(test::task_definition()));
    placed(1, self);
  }
};

TEST_F(OwnStatusUnsettled, TheAssignmentCarriesTheNewestAndSaysSo) {
  store.conflict(model::key(older), {model::encode(older), model::encode(newer)});
  auto got = desired.assignments().at(0);
  EXPECT_TRUE(got.status_unsettled);
  EXPECT_EQ(got.status, newer);
  store.conflict(model::key(older), {model::encode(newer), std::nullopt, store::Bytes{0xff, 0x00}, model::encode(older)});
  got = desired.assignments().at(0);
  EXPECT_TRUE(got.status_unsettled);
  EXPECT_EQ(got.status, newer);
}

TEST_F(OwnStatusUnsettled, ASettledStatusIsNotSaidToBeUnsettled) {
  put(model::key(newer), model::encode(newer));
  EXPECT_FALSE(desired.assignments().at(0).status_unsettled);
}

TEST_F(OwnStatusUnsettled, ANewReportReplacesEveryVersion) {
  store.conflict(model::key(older), {model::encode(older), model::encode(newer)});
  agent::StoreReports reports(store, io.get_executor(), quiet());
  const auto now = status(12, model::TaskState::running);
  reports.report(now);
  io.restart();
  io.run();
  EXPECT_TRUE(store.versions(model::key(now)).empty());
  EXPECT_EQ(store.get(model::key(now)), model::encode(now));
}
