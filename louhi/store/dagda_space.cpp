//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/store/dagda_space.h"

#include <algorithm>
#include <boost/asio/post.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "dannan/identity/crypto.h"
#include "dannan/identity/node_id.h"

namespace louhi::store {

namespace asio = boost::asio;
namespace heads = dagda::heads;
using runtime::Error;

namespace {

// Registers asked for in one page.
constexpr size_t page_operations = 1000;

std::span<const uint8_t> bytes_of(std::string_view text) { return {reinterpret_cast<const uint8_t*>(text.data()), text.size()}; }

Head head_of(uint64_t generation, const dannan::identity::Hash256& hash) {
  Head head;
  head.generation = generation;
  head.hash = hash.bytes;
  return head;
}

heads::HeadIdentity identity_of(const Head& head) {
  heads::HeadIdentity identity;
  identity.generation = head.generation;
  identity.hash.bytes = head.hash;
  return identity;
}

// What a register reads as: a removal has no value.
std::optional<Bytes> value_of(const heads::Register& read) { return read.tombstone ? std::nullopt : std::optional<Bytes>(read.value); }

heads::RegisterExpect expected_by(const Op& op) {
  if (op.settles.empty()) return heads::RegisterExpect::any();
  std::vector<heads::RegisterToken> tokens(op.settles.size());
  for (size_t i = 0; i < tokens.size(); ++i) tokens[i].bytes = op.settles[i];
  return heads::RegisterExpect::settling(std::move(tokens));
}

template <class T>
void complete(const Executor& executor, Completion<T> done, runtime::Result<T> result) {
  asio::post(executor, [done = std::move(done), result = std::move(result)]() mutable { done(std::move(result)); });
}

std::string names(const std::vector<heads::NodeId>& members) {
  std::string out;
  for (const auto& member : members) out += " " + dannan::identity::to_string(member);
  return out;
}

// Dagda refuses to found the space while these members have not said that they
// read its form.
std::string not_heard(const std::vector<heads::NodeId>& members) {
  return "nothing is written until these nodes say that they read the records' form:" + names(members) + "; upgrade and start each, or retire it";
}

heads::SpaceId open_records(dagda::Context& context, Deadline deadline, const dannan::status::ScopedLogger& logger) {
  auto options = dagda::Context::Registers::defaults();
  // A removed record is never revived by a peer's older write.
  options.form.tombstones = heads::TombstonePolicy::never();
  // Done means that the record outlives this node.
  options.majority = true;
  const auto opened = context.registers().open(std::string(records_space), options, deadline);
  if (!opened.opened) throw std::runtime_error("opening Louhi's records space: " + opened.why);
  if (!opened.form_not_read.empty()) logger.warn(not_heard(opened.form_not_read));
  return opened.space;
}

}  // namespace

dagda::domain::Domain louhi_domain() {
  const auto digest = dannan::identity::sha256(bytes_of("louhi/domain/v1"));
  dagda::domain::Domain domain;
  std::copy_n(digest.bytes.begin(), domain.id.bytes.size(), domain.id.bytes.begin());
  domain.name = "louhi";
  domain.role = dagda::domain::Role::member;
  return domain;
}

std::shared_ptr<const dagda::domain::StorageKey> louhi_storage_key(const dannan::identity::ClusterKey& cluster) {
  return std::make_shared<const dagda::domain::StorageKey>(cluster.derive("louhi/storage/v1", 32));
}

runtime::Result<Done> commit_answer(const dagda::RegisterEvidence& evidence) {
  // `settled` alone decides; a key named beside it only says where.
  const auto how = evidence.mutation.settled;
  if (how == dagda::MutationSettled::finished) return Done{};
  if (how == dagda::MutationSettled::refused && !evidence.form_not_read.empty()) return Error{Error::Kind::refused, not_heard(evidence.form_not_read)};
  const std::string what = evidence.conflict ? "writing " + *evidence.conflict : "writing the records";
  // Only a refusal says that nothing was written. Any other answer, one this
  // build does not know included, may yet land or stands on fewer than asked.
  // A refusal names a key only when it holds other versions than the write allows.
  const auto refused = evidence.conflict ? Error::Kind::conflicted : Error::Kind::refused;
  return Error{how == dagda::MutationSettled::refused ? refused : Error::Kind::timed_out, what + ": " + evidence.mutation.why};
}

runtime::Result<Head> caught_up_answer(const dagda::CaughtUp& answer) {
  if (!answer.finished) return Error{Error::Kind::unavailable, "asking whether the records are caught up: " + answer.why};
  // A space nobody has founded stands at generation 1 and is caught up with
  // nothing: empty for want of a first write, not known to hold no record.
  if (answer.caught_up && answer.at.generation <= 1) return Error{Error::Kind::unavailable, "nobody has founded the records space yet"};
  if (answer.caught_up) return head_of(answer.at.generation, answer.at.hash);
  std::string why = "behind on " + std::to_string(answer.behind.size()) + " of the peers' heads";
  if (!answer.unheard.empty()) why += ", nodes not heard:" + names(answer.unheard);
  return Error{Error::Kind::unavailable, std::move(why)};
}

std::vector<Version> versions_of(const heads::Register& read) {
  std::vector<Version> out;
  if (read.siblings.empty()) return out;
  const auto tokens = heads::RegisterMap::tokens(read);
  out.push_back({value_of(read), tokens.at(0).bytes});
  for (size_t i = 0; i < read.siblings.size(); ++i) out.push_back({value_of(read.siblings[i]), tokens.at(i + 1).bytes});
  return out;
}

DagdaSpace::DagdaSpace(dagda::Context& context, Deadline deadline, dannan::status::ScopedLogger logger)
    : _context(context), _logger(std::move(logger)), _space(open_records(context, deadline, _logger)) {}

Head DagdaSpace::current() const {
  const auto read = _context.heads().current(_space);
  if (!read.view) return {};
  return head_of(read.view->generation, read.view->hash);
}

void DagdaSpace::load(std::optional<Head> at, Deadline deadline, Executor executor, Completion<std::pair<Head, std::vector<Entry>>> done) {
  // With no head given the first page is at the current view and names its head;
  // the rest are read at that head, so the records are one state while the space moves.
  struct Walk {
    std::optional<heads::HeadIdentity> at;
    std::vector<Entry> entries;
  };
  auto walk = std::make_shared<Walk>();
  if (at) walk->at = identity_of(*at);
  auto step = std::make_shared<std::function<void(dannan::sched::Cursor<std::string>)>>();
  *step = [this, walk, step, deadline, executor, done = std::move(done)](dannan::sched::Cursor<std::string> from) mutable {
    auto page = [walk, step, done](dagda::RegisterList listed) mutable {
      if (!listed.finished) {
        *step = nullptr;
        return done(Error{Error::Kind::unavailable, "listing the records: " + listed.why});
      }
      if (!walk->at) walk->at = listed.at;
      for (auto& [key, register_] : listed.page.items) walk->entries.push_back({key, value_of(register_), versions_of(register_)});
      if (!listed.page.complete()) return (*step)(listed.page.next);
      auto finished = std::move(done);
      *step = nullptr;
      finished(std::make_pair(head_of(walk->at->generation, walk->at->hash), std::move(walk->entries)));
    };
    if (walk->at)
      _context.registers().list_at(_space, *walk->at, "", from, page_operations, deadline, executor, std::move(page));
    else
      _context.registers().list(_space, "", from, page_operations, deadline, executor, std::move(page));
  };
  (*step)({});
}

void DagdaSpace::changes(Head before, Head after, Deadline deadline, Executor executor, Completion<std::vector<Change>> done) {
  auto found = std::make_shared<std::vector<Change>>();
  auto step = std::make_shared<std::function<void(dannan::sched::Cursor<std::string>)>>();
  *step = [this, found, step, before, after, deadline, executor, done = std::move(done)](dannan::sched::Cursor<std::string> from) mutable {
    _context.registers().changed(_space, identity_of(before), identity_of(after), "", from, page_operations, deadline, executor,
                                 [found, step, done](dagda::RegisterChanges changed) mutable {
                                   if (!changed.finished) {
                                     *step = nullptr;
                                     return done(Error{Error::Kind::unavailable, "reading what changed: " + changed.why});
                                   }
                                   for (auto& change : changed.page.items) {
                                     if (change.after)
                                       found->push_back({change.key, value_of(*change.after), versions_of(*change.after)});
                                     else
                                       found->push_back({change.key, std::nullopt, {}});
                                   }
                                   if (!changed.page.complete()) return (*step)(changed.page.next);
                                   auto finished = std::move(done);
                                   *step = nullptr;
                                   finished(std::move(*found));
                                 });
  };
  (*step)({});
}

void DagdaSpace::commit(std::vector<Op> ops, Deadline deadline, Executor executor, Completion<Done> done) {
  std::vector<heads::RegisterOp> writes;
  try {
    for (auto& op : ops) {
      auto expected = expected_by(op);
      writes.push_back(op.value ? heads::RegisterOp::put(std::move(op.key), std::move(*op.value), {}, {}, std::move(expected))
                                : heads::RegisterOp::remove(std::move(op.key), std::move(expected)));
    }
  } catch (const std::invalid_argument& refused) {
    // Past the register map's bounds (a value over 64 KiB): refused unsent.
    return complete<Done>(executor, std::move(done), Error{Error::Kind::refused, refused.what()});
  }
  _context.registers().commit(_space, std::move(writes), deadline, executor,
                              [done = std::move(done)](dagda::RegisterEvidence evidence) { done(commit_answer(evidence)); });
}

void DagdaSpace::caught_up(Deadline deadline, Executor executor, Completion<Head> done) {
  _context.heads().caught_up(_space, heads::Freshness::fresh, deadline, executor,
                             [done = std::move(done)](dagda::CaughtUp answer) { done(caught_up_answer(answer)); });
}

uint64_t DagdaSpace::watch(Executor executor, std::function<void(Head before, Head after)> moved) {
  const auto watch = _context.heads().watch(_space, std::move(executor), [moved = std::move(moved)](heads::HeadMoved move) {
    moved(head_of(move.before.generation, move.before.hash), head_of(move.after.generation, move.after.hash));
  });
  if (!watch.watching) throw std::runtime_error("watching the records space: " + watch.why);
  return watch.token;
}

void DagdaSpace::unwatch(uint64_t id) { _context.heads().unwatch(_space, id); }

}  // namespace louhi::store
