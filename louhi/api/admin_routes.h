//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <boost/json/object.hpp>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "dannan/admin/api.h"
#include "dannan/admin/lists.h"
#include "dannan/contract/thread_safety.h"
#include "dannan/contract/time_source.h"
#include "dannan/crypto/ports.h"
#include "dannan/status/log.h"
#include "louhi/model/records.h"
#include "louhi/store/store.h"

// Louhi's routes under /api/v1, on Dannan's admin kit, as the admin contract
// has them (Tir Admin's docs/admin-api.md). The kit signs a request in, checks
// the route's scope, and shapes errors and pages; what is here is what a
// project and a quota are.
//
// A project's routes are added at projects_scope (admin_auth.h) and demand the
// project's own scope first, so a caller without it is refused alike whether or
// not the project exists.
//
// Reads are of this node's copy of the store, and If-Match is judged against
// it. While a change to a record is being written here, another to the same
// record on this node is refused as busy: both would match the version neither
// has replaced yet. Two nodes changing one at once is the store's to keep both
// of: such a record is shown as its first version that can be read, with a
// `conflict` member that holds every version and a token naming that exact set.
// It is changed only by a PUT whose body names the token as `settles`; any other
// is 409 louhi.conflicted with the same member in the error's evidence.
namespace louhi::api {

class AdminRoutes {
 public:
  // The store, the clock and the hash (the ETags') outlive this, and this
  // outlives the admin Api it adds to and every call that Api was given.
  AdminRoutes(store::Store& store, const dannan::contract::WallClock& wall, const dannan::crypto::Hash& etags, store::Executor executor,
              dannan::status::ScopedLogger logger, store::Deadline write_deadline = store::Deadline(10'000));

  // Once, before the Api is installed.
  void add(dannan::admin::Api& api);

 private:
  using Call = std::shared_ptr<dannan::admin::Call>;
  // Names a record as being changed here for as long as it is held.
  using Changing = std::shared_ptr<void>;

  void make_project(const Call& call);
  void list_projects(const Call& call);
  void get_project(const Call& call);
  void put_project(const Call& call);
  void get_quota(const Call& call);
  void put_quota(const Call& call);
  void list_unsettled(const Call& call);

  // How a kind of record is shown from its bytes. Throws DecodeError.
  using Shower = boost::json::object (*)(const store::Bytes&);
  // A record as this node holds it, and its versions where it is unsettled.
  template <typename Record>
  struct Held {
    std::optional<Record> record;
    std::vector<store::Version> versions;
  };
  struct Unsettled {
    std::string key;
    std::string kind;
    size_t versions = 0;
    std::string token;
  };
  static dannan::admin::ListSpec<Unsettled> unsettled_list();
  static dannan::admin::ListSpec<model::Project> project_list();

  // Runs a handler's work: a body that is not valid is 400, anything else that
  // throws is logged and 500.
  void guarded(const Call& call, const std::function<void()>& work);
  // The path's project when the caller holds `louhi:<project>:read`; none when
  // the call was refused, already answered.
  std::optional<std::string> readable(const Call& call) const;
  // None when another change to `key` is being written here, already answered.
  Changing change(const Call& call, const std::string& key);
  // Whether a change that names `settles`, or nothing, may replace `versions`;
  // otherwise the call was refused, already answered.
  bool settling(const Call& call, const std::vector<store::Version>& versions, const std::optional<std::string>& settles, Shower shower) const;
  // Writes over `versions`, none where the record is settled, then answers
  // `status` with `shown` and its ETag. `changing` is let go once the store has
  // answered.
  void write(const Call& call, Changing changing, const std::string& key, const std::vector<store::Version>& versions, store::Bytes value,
             dannan::http::Status status, boost::json::object shown, Shower shower);
  void refuse_conflicted(const Call& call, const std::vector<store::Version>& versions, Shower shower) const;
  // Names exactly these versions, in whatever order they are held.
  std::string token(const std::vector<store::Version>& versions) const;
  // `shown` with its `conflict` member, where there are versions.
  boost::json::object with_conflict(boost::json::object shown, const std::vector<store::Version>& versions, Shower shower) const;
  boost::json::object conflict(const std::vector<store::Version>& versions, Shower shower) const;
  void show(const Call& call, dannan::http::Status status, const boost::json::object& shown) const;
  std::string etag(const boost::json::object& shown) const;

  template <typename Record>
  Held<Record> held(const std::string& key, Record (*decode)(std::span<const uint8_t>)) const;
  Held<model::Project> project(const std::string& name) const;
  // The project's, or one that allows nothing where none is set: what a
  // project without one may run.
  Held<model::Quota> quota(const std::string& name) const;

  store::Store& _store;
  const dannan::contract::WallClock& _wall;
  const dannan::crypto::Hash& _etags;
  const store::Executor _executor;
  const dannan::status::ScopedLogger _logger;
  const store::Deadline _write_deadline;
  const dannan::admin::ListSpec<model::Project> _projects;
  const dannan::admin::ListSpec<Unsettled> _unsettled;

  dannan::contract::Mutex _mutex;
  // The keys being written here.
  std::set<std::string> _changing DANNAN_GUARDED_BY(_mutex);
};

}  // namespace louhi::api
