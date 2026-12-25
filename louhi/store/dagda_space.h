//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "dagda/context.h"
#include "dagda/domain/domain.h"
#include "dannan/identity/cluster_key.h"
#include "dannan/status/log.h"
#include "louhi/store/register_space.h"

// The register space on Dagda (store/register_space.h): Dagda's
// Context::registers() and heads() for Louhi's records space, opened with HLC
// stamps, tombstones never (TODO/2026-11-23-dagda-store.md), and a write done only
// once a majority of the cluster's agreed members hold it, those away counted.
// Built with LOUHI_BUILD_DAGDA only.
namespace louhi::store {

// The records space's name in Louhi's domain.
inline constexpr std::string_view records_space = "louhi/records";

// Louhi's Dagda domain: its id the first sixteen bytes of
// SHA-256("louhi/domain/v1"), as Dagda fixes v1's; named "louhi"; this node a
// member. Waits on nothing.
dagda::domain::Domain louhi_domain();
// The domain's key: 32 bytes of `cluster` under "louhi/storage/v1". `cluster` is
// the key file loaded as version 1 (SHA-256 and HKDF-SHA256), so records
// written before Dannan 0.15.0 still open.
std::shared_ptr<const dagda::domain::StorageKey> louhi_storage_key(const dannan::identity::ClusterKey& cluster);

// What a commit's evidence is to Louhi's caller, by `mutation.settled` alone:
// done; refused, nothing having been written, naming the members not heard to
// read the space's form when that is why; conflicted when it was over what a
// key holds; or timed out, for one that may yet land or stands short of
// its majority. Waits on nothing.
runtime::Result<Done> commit_answer(const dagda::RegisterEvidence& evidence);

// What Dagda's caught-up answer is to Louhi's caller: the head it covered, or
// unavailable, naming the members not heard. Waits on nothing.
runtime::Result<Head> caught_up_answer(const dagda::CaughtUp& answer);

// Every version of a key as Dagda reads it, the greatest first; empty for a key
// that holds one. Waits on nothing.
std::vector<Version> versions_of(const dagda::heads::Register& read);

class DagdaSpace final : public RegisterSpace {
 public:
  // Opens or joins the records space on `context`, waiting at most
  // `deadline`. Throws std::runtime_error, saying why, when it cannot: a head
  // recording other options included. A space not yet founded opens while some
  // members have not said that they read its form; `logger` warns with their
  // names, and every commit is refused until each is heard or retired.
  DagdaSpace(dagda::Context& context, Deadline deadline, dannan::status::ScopedLogger logger);

  Head current() const override;
  void load(std::optional<Head> at, Deadline deadline, Executor executor, Completion<std::pair<Head, std::vector<Entry>>> done) override;
  void changes(Head before, Head after, Deadline deadline, Executor executor, Completion<std::vector<Change>> done) override;
  void commit(std::vector<Op> ops, Deadline deadline, Executor executor, Completion<Done> done) override;
  void caught_up(Deadline deadline, Executor executor, Completion<Head> done) override;
  uint64_t watch(Executor executor, std::function<void(Head before, Head after)> moved) override;
  void unwatch(uint64_t id) override;

 private:
  dagda::Context& _context;
  const dannan::status::ScopedLogger _logger;
  const dagda::heads::SpaceId _space;
};

}  // namespace louhi::store
