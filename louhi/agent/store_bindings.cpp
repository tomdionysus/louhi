//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/agent/store_bindings.h"

#include "louhi/model/keys.h"
#include "louhi/store/replace.h"
#include "louhi/store/tasks.h"

namespace louhi::agent {

StoreDesired::StoreDesired(const store::Store& store, model::NodeId self, dannan::status::ScopedLogger logger)
    : _store(store), _self(self), _logger(std::move(logger)) {}

bool StoreDesired::ready() const { return _store.ready(); }

std::vector<Assignment> StoreDesired::assignments() const {
  std::vector<Assignment> out;
  const auto skipped = [this](const std::string& key, const std::string& why) { _logger.warn("skipping record " + key + ": " + why); };
  for (auto& [key, task] : store::read_tasks(_store, "", skipped)) {
    if (task.node != _self) continue;
    const auto definition_bytes = _store.get(model::task_definition_key(task.project, task.family, task.revision));
    const std::string revision = "revision " + task.family + ":" + std::to_string(task.revision);
    Assignment assignment;
    if (!definition_bytes) {
      assignment.withheld = revision + " is not in the store";
    } else if (task.definition_digest && *task.definition_digest != model::definition_digest(*definition_bytes)) {
      assignment.withheld = revision + " in the store is not the one this task was made from";
    } else {
      try {
        assignment.definition = model::decode_task_definition(*definition_bytes);
      } catch (const model::DecodeError& bad) {
        assignment.withheld = revision + " does not decode: " + bad.what();
      }
    }
    // A task that names a digest is still placed here without its definition:
    // left out, what runs of it would be removed as an orphan.
    if (!assignment.withheld.empty() && !task.definition_digest) {
      _logger.warn("skipping task " + model::to_string(task.id) + ": " + assignment.withheld);
      continue;
    }
    model::TaskStatus probe;
    probe.task = task.id;
    probe.node = _self;
    const std::string status_key = model::key(probe);
    std::vector<store::Version> reports = _store.versions(status_key);
    assignment.status_unsettled = !reports.empty();
    if (reports.empty()) reports.push_back({_store.get(status_key), {}});
    for (const auto& report : reports) {
      if (!report.value) continue;
      // A report that does not decode is as none: the agent reports afresh.
      try {
        auto status = model::decode_task_status(*report.value);
        if (!assignment.status || status.sequence > assignment.status->sequence) assignment.status = std::move(status);
      } catch (const model::DecodeError& bad) {
        _logger.warn("task " + model::to_string(task.id) + ": this node's status of it does not decode: " + bad.what());
      }
    }
    assignment.task = std::move(task);
    out.push_back(std::move(assignment));
  }
  return out;
}

StoreReports::StoreReports(store::Store& store, store::Executor executor, dannan::status::ScopedLogger logger, store::Deadline deadline)
    : _store(store), _executor(std::move(executor)), _logger(std::move(logger)), _deadline(deadline) {}

void StoreReports::report(const model::TaskStatus& status) {
  const std::string key = model::key(status);
  store::replace(_store, key, model::encode(status), _deadline, _executor, [logger = _logger, key](runtime::Result<runtime::Done> written) {
    if (!written.ok()) logger.warn("writing " + key + ": " + written.error().message);
  });
}

}  // namespace louhi::agent
