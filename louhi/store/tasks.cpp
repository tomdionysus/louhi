//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/store/tasks.h"

#include <map>

#include "louhi/model/codec.h"
#include "louhi/model/keys.h"

namespace louhi::store {

namespace {

// The stop under `key`'s bytes, or a stop standing in for one that does not
// decode.
model::TaskStop stop_of(const Bytes& bytes, const model::TaskId& task, const std::string& project) {
  try {
    return model::decode_task_stop(bytes);
  } catch (const model::DecodeError&) {
    model::TaskStop stop;
    stop.task = task;
    stop.project = project;
    stop.reason = "stopped (its stop record does not decode)";
    return stop;
  }
}

}  // namespace

std::optional<model::Task> read_task(const Store& store, const std::string& project, const model::TaskId& id) {
  model::Task probe;
  probe.id = id;
  probe.project = project;
  const auto bytes = store.get(model::key(probe));
  if (!bytes) return std::nullopt;
  auto task = model::decode_task(*bytes);
  model::TaskStop stop_probe;
  stop_probe.task = id;
  stop_probe.project = project;
  std::optional<model::TaskStop> stop;
  if (const auto stop_bytes = store.get(model::key(stop_probe))) stop = stop_of(*stop_bytes, id, project);
  return model::with_stop(std::move(task), stop);
}

std::vector<std::pair<std::string, model::Task>> read_tasks(const Store& store, std::string_view project, const Skipped& skipped) {
  // The stops first, by their task's id; one listing, not a read per task.
  std::map<std::string, Bytes> stops;
  const std::string stops_prefix = model::task_stops_prefix(project);
  for (auto& [key, bytes] : store.list(stops_prefix)) stops.emplace(key.substr(key.rfind('/') + 1), std::move(bytes));

  std::vector<std::pair<std::string, model::Task>> out;
  for (const auto& [key, bytes] : store.list(model::tasks_prefix(project))) {
    model::Task task;
    try {
      task = model::decode_task(bytes);
    } catch (const model::DecodeError& bad) {
      if (skipped) skipped(key, bad.what());
      continue;
    }
    std::optional<model::TaskStop> stop;
    if (const auto found = stops.find(model::to_string(task.id)); found != stops.end()) stop = stop_of(found->second, task.id, task.project);
    out.emplace_back(key, model::with_stop(std::move(task), stop));
  }
  return out;
}

std::pair<std::string, Bytes> stop_record(const model::TaskStop& stop) { return {model::key(stop), model::encode(stop)}; }

}  // namespace louhi::store
