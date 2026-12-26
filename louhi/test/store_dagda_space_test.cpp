//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// Louhi's records on a real Dagda node (store/dagda_space.h), in this process on
// loopback by Dagda's own fixture. A load of more than one page reads every
// page at one head, and Dagda's upkeep may cut its history, that head with it,
// between two of them (found on two nodes, 2026-12-11):
// - the load then fails, saying why, and never answers with a part;
// - the store loads again at the new head and ends with every record;
// - a write made while every load is cut is answered by its deadline, once.
// A commit's answer is by how Dagda says it settled, and by nothing else: only
// `refused` tells a caller that nothing was written.
// A write is done only once a majority of the cluster's members hold it, those
// away included, so it outlives the node that took it.
// Two writes of one key that had not seen each other are both kept, on every
// node, a removal among them, until one commit names them both.
// A space is founded only once every member has said that it reads its form;
// until then the node's log and a write's answer name those that have not.
// Each cut is made when the first page has been read and the second not yet
// asked for: the pages' completions run only when the test runs them.

#include <gtest/gtest.h>

#include <atomic>
#include <boost/asio/any_io_executor.hpp>
#include <boost/asio/execution.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/post.hpp>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "dagda/node.h"
#include "dagda/test/fixtures/cluster.h"
#include "dannan/identity/node_id.h"
#include "dannan/status/log.h"
#include "dannan/test/fixtures/stepped_time.h"
#include "louhi/store/dagda_space.h"
#include "louhi/store/dagda_store.h"
#include "louhi/test/fixtures/timers.h"

using namespace louhi;
namespace asio = boost::asio;
using std::chrono::milliseconds;

