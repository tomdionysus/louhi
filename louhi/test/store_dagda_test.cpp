//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// Louhi's records on a Dagda register space (store/dagda_store.h;
// TODO/2026-11-23-dagda-store.md), over a fake space:
// - the mirror is loaded at start and kept to the space's head, a peer's
//   commits included, and a watcher is prompted for what changed under its
//   prefix and for nothing else;
// - a write is read back here once its completion has run;
// - ready() waits for the load, for this node to be caught up with its peers
//   (discipline 3; a node alone is at once), and for the mirror to hold the
//   head that answer covered; each failed step is tried again after the
//   backoff, the store never whole meanwhile;
// - a move between the load and the first notice is not missed.
// Stepped timers and a polled io context: no sleep.

#include <gtest/gtest.h>

#include <boost/asio/io_context.hpp>
#include <string>
#include <vector>

#include "dannan/test/fixtures/stepped_time.h"
#include "louhi/store/dagda_store.h"
#include "louhi/test/fixtures/fake_register_space.h"
#include "louhi/test/fixtures/timers.h"

using namespace louhi;
namespace asio = boost::asio;
using std::chrono::milliseconds;

namespace {

store::Bytes bytes_of(const std::string& text) { return store::Bytes(text.begin(), text.end()); }

struct DagdaStoreTest : ::testing::Test {
  asio::io_context io;
  test::FakeRegisterSpace space;
  dannan::test::SteppedTime time;
  test::Timers timers{time};
  std::shared_ptr<store::DagdaStore> store;

  void make() {
    store::DagdaStore::Options options;
    options.backoff = milliseconds(1000);
    options.after = [this](milliseconds delay, std::function<void()> fn) { timers.after(delay, std::move(fn)); };
    store = std::make_shared<store::DagdaStore>(space, io.get_executor(), dannan::status::ScopedLogger(dannan::status::null_sink(), "test"), options);
  }
  void settle() {
    io.restart();
    while (io.poll() > 0) {
    }
  }
  void start() {
    make();
    store->start();
    settle();
  }
  void advance(milliseconds by) {
    time.advance(by);
    timers.fire_due();
    settle();
  }
  bool put(const std::string& key, const std::string& value) {
    bool written = false;
    store->put(key, bytes_of(value), store::Deadline(1000), io.get_executor(), [&](runtime::Result<store::Done> r) { written = r.ok(); });
    settle();
    return written;
  }
};

}  // namespace

TEST_F(DagdaStoreTest, TheMirrorIsLoadedAtStartAndAWriteIsReadBackOnceItCompletes) {
  space.peer({{"task/web/a", bytes_of("one")}});
  start();
  EXPECT_TRUE(store->ready()) << "loaded, and alone it is caught up at once";
  EXPECT_EQ(store->get("task/web/a"), bytes_of("one"));

  bool written = false;
  store->put("task/web/b", bytes_of("two"), store::Deadline(1000), io.get_executor(), [&](runtime::Result<store::Done> r) {
    written = r.ok();
    EXPECT_EQ(store->get("task/web/b"), bytes_of("two")) << "read back when the completion runs";
  });
  settle();
  EXPECT_TRUE(written);
  bool erased = false;
  store->erase("task/web/a", store::Deadline(1000), io.get_executor(), [&](runtime::Result<store::Done> r) { erased = r.ok(); });
  settle();
  EXPECT_TRUE(erased);
  EXPECT_FALSE(store->get("task/web/a"));
  EXPECT_EQ(store->list("task/"), (std::vector<std::pair<std::string, store::Bytes>>{{"task/web/b", bytes_of("two")}}));
}

TEST_F(DagdaStoreTest, APeersCommitIsAppliedAndPromptsOnlyTheWatchersUnderItsKeys) {
  start();
  int tasks = 0;
  int nodes = 0;
  store->watch("task/", io.get_executor(), [&] { ++tasks; });
  store->watch("node/", io.get_executor(), [&] { ++nodes; });
  space.peer({{"task/web/a", bytes_of("one")}});
  settle();
  EXPECT_EQ(store->get("task/web/a"), bytes_of("one"));
  EXPECT_EQ(tasks, 1);
  EXPECT_EQ(nodes, 0);
  space.peer({{"task/web/a", std::nullopt}});
  settle();
  EXPECT_FALSE(store->get("task/web/a")) << "a peer's removal";
  EXPECT_EQ(tasks, 2);
}

TEST_F(DagdaStoreTest, AMoveBetweenTheLoadAndTheFirstNoticeIsNotMissed) {
  make();
  store->start();
  // The load is posted; a peer's commit lands before it runs.
  space.peer({{"task/web/a", bytes_of("early")}});
  settle();
  EXPECT_EQ(store->get("task/web/a"), bytes_of("early"));
  space.peer({{"task/web/b", bytes_of("later")}});
  settle();
  EXPECT_EQ(store->list("task/").size(), 2u);
}

TEST_F(DagdaStoreTest, NotWholeUntilCaughtUpWithThePeersWhichIsAskedAgain) {
  space.fail_caught_up = 2;
  start();
  EXPECT_FALSE(store->ready()) << "loaded, but the peers not yet folded in";
  advance(milliseconds(1000));
  EXPECT_FALSE(store->ready());
  int prompted = 0;
  store->watch("task/", io.get_executor(), [&] { ++prompted; });
  advance(milliseconds(1000));
  EXPECT_TRUE(store->ready());
  EXPECT_GE(prompted, 1) << "whole is a prompt to read again";
}

TEST_F(DagdaStoreTest, NotWholeUntilTheMirrorHoldsWhatTheCaughtUpAnswerCovered) {
  // A peer's record arrives with the answer, and reading what changed fails:
  // whole here would have the agent take that record's task for a stranger.
  space.arrives_with_caught_up = {{"task/web/a", bytes_of("a peer's")}};
  space.fail_changes = 1;
  start();
  EXPECT_FALSE(store->get("task/web/a"));
  EXPECT_FALSE(store->ready()) << "caught up in the space, but not in the mirror";
  advance(milliseconds(1000));
  EXPECT_EQ(store->get("task/web/a"), bytes_of("a peer's"));
  EXPECT_TRUE(store->ready());
}

TEST_F(DagdaStoreTest, AFailedLoadOrCatchUpIsTriedAgainAfterTheBackoff) {
  space.peer({{"task/web/a", bytes_of("one")}});
  space.fail_loads = 1;
  start();
  EXPECT_FALSE(store->ready());
  EXPECT_FALSE(store->get("task/web/a"));
  advance(milliseconds(1000));
  EXPECT_EQ(store->get("task/web/a"), bytes_of("one"));
  EXPECT_EQ(space.loads, 2);

  space.fail_changes = 1;
  space.peer({{"task/web/b", bytes_of("two")}});
  settle();
  EXPECT_FALSE(store->get("task/web/b"));
  advance(milliseconds(1000));
  EXPECT_EQ(store->get("task/web/b"), bytes_of("two"));
}

TEST_F(DagdaStoreTest, AfterStopNothingMoreIsApplied) {
  start();
  store->stop();
  settle();
  space.peer({{"task/web/a", bytes_of("one")}});
  settle();
  EXPECT_FALSE(store->get("task/web/a"));
}
