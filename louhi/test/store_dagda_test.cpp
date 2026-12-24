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
// - a head the space no longer holds is never read from again: the records are
//   loaded anew, at once, and the writes waiting on them complete, or are
//   answered at their deadline when the records cannot be loaded;
// - a move between the load and the first notice is not missed, nor the last
//   of a peer's when the space's current view is still behind the notice.
// Stepped timers and a polled io context: no sleep.

#include <gtest/gtest.h>

#include <boost/asio/io_context.hpp>
#include <optional>
#include <string>
#include <vector>

#include "dannan/status/log.h"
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
    store = std::make_shared<store::DagdaStore>(space, io.get_executor(), dannan::status::ScopedLogger(std::make_shared<dannan::status::NullSink>(), "test"),
                                                options);
  }
  void settle() {
    io.restart();
    // Bounded, so work that begets itself without end fails and does not hang.
    int ran = 0;
    while (io.poll_one() > 0) ASSERT_LT(++ran, 10'000) << "never settles";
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
  space.fail_loads_after_changes = 1;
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
  space.fail_loads_after_changes = 1;
  space.peer({{"task/web/b", bytes_of("two")}});
  settle();
  EXPECT_FALSE(store->get("task/web/b"));
  advance(milliseconds(1000));
  EXPECT_EQ(store->get("task/web/b"), bytes_of("two"));
}

// Found on two nodes writing at once (2026-12-11): Dagda cut its history to the
// current head while the mirror stood at the one before. Reading what changed
// since that head was tried for ever, and every later write timed out.
TEST_F(DagdaStoreTest, AHeadTheSpaceNoLongerHoldsIsLoadedAnewAndFollowedFromThere) {
  space.peer({{"task/web/a", bytes_of("one")}, {"task/web/b", bytes_of("two")}});
  start();
  ASSERT_TRUE(store->ready());
  int prompted = 0;
  store->watch("task/", io.get_executor(), [&] { ++prompted; });
  space.merged({{"task/web/a", std::nullopt}, {"task/web/c", bytes_of("three")}});
  settle();
  const std::vector<std::pair<std::string, store::Bytes>> merged{{"task/web/b", bytes_of("two")}, {"task/web/c", bytes_of("three")}};
  EXPECT_EQ(store->list("task/"), merged) << "at once, with no backoff; what was removed meanwhile is gone";
  EXPECT_EQ(prompted, 1);
  EXPECT_TRUE(store->ready()) << "once whole it stays so";
  EXPECT_EQ(space.loads, 2);

  space.peer({{"task/web/d", bytes_of("four")}});
  settle();
  EXPECT_EQ(store->get("task/web/d"), bytes_of("four"));
  EXPECT_EQ(space.loads, 2) << "followed by its changes again";
}

TEST_F(DagdaStoreTest, AWriteCompletesThoughTheHeadTheMirrorStoodAtIsGone) {
  start();
  space.merged({{"task/web/a", bytes_of("a peer's")}});
  EXPECT_TRUE(put("task/web/b", "ours"));
  EXPECT_EQ(store->get("task/web/a"), bytes_of("a peer's"));
  EXPECT_EQ(store->get("task/web/b"), bytes_of("ours"));
}

TEST_F(DagdaStoreTest, EachWriteWaitingWhileTheRecordsAreLoadedAnewIsAnsweredOnce) {
  start();
  space.merged({{"task/web/peer", bytes_of("a peer's")}});
  // The first load that answers it fails, so all three wait over the backoff.
  space.fail_loads_after_changes = 1;
  std::vector<int> answered(3);
  for (size_t i = 0; i < answered.size(); ++i)
    store->put("task/web/" + std::to_string(i), bytes_of("ours"), store::Deadline(5000), io.get_executor(), [&, i](runtime::Result<store::Done> r) {
      EXPECT_TRUE(r.ok());
      EXPECT_EQ(store->get("task/web/" + std::to_string(i)), bytes_of("ours")) << "read back when the completion runs";
      ++answered[i];
    });
  settle();
  EXPECT_EQ(answered, std::vector<int>(3, 0)) << "not yet read back here";
  advance(milliseconds(1000));
  EXPECT_EQ(answered, std::vector<int>(3, 1));
  advance(milliseconds(5000));
  EXPECT_EQ(answered, std::vector<int>(3, 1)) << "and never again";
  EXPECT_EQ(store->list("task/").size(), 4u);
}

// The store's contract: a write completes at the latest by its deadline.
TEST_F(DagdaStoreTest, AWriteTheMirrorCannotReadBackIsAnsweredByItsDeadlineAndNeverAgain) {
  start();
  space.merged({{"task/web/peer", bytes_of("a peer's")}});
  space.fail_loads_after_changes = 4;
  int answered = 0;
  std::optional<runtime::Error> error;
  store->put("task/web/a", bytes_of("ours"), store::Deadline(2500), io.get_executor(), [&](runtime::Result<store::Done> r) {
    ++answered;
    if (!r.ok()) error = r.error();
  });
  settle();
  advance(milliseconds(1000));
  advance(milliseconds(1000));
  EXPECT_EQ(answered, 0);
  advance(milliseconds(500));
  ASSERT_EQ(answered, 1);
  ASSERT_TRUE(error);
  EXPECT_EQ(error->kind, runtime::Error::Kind::timed_out);
  EXPECT_NE(error->message.find("not yet read back"), std::string::npos) << error->message;

  advance(milliseconds(500));
  advance(milliseconds(1000));
  advance(milliseconds(1000));
  EXPECT_EQ(store->get("task/web/a"), bytes_of("ours")) << "it was written, as the answer said";
  EXPECT_EQ(answered, 1);
}

TEST_F(DagdaStoreTest, AWriteTheSpaceNeverAnswersIsAnsweredAsUnknownByItsDeadline) {
  start();
  space.silent_commits = true;
  int answered = 0;
  std::optional<runtime::Error> error;
  store->put("task/web/a", bytes_of("ours"), store::Deadline(2500), io.get_executor(), [&](runtime::Result<store::Done> r) {
    ++answered;
    if (!r.ok()) error = r.error();
  });
  settle();
  advance(milliseconds(2499));
  EXPECT_EQ(answered, 0);
  advance(milliseconds(1));
  ASSERT_EQ(answered, 1);
  ASSERT_TRUE(error);
  EXPECT_EQ(error->kind, runtime::Error::Kind::timed_out);
  EXPECT_NE(error->message.find("may yet land"), std::string::npos) << error->message;
}

// Found on two nodes (2026-12-11): a peer's last write before both went idle was
// missing here until the next one, the notice having come before the view moved.
TEST_F(DagdaStoreTest, APeersWriteToldOfBeforeTheViewHoldsItIsAppliedWithNoLaterMove) {
  start();
  space.peer_ahead_of_the_view({{"task/web/a", bytes_of("the last")}});
  settle();
  EXPECT_EQ(store->get("task/web/a"), bytes_of("the last"));
}

// The same with the history cut: the view is still at a head no longer held, so
// records loaded at the view could never be followed from there.
TEST_F(DagdaStoreTest, ALoadIsAtTheHeadToldOfWhenTheViewIsBehindItAndItsHeadGone) {
  start();
  space.peer_ahead_of_the_view({{"task/web/a", bytes_of("the last")}}, true);
  settle();
  EXPECT_EQ(store->get("task/web/a"), bytes_of("the last"));
  EXPECT_EQ(space.loads, 2);
}

TEST_F(DagdaStoreTest, MovesWhileTheRecordsCannotBeReadDoNotAddRetries) {
  start();
  space.fail_changes = 1;
  space.fail_loads_after_changes = 2;
  for (int i = 0; i < 5; ++i) {
    space.peer({{"task/web/" + std::to_string(i), bytes_of("one")}});
    settle();
  }
  EXPECT_EQ(space.loads, 2) << "the first, and the one that failed";
  advance(milliseconds(1000));
  EXPECT_EQ(space.loads, 3) << "one retry for the five moves";
  advance(milliseconds(1000));
  EXPECT_EQ(space.loads, 4);
  EXPECT_EQ(store->list("task/").size(), 5u);
  advance(milliseconds(5000));
  EXPECT_EQ(space.loads, 4) << "nothing left to retry";
}

// A key left unsettled is mirrored with every version, whether loaded or
// followed; settling it names exactly what it holds.
TEST_F(DagdaStoreTest, AnUnsettledKeyIsLoadedWithEveryVersion) {
  space.peer({{"task/web/a", bytes_of("one")}});
  space.peer_conflict("task/web/b", {bytes_of("ours"), bytes_of("theirs")});
  space.peer_conflict("task/web/c", {std::nullopt, bytes_of("theirs")});
  start();
  EXPECT_EQ(store->get("task/web/b"), bytes_of("ours"));
  EXPECT_FALSE(store->get("task/web/c")) << "a removal is read first";
  EXPECT_EQ(store->list("task/").size(), 2u);
  EXPECT_EQ(store->unsettled("task/"), (std::vector<std::string>{"task/web/b", "task/web/c"}));
  EXPECT_TRUE(store->unsettled("node/").empty());
  const auto versions = store->versions("task/web/c");
  ASSERT_EQ(versions.size(), 2u);
  EXPECT_FALSE(versions[0].value);
  EXPECT_EQ(versions[1].value, bytes_of("theirs"));
  EXPECT_TRUE(store->versions("task/web/a").empty()) << "it holds one";
}

TEST_F(DagdaStoreTest, AVersionKeptAsidePromptsTheWatchersThoughTheValueReadIsTheSame) {
  start();
  space.peer({{"task/web/a", bytes_of("ours")}});
  settle();
  int prompted = 0;
  store->watch("task/", io.get_executor(), [&] { ++prompted; });
  space.peer_conflict("task/web/a", {bytes_of("ours"), bytes_of("theirs")});
  settle();
  EXPECT_EQ(prompted, 1);
  EXPECT_EQ(store->get("task/web/a"), bytes_of("ours"));
  EXPECT_EQ(store->versions("task/web/a").size(), 2u);

  // Settled by a peer.
  space.peer({{"task/web/a", bytes_of("ours")}});
  settle();
  EXPECT_EQ(prompted, 2);
  EXPECT_TRUE(store->unsettled("").empty());
}

TEST_F(DagdaStoreTest, AnUnsettledKeyRefusesAPlainWrite) {
  start();
  space.peer_conflict("task/web/a", {bytes_of("ours"), bytes_of("theirs")});
  settle();
  std::optional<runtime::Error> error;
  store->put("task/web/a", bytes_of("later"), store::Deadline(1000), io.get_executor(), [&](runtime::Result<store::Done> r) {
    if (!r.ok()) error = r.error();
  });
  settle();
  ASSERT_TRUE(error);
  EXPECT_EQ(error->kind, runtime::Error::Kind::conflicted);
  EXPECT_EQ(store->versions("task/web/a").size(), 2u);
}

TEST_F(DagdaStoreTest, SettlingNamesTheVersionsReadAndIsReadBackOnceItCompletes) {
  start();
  space.peer_conflict("task/web/a", {bytes_of("ours"), bytes_of("theirs")});
  settle();
  std::vector<store::Token> tokens;
  for (const auto& version : store->versions("task/web/a")) tokens.push_back(version.token);
  ASSERT_EQ(tokens.size(), 2u);

  std::optional<runtime::Error> error;
  store->settle("task/web/a", {}, bytes_of("chosen"), store::Deadline(1000), io.get_executor(), [&](runtime::Result<store::Done> r) {
    if (!r.ok()) error = r.error();
  });
  settle();
  ASSERT_TRUE(error);
  EXPECT_EQ(error->kind, runtime::Error::Kind::refused);
  EXPECT_TRUE(space.committed.empty()) << "naming none, it is refused unsent";

  bool settled = false;
  store->settle("task/web/a", tokens, bytes_of("chosen"), store::Deadline(1000), io.get_executor(), [&](runtime::Result<store::Done> r) {
    settled = r.ok();
    EXPECT_EQ(store->get("task/web/a"), bytes_of("chosen")) << "read back when the completion runs";
    EXPECT_TRUE(store->unsettled("").empty());
  });
  settle();
  EXPECT_TRUE(settled);
  ASSERT_EQ(space.committed.size(), 1u);
  EXPECT_EQ(space.committed[0].settles, tokens);
}

TEST_F(DagdaStoreTest, SettlingWithVersionsSinceReplacedIsRefused) {
  start();
  space.peer_conflict("task/web/a", {bytes_of("ours"), bytes_of("theirs")});
  settle();
  std::vector<store::Token> tokens;
  for (const auto& version : store->versions("task/web/a")) tokens.push_back(version.token);
  space.peer_conflict("task/web/a", {bytes_of("ours"), bytes_of("theirs"), bytes_of("a third")});
  settle();
  std::optional<runtime::Error> error;
  store->settle("task/web/a", tokens, std::nullopt, store::Deadline(1000), io.get_executor(), [&](runtime::Result<store::Done> r) {
    if (!r.ok()) error = r.error();
  });
  settle();
  ASSERT_TRUE(error);
  EXPECT_EQ(error->kind, runtime::Error::Kind::conflicted);
  EXPECT_EQ(store->versions("task/web/a").size(), 3u) << "what to show in their place";
}

TEST_F(DagdaStoreTest, AfterStopNothingMoreIsApplied) {
  start();
  store->stop();
  settle();
  space.peer({{"task/web/a", bytes_of("one")}});
  settle();
  EXPECT_FALSE(store->get("task/web/a"));
}