namespace {

constexpr milliseconds call{10'000};
// More than one page of them (1,000 registers).
constexpr size_t records = 1'100;

dannan::status::ScopedLogger quiet() { return {std::make_shared<dannan::status::NullSink>(), "test"}; }

store::Bytes bytes_of(const std::string& text) { return store::Bytes(text.begin(), text.end()); }

// An io context's executor that counts what is posted through it, so a test
// knows that a completion has come before it runs it.
class CountingExecutor {
 public:
  CountingExecutor(asio::io_context& io, std::atomic<size_t>& posted) : _io(&io), _posted(&posted) {}
  asio::execution_context& query(asio::execution::context_t) const noexcept { return *_io; }
  static constexpr asio::execution::blocking_t query(asio::execution::blocking_t) noexcept { return asio::execution::blocking.never; }
  template <class F>
  void execute(F fn) const {
    asio::post(*_io, std::move(fn));
    _posted->fetch_add(1);
  }
  friend bool operator==(const CountingExecutor& a, const CountingExecutor& b) noexcept { return a._io == b._io; }

 private:
  asio::io_context* _io;
  std::atomic<size_t>* _posted;
};

// The space with each load's pages completed on an io context of the test's,
// and everything else as it is.
class HeldPages final : public store::RegisterSpace {
 public:
  explicit HeldPages(store::RegisterSpace& space) : _space(space) {}

  store::Head current() const override { return _space.current(); }
  void load(std::optional<store::Head> at, store::Deadline deadline, store::Executor executor,
            store::Completion<std::pair<store::Head, std::vector<store::Entry>>> done) override {
    ++loads;
    first_page = true;
    _space.load(at, deadline, CountingExecutor(_pages, _posted),
                [this, executor, done = std::move(done)](runtime::Result<std::pair<store::Head, std::vector<store::Entry>>> got) mutable {
                  ++loaded;
                  asio::post(executor, [done = std::move(done), got = std::move(got)]() mutable { done(std::move(got)); });
                });
  }
  void changes(store::Head before, store::Head after, store::Deadline deadline, store::Executor executor,
               store::Completion<std::vector<store::Change>> done) override {
    _space.changes(before, after, deadline, std::move(executor), std::move(done));
  }
  void commit(std::vector<store::Op> ops, store::Deadline deadline, store::Executor executor, store::Completion<store::Done> done) override {
    _space.commit(std::move(ops), deadline, std::move(executor), [this, done = std::move(done)](runtime::Result<store::Done> got) mutable {
      ++committed;
      done(std::move(got));
    });
  }
  void caught_up(store::Deadline deadline, store::Executor executor, store::Completion<store::Head> done) override {
    _space.caught_up(deadline, std::move(executor), std::move(done));
  }
  uint64_t watch(store::Executor executor, std::function<void(store::Head, store::Head)> moved) override {
    return _space.watch(std::move(executor), std::move(moved));
  }
  void unwatch(uint64_t id) override { _space.unwatch(id); }

  // Whether a page has been read and its completion not yet run.
  bool page_waits() const { return _posted.load() > _ran; }
  void run_page() {
    _pages.restart();
    ASSERT_EQ(_pages.run_one(), 1u);
    ++_ran;
    ++pages;
    first_page = false;
  }

  int loads = 0;
  // Loads answered, whatever the answer, and commits.
  int loaded = 0;
  int committed = 0;
  int pages = 0;
  // The page that waits, or the next one to, is its load's first.
  bool first_page = false;

 private:
  store::RegisterSpace& _space;
  asio::io_context _pages;
  std::atomic<size_t> _posted{0};
  size_t _ran = 0;
};

struct DagdaSpaceTest : ::testing::Test {
  asio::io_context io;
  dagda::test::Cluster cluster;
  dagda::test::ClusterNode& node = cluster.add("a");
  std::unique_ptr<store::DagdaSpace> space;
  std::unique_ptr<HeldPages> held;
  dannan::test::SteppedTime time;
  test::Timers timers{time};
  std::shared_ptr<store::DagdaStore> store;
  int cuts = 0;

  void SetUp() override {
    cluster.start_all();
    ASSERT_TRUE(cluster.converged());
    space = std::make_unique<store::DagdaSpace>(node.api(), call, quiet());
    ASSERT_TRUE(node.api().heads().read(id(), dagda::HeadRead::converged, call).view);
    for (size_t from = 0; from < records; from += 100) {
      std::vector<dagda::heads::RegisterOp> ops;
      for (size_t i = from; i < from + 100; ++i) ops.push_back(dagda::heads::RegisterOp::put("task/web/" + std::to_string(i), bytes_of("one")));
      ASSERT_NO_FATAL_FAILURE(commit(std::move(ops)));
    }
    held = std::make_unique<HeldPages>(*space);
  }
  void TearDown() override {
    if (store) store->stop();
    io.restart();
    io.poll();
    store.reset();
  }

  dagda::heads::SpaceId id() { return node.api().heads().id_of(std::string(store::records_space)); }
  void commit(std::vector<dagda::heads::RegisterOp> ops) {
    const auto done = node.api().registers().commit(id(), std::move(ops), call);
    ASSERT_TRUE(done.mutation.finished) << done.mutation.why;
  }
  // A write, and Dagda's upkeep cutting its history to the head it makes: the
  // head before it is held no more.
  void cut() {
    const auto before = node.api().heads().current(id()).view;
    ASSERT_TRUE(before);
    ASSERT_NO_FATAL_FAILURE(commit({dagda::heads::RegisterOp::put("cut/" + std::to_string(cuts++), bytes_of("cut"))}));
    auto* exchange = node.dagda_node().spaces()->exchange(id());
    ASSERT_NE(exchange, nullptr);
    exchange->truncate_history(1, 1);
    ASSERT_FALSE(node.api().registers().get_at(id(), {before->generation, before->hash}, "task/web/0", call).finished) << "the head is still held";
  }
  // Runs what comes, cutting the history between the first page and the second
  // of each of the next `cut_loads` loads, until `until`.
  bool run(int cut_loads, const std::function<bool()>& until) {
    return dagda::test::wait_until([&] {
      if (held->page_waits()) {
        if (held->first_page && cut_loads > 0) {
          --cut_loads;
          cut();
        }
        held->run_page();
      }
      io.restart();
      io.poll();
      return HasFatalFailure() || until();
    });
  }
  void start() {
    store::DagdaStore::Options options;
    options.call = call;
    options.backoff = milliseconds(1000);
    options.after = [this](milliseconds delay, std::function<void()> fn) { timers.after(delay, std::move(fn)); };
    store = std::make_shared<store::DagdaStore>(*held, io.get_executor(), dannan::status::ScopedLogger(std::make_shared<dannan::status::NullSink>(), "test"),
                                                options);
    store->start();
  }
  void advance(milliseconds by) {
    time.advance(by);
    timers.fire_due();
  }
};

}  // namespace

TEST_F(DagdaSpaceTest, ALoadWhoseHeadIsCutBetweenTwoPagesFailsAndGivesNoPart) {
  std::optional<runtime::Result<std::pair<store::Head, std::vector<store::Entry>>>> got;
  const auto load = [&] {
    got.reset();
    held->load(std::nullopt, call, io.get_executor(), [&](auto result) { got = std::move(result); });
  };
  load();
  ASSERT_TRUE(run(1, [&] { return got.has_value(); }));
  ASSERT_FALSE(got->ok());
  EXPECT_NE(got->error().message.find("hold"), std::string::npos) << got->error().message;
  EXPECT_EQ(cuts, 1);

  held->pages = 0;
  load();
  ASSERT_TRUE(run(0, [&] { return got.has_value(); }));
  ASSERT_TRUE(got->ok()) << got->error().message;
  EXPECT_EQ(got->value().second.size(), records + 1) << "the whole of it at the new head";
  EXPECT_GE(held->pages, 2) << "a load of one page proves nothing here";
}

TEST_F(DagdaSpaceTest, TheStoreLoadsAgainAtTheNewHeadAndEndsWithEveryRecord) {
  start();
  ASSERT_TRUE(run(1, [&] { return timers.pending() == 1; })) << "the cut load waits for the backoff";
  EXPECT_TRUE(store->list("").empty()) << "nothing of the part that was read";
  advance(milliseconds(1000));
  ASSERT_TRUE(run(0, [&] { return store->ready(); }));
  EXPECT_EQ(store->list("task/").size(), records);
  EXPECT_EQ(store->get("cut/0"), bytes_of("cut"));
  EXPECT_EQ(held->loads, 2);

  // Followed from there.
  ASSERT_NO_FATAL_FAILURE(commit({dagda::heads::RegisterOp::put("task/web/later", bytes_of("two"))}));
  EXPECT_TRUE(run(0, [&] { return store->get("task/web/later").has_value(); }));
  EXPECT_EQ(held->loads, 2);
}

TEST_F(DagdaSpaceTest, AWriteIsAnsweredByItsDeadlineWhenEveryLoadIsCut) {
  start();
  int answered = 0;
  std::string why;
  store->put("task/web/ours", bytes_of("ours"), store::Deadline(2500), io.get_executor(), [&](runtime::Result<store::Done> result) {
    ++answered;
    if (!result.ok()) why = result.error().message;
  });
  for (int load = 1; load <= 3; ++load) {
    ASSERT_TRUE(run(1, [&] { return held->loaded == load && held->committed == 1; })) << load;
    EXPECT_EQ(answered, 0) << "its deadline has not passed";
    EXPECT_FALSE(store->ready());
    if (load < 3) advance(milliseconds(1000));
  }
  advance(milliseconds(500));
  ASSERT_TRUE(run(0, [&] { return answered > 0; }));
  EXPECT_NE(why.find("not yet read back"), std::string::npos) << why;

  advance(milliseconds(500));
  ASSERT_TRUE(run(0, [&] { return store->ready(); }));
  EXPECT_EQ(store->get("task/web/ours"), bytes_of("ours")) << "it was written, as the answer said";
  EXPECT_EQ(answered, 1);
}

// An agent whose store is whole removes every task the store does not name, so an
// empty space that nobody has founded must not pass for one that holds nothing.
TEST(UnfoundedSpaceTest, AStoreIsWholeOnlyOnceAWriteHasFoundedItsSpace) {
  asio::io_context io;
  dagda::test::Cluster cluster;
  auto& node = cluster.add("a");
  cluster.start_all();
  ASSERT_TRUE(cluster.converged());
  store::DagdaSpace space(node.api(), call, quiet());
  dannan::test::SteppedTime time;
  test::Timers timers{time};
  store::DagdaStore::Options options;
  options.call = call;
  options.backoff = milliseconds(1000);
  options.after = [&](milliseconds delay, std::function<void()> fn) { timers.after(delay, std::move(fn)); };
  auto store = std::make_shared<store::DagdaStore>(space, io.get_executor(), quiet(), options);
  const auto run = [&](const std::function<bool()>& until) {
    return dagda::test::wait_until([&] {
      io.restart();
      io.poll();
      return until();
    });
  };
  store->start();
  EXPECT_TRUE(run([&] { return store->ready() || timers.pending() > 0; })) << "answered, or to be asked again";
  EXPECT_FALSE(store->ready()) << "nobody has founded the space";

  // The node's own status report is such a write, and does not wait for whole.
  store->put("node/a", bytes_of("here"), store::Deadline(60'000), io.get_executor(), [](runtime::Result<store::Done>) {});
  EXPECT_TRUE(run([&] { return space.current().generation > 1; })) << "the write founds it";
  time.advance(milliseconds(1000));
  timers.fire_due();
  EXPECT_TRUE(run([&] { return store->ready(); }));
  EXPECT_EQ(store->get("node/a"), bytes_of("here"));

  store->stop();
  io.restart();
  io.poll();
}

namespace {

// Three nodes, each a member to the others, with Louhi's space open on each and
// Dagda's own upkeep running, as on a deployed node: it is what brings a node
// back level with what it missed.
struct MajorityTest : ::testing::Test {
  dagda::test::Cluster cluster;
  dagda::test::ClusterNode& a = cluster.add("a");
  dagda::test::ClusterNode& b = cluster.add("b");
  dagda::test::ClusterNode& c = cluster.add("c");
  std::unique_ptr<store::DagdaSpace> on_a, on_b, on_c;

  void SetUp() override {
    for (auto& node : cluster.nodes()) node->options().maintenance.automatic = true;
    cluster.start_all();
    ASSERT_TRUE(cluster.converged());
    ASSERT_TRUE(dagda::test::wait_until([&] {
      for (auto& node : cluster.nodes())
        if (node->context().nodes().members().size() != 3) return false;
      return true;
    }));
    on_a = std::make_unique<store::DagdaSpace>(a.api(), call, quiet());
    on_b = std::make_unique<store::DagdaSpace>(b.api(), call, quiet());
    on_c = std::make_unique<store::DagdaSpace>(c.api(), call, quiet());
  }
  // Stopped, and seen to be by `observer`.
  void lose(dagda::test::ClusterNode& gone, dagda::test::ClusterNode& observer) {
    const auto id = gone.id();
    gone.stop();
    ASSERT_TRUE(cluster.dead_to(observer, id));
  }
  // Node a's write of `key`, made alone, and then `theirs`, made by the other two
  // without having seen it; ends with all three back and holding both.
  void write_apart(const std::string& key, const std::string& ours, store::Op theirs) {
    ASSERT_NO_FATAL_FAILURE(lose(c, a));
    ASSERT_NO_FATAL_FAILURE(lose(b, a));
    ASSERT_FALSE(put(*on_a, key, ours).ok()) << "it is on this node alone";
    a.stop();
    b.start();
    c.start();
    ASSERT_TRUE(dagda::test::wait_until([&] { return b.context().nodes().active().size() == 2; }));
    on_b = std::make_unique<store::DagdaSpace>(b.api(), call, quiet());
    on_c = std::make_unique<store::DagdaSpace>(c.api(), call, quiet());
    const auto done = commit(*on_b, std::move(theirs));
    ASSERT_TRUE(done.ok()) << done.error().message;
    apart = on_b->current();
    a.start();
    on_a = std::make_unique<store::DagdaSpace>(a.api(), call, quiet());
    for (auto* space : {on_a.get(), on_b.get(), on_c.get()})
      ASSERT_TRUE(dagda::test::wait_until([&] {
        const auto entry = entry_of(*space, key);
        return entry && entry->versions.size() == 2;
      }));
  }
  // The head at node b before it heard of node a's write.
  store::Head apart;
  runtime::Result<std::vector<store::Change>> changes(store::DagdaSpace& space, store::Head before) {
    using Changed = runtime::Result<std::vector<store::Change>>;
    std::promise<Changed> answered;
    auto answer = answered.get_future();
    space.changes(before, space.current(), call, cluster.io().context.get_executor(), [&answered](Changed result) { answered.set_value(std::move(result)); });
    return answer.get();
  }
  runtime::Result<store::Done> put(store::DagdaSpace& space, const std::string& key, const std::string& value) {
    return commit(space, store::Op{key, bytes_of(value), {}});
  }
  runtime::Result<store::Done> commit(store::DagdaSpace& space, store::Op op) {
    std::promise<runtime::Result<store::Done>> answered;
    auto answer = answered.get_future();
    space.commit({std::move(op)}, call, cluster.io().context.get_executor(),
                 [&answered](runtime::Result<store::Done> result) { answered.set_value(std::move(result)); });
    return answer.get();
  }
  // What `space`'s node holds of `key`.
  std::optional<store::Bytes> held(store::DagdaSpace& space, const std::string& key) {
    const auto entry = entry_of(space, key);
    return entry ? entry->value : std::nullopt;
  }
  std::optional<store::Entry> entry_of(store::DagdaSpace& space, const std::string& key) {
    using Loaded = runtime::Result<std::pair<store::Head, std::vector<store::Entry>>>;
    std::promise<Loaded> answered;
    auto answer = answered.get_future();
    space.load(std::nullopt, call, cluster.io().context.get_executor(), [&answered](Loaded result) { answered.set_value(std::move(result)); });
    const auto loaded = answer.get();
    if (!loaded.ok()) return std::nullopt;
    for (const auto& entry : loaded.value().second)
      if (entry.key == key) return entry;
    return std::nullopt;
  }
};

}  // namespace

namespace {

class Warnings final : public dannan::status::LogSink {
 public:
  std::vector<std::string> lines;
  bool enabled(dannan::status::LogLevel level) const noexcept override { return level == dannan::status::LogLevel::warn; }
  void write(dannan::status::LogLevel level, std::string_view, std::string_view message) override {
    if (enabled(level)) lines.emplace_back(message);
  }
};

}  // namespace

TEST_F(MajorityTest, AMemberNotHeardToReadTheFormIsNamedInTheLogAndTheAnswerUntilItIs) {
  const auto reads_form = [&](const dagda::heads::NodeId& id) {
    for (const auto& record : a.context().nodes().roster())
      if (record.id == id) return (record.advert_u64(dagda::heads::forms_advert).value_or(0) & dagda::heads::forms_keep_both) != 0;
    return false;
  };
  auto log = std::make_shared<Warnings>();
  // Node a started again, its space opened once it has heard both others.
  const auto restart = [&](bool c_reads) {
    on_a.reset();
    a.stop();
    a.start();
    ASSERT_TRUE(dagda::test::wait_until([&] { return a.context().nodes().active().size() == 3 && reads_form(b.id()) && reads_form(c.id()) == c_reads; }));
    log->lines.clear();
    on_a = std::make_unique<store::DagdaSpace>(a.api(), call, dannan::status::ScopedLogger(log, "test"));
  };
  const std::string name = dannan::identity::to_string(c.id());

  c.context().nodes().withdraw(dagda::heads::forms_advert);
  ASSERT_NO_FATAL_FAILURE(restart(false));
  EXPECT_EQ(log->lines.size(), 1u);
  const std::string warned = log->lines.empty() ? "" : log->lines[0];
  EXPECT_NE(warned.find(name), std::string::npos) << warned;
  EXPECT_EQ(warned.find(dannan::identity::to_string(b.id())), std::string::npos) << warned;
  const auto refused = put(*on_a, "task/web/early", "early");
  ASSERT_FALSE(refused.ok());
  EXPECT_EQ(refused.error().kind, runtime::Error::Kind::refused);
  EXPECT_NE(refused.error().message.find("nothing is written until"), std::string::npos) << refused.error().message;
  EXPECT_NE(refused.error().message.find(name), std::string::npos) << refused.error().message;

  c.context().nodes().advertise(dagda::heads::forms_advert, dannan::membership::u64_advert(dagda::heads::forms_keep_both));
  ASSERT_TRUE(dagda::test::wait_until([&] { return reads_form(c.id()); }));
  const auto done = put(*on_a, "task/web/early", "early");
  EXPECT_TRUE(done.ok()) << (done.ok() ? "" : done.error().message);
  ASSERT_NO_FATAL_FAILURE(restart(true));
  EXPECT_TRUE(log->lines.empty()) << log->lines[0];
}

TEST_F(MajorityTest, AWriteDoneWithOneOfThreeAwayOutlivesTheNodeThatTookIt) {
  ASSERT_NO_FATAL_FAILURE(lose(c, a));
  const auto done = put(*on_a, "task/web/two", "two");
  ASSERT_TRUE(done.ok()) << done.error().message;

  // The one node left has nobody to ask for it. Its view may follow the head it
  // confirmed a moment later, so this waits.
  ASSERT_NO_FATAL_FAILURE(lose(a, b));
  EXPECT_TRUE(dagda::test::wait_until([&] { return held(*on_b, "task/web/two") == bytes_of("two"); }));
}

TEST_F(MajorityTest, AWriteWithTwoOfThreeAwayIsNotDoneAndReachesThemWhenTheyAreBack) {
  ASSERT_NO_FATAL_FAILURE(lose(c, a));
  ASSERT_NO_FATAL_FAILURE(lose(b, a));
  const auto alone = put(*on_a, "task/web/alone", "alone");
  ASSERT_FALSE(alone.ok()) << "it is on this node alone";
  EXPECT_EQ(alone.error().kind, runtime::Error::Kind::timed_out) << "never that it was not written";
  EXPECT_EQ(held(*on_a, "task/web/alone"), bytes_of("alone")) << "kept, not yet safe";

  // With no second write.
  on_b.reset();
  b.start();
  on_b = std::make_unique<store::DagdaSpace>(b.api(), call, quiet());
  EXPECT_TRUE(dagda::test::wait_until([&] { return held(*on_b, "task/web/alone") == bytes_of("alone"); }));
}

// A member stopped in an orderly way is a member until it is retired, as a write's
// majority counts it (the maintainer, 2026-12-23).
TEST_F(MajorityTest, ANodeWhosePeersHaveStoppedIsNotCaughtUpAndNamesThem) {
  ASSERT_NO_FATAL_FAILURE(lose(c, a));
  ASSERT_NO_FATAL_FAILURE(lose(b, a));
  std::promise<runtime::Result<store::Head>> answered;
  auto answer = answered.get_future();
  on_a->caught_up(call, cluster.io().context.get_executor(), [&answered](runtime::Result<store::Head> got) { answered.set_value(std::move(got)); });
  const auto got = answer.get();
  ASSERT_FALSE(got.ok());
  for (const auto& id : {b.id(), c.id()}) EXPECT_NE(got.error().message.find(dannan::identity::to_string(id)), std::string::npos) << got.error().message;
}

// What the retire of a node from a running one rests on.
TEST_F(MajorityTest, TheNodeLeftWritesAgainOnceTheLostAreRetiredWhileItRuns) {
  const auto lost_b = b.id();
  const auto lost_c = c.id();
  ASSERT_NO_FATAL_FAILURE(lose(c, a));
  ASSERT_NO_FATAL_FAILURE(lose(b, a));
  ASSERT_FALSE(put(*on_a, "task/web/before", "before").ok());

  ASSERT_TRUE(a.context().nodes().retire(lost_b));
  EXPECT_FALSE(put(*on_a, "task/web/between", "between").ok()) << "one of two members";
  ASSERT_TRUE(a.context().nodes().retire(lost_c));
  const auto after = put(*on_a, "task/web/after", "after");
  EXPECT_TRUE(after.ok()) << (after.ok() ? "" : after.error().message);
}

TEST_F(MajorityTest, WritesThatHadNotSeenEachOtherAreBothKeptUntilOneCommitNamesThem) {
  const std::string key = "project/web";
  ASSERT_NO_FATAL_FAILURE(write_apart(key, "a's", {key, bytes_of("b's"), {}}));
  const auto entry = entry_of(*on_b, key);
  ASSERT_TRUE(entry);
  ASSERT_EQ(entry->versions.size(), 2u);
  EXPECT_EQ(entry->value, bytes_of("b's")) << "the later is read first";
  EXPECT_EQ(entry->versions[0].value, bytes_of("b's"));
  EXPECT_EQ(entry->versions[1].value, bytes_of("a's"));
  const auto elsewhere = entry_of(*on_a, key);
  ASSERT_TRUE(elsewhere);
  EXPECT_EQ(elsewhere->versions, entry->versions) << "named alike on every node";

  // The same versions by what changed as by a load.
  const auto changed = changes(*on_b, apart);
  ASSERT_TRUE(changed.ok()) << changed.error().message;
  ASSERT_EQ(changed.value().size(), 1u);
  EXPECT_EQ(changed.value()[0].after, entry->value);
  EXPECT_EQ(changed.value()[0].versions, entry->versions);

  const auto plain = put(*on_a, key, "blind");
  ASSERT_FALSE(plain.ok());
  EXPECT_EQ(plain.error().kind, runtime::Error::Kind::conflicted) << plain.error().message;
  const auto part = commit(*on_a, {key, bytes_of("chosen"), {entry->versions[0].token}});
  ASSERT_FALSE(part.ok());
  EXPECT_EQ(part.error().kind, runtime::Error::Kind::conflicted) << part.error().message;
  const auto settled = commit(*on_a, {key, bytes_of("chosen"), {entry->versions[1].token, entry->versions[0].token}});
  ASSERT_TRUE(settled.ok()) << settled.error().message;
  for (auto* space : {on_a.get(), on_b.get(), on_c.get()})
    EXPECT_TRUE(dagda::test::wait_until([&] {
      const auto now = entry_of(*space, key);
      return now && now->value == bytes_of("chosen") && now->versions.empty();
    }));
}

TEST_F(MajorityTest, ARemovalAboveALiveVersionIsLoadedAndFollowedAsUnsettled) {
  const std::string key = "project/web";
  ASSERT_TRUE(put(*on_a, key, "first").ok());
  for (auto* space : {on_b.get(), on_c.get()}) ASSERT_TRUE(dagda::test::wait_until([&] { return held(*space, key) == bytes_of("first"); }));
  ASSERT_NO_FATAL_FAILURE(write_apart(key, "a's", {key, std::nullopt, {}}));
  const auto entry = entry_of(*on_b, key);
  ASSERT_TRUE(entry) << "a store that loads here must not take the key for absent";
  ASSERT_EQ(entry->versions.size(), 2u);
  EXPECT_FALSE(entry->value);
  EXPECT_FALSE(entry->versions[0].value);
  EXPECT_EQ(entry->versions[1].value, bytes_of("a's"));

  const auto changed = changes(*on_b, apart);
  ASSERT_TRUE(changed.ok()) << changed.error().message;
  ASSERT_EQ(changed.value().size(), 1u);
  EXPECT_FALSE(changed.value()[0].after);
  EXPECT_EQ(changed.value()[0].versions, entry->versions);
}

// Dagda's evidence for a commit that settled so, its flags agreeing as Dagda's do.
static dagda::RegisterEvidence settled(dagda::MutationSettled how) {
  dagda::RegisterEvidence evidence;
  evidence.mutation.settled = how;
  evidence.mutation.finished = how == dagda::MutationSettled::finished;
  evidence.mutation.stopped = how == dagda::MutationSettled::stopped;
  evidence.mutation.short_of_majority = how == dagda::MutationSettled::short_of_majority;
  if (!evidence.mutation.finished) evidence.mutation.why = "Dagda's reason";
  return evidence;
}

TEST(CommitAnswerTest, FinishedIsDone) { EXPECT_TRUE(store::commit_answer(settled(dagda::MutationSettled::finished)).ok()); }

TEST(CommitAnswerTest, RefusedWithNoKeyInConflictIsRefusedAndSaysWhy) {
  const auto answer = store::commit_answer(settled(dagda::MutationSettled::refused));
  ASSERT_FALSE(answer.ok());
  EXPECT_EQ(answer.error().kind, runtime::Error::Kind::refused);
  EXPECT_NE(answer.error().message.find("Dagda's reason"), std::string::npos) << answer.error().message;
}

// Louhi's plain write names no condition, so a key named is one that is unsettled,
// or no longer holds what a settling write read.
TEST(CommitAnswerTest, RefusedOverAKeyIsConflictedAndNamesIt) {
  auto evidence = settled(dagda::MutationSettled::refused);
  evidence.conflict = "task/web/1";
  const auto answer = store::commit_answer(evidence);
  ASSERT_FALSE(answer.ok());
  EXPECT_EQ(answer.error().kind, runtime::Error::Kind::conflicted);
  EXPECT_NE(answer.error().message.find("task/web/1"), std::string::npos) << answer.error().message;
}

// The names come from Dagda's list of them, not from its reason.
TEST(CommitAnswerTest, RefusedForMembersNotHeardNamesEach) {
  auto evidence = settled(dagda::MutationSettled::refused);
  dagda::heads::NodeId one, two;
  one.bytes.fill(0x11);
  two.bytes.fill(0x22);
  evidence.form_not_read = {one, two};
  const auto answer = store::commit_answer(evidence);
  ASSERT_FALSE(answer.ok());
  EXPECT_EQ(answer.error().kind, runtime::Error::Kind::refused);
  for (const auto& id : {one, two}) EXPECT_NE(answer.error().message.find(dannan::identity::to_string(id)), std::string::npos) << answer.error().message;
}

TEST(CommitAnswerTest, OneThatMayLandStandsShortOrWasStoppedIsNeverCalledRefused) {
  for (const auto how : {dagda::MutationSettled::may_land, dagda::MutationSettled::short_of_majority, dagda::MutationSettled::stopped}) {
    auto evidence = settled(how);
    // A key named beside it does not make it refused: `settled` alone decides.
    evidence.conflict = "task/web/1";
    const auto answer = store::commit_answer(evidence);
    ASSERT_FALSE(answer.ok()) << static_cast<int>(how);
    EXPECT_EQ(answer.error().kind, runtime::Error::Kind::timed_out) << static_cast<int>(how);
    EXPECT_NE(answer.error().message.find("Dagda's reason"), std::string::npos) << answer.error().message;
  }
}

TEST(CommitAnswerTest, AValueThisBuildDoesNotKnowIsNeverCalledRefused) {
  const auto answer = store::commit_answer(settled(static_cast<dagda::MutationSettled>(200)));
  ASSERT_FALSE(answer.ok());
  EXPECT_EQ(answer.error().kind, runtime::Error::Kind::timed_out);
}

TEST(CaughtUpAnswerTest, CaughtUpIsTheHeadItCovered) {
  dagda::CaughtUp answer;
  answer.finished = answer.caught_up = true;
  answer.at.generation = 7;
  const auto got = store::caught_up_answer(answer);
  ASSERT_TRUE(got.ok()) << got.error().message;
  EXPECT_EQ(got.value().generation, 7u);
}

// Dagda calls a space that nobody has founded caught up, at generation 1.
TEST(CaughtUpAnswerTest, CaughtUpOnASpaceNobodyHasFoundedIsNotCaughtUp) {
  for (const uint64_t generation : {0, 1}) {
    dagda::CaughtUp answer;
    answer.finished = answer.caught_up = true;
    answer.at.generation = generation;
    const auto got = store::caught_up_answer(answer);
    ASSERT_FALSE(got.ok()) << generation;
    EXPECT_EQ(got.error().kind, runtime::Error::Kind::unavailable);
    EXPECT_NE(got.error().message.find("founded"), std::string::npos) << got.error().message;
  }
  dagda::CaughtUp founded;
  founded.finished = founded.caught_up = true;
  founded.at.generation = 2;
  EXPECT_TRUE(store::caught_up_answer(founded).ok());
}

TEST(CaughtUpAnswerTest, UnfinishedSaysWhy) {
  dagda::CaughtUp answer;
  answer.finished = false;
  answer.why = "Dagda's reason";
  const auto got = store::caught_up_answer(answer);
  ASSERT_FALSE(got.ok());
  EXPECT_NE(got.error().message.find("Dagda's reason"), std::string::npos) << got.error().message;
}

TEST(CaughtUpAnswerTest, NotCaughtUpNamesEachMemberNotHeard) {
  dagda::CaughtUp answer;
  answer.finished = true;
  answer.caught_up = false;
  dagda::heads::NodeId one, two;
  one.bytes.fill(0x11);
  two.bytes.fill(0x22);
  answer.unheard = {one, two};
  const auto got = store::caught_up_answer(answer);
  ASSERT_FALSE(got.ok());
  EXPECT_EQ(got.error().kind, runtime::Error::Kind::unavailable);
  for (const auto& id : {one, two}) EXPECT_NE(got.error().message.find(dannan::identity::to_string(id)), std::string::npos) << got.error().message;
}
