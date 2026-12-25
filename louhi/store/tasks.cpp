//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/store/tasks.h"

#include <map>
#include <set>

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

// Every value `key` holds, those kept aside included.
std::vector<Bytes> values_of(const Store& store, const std::string& key) {
  std::vector<Bytes> out;
  const auto versions = store.versions(key);
  for (const auto& version : versions)
    if (version.value) out.push_back(*version.value);
  if (!versions.empty()) return out;
  if (auto bytes = store.get(key)) out.push_back(std::move(*bytes));
  return out;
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

std::optional<model::TaskStatus> read_status_on_its_node(const Store& store, const model::Task& task, const Skipped& skipped) {
  if (!task.node) return std::nullopt;
  model::TaskStatus probe;
  probe.task = task.id;
  probe.node = *task.node;
  const std::string key = model::key(probe);
  const auto bytes = store.get(key);
  if (!bytes) return std::nullopt;
  try {
    return model::decode_task_status(*bytes);
  } catch (const model::DecodeError& bad) {
    if (skipped) skipped(key, bad.what());
    return std::nullopt;
  }
}

DefinitionRead read_definition(const Store& store, const model::Task& task) {
  const std::string revision = "revision " + task.family + ":" + std::to_string(task.revision);
  const auto read = [&revision](const Bytes& bytes) -> DefinitionRead {
    try {
      return {model::decode_task_definition(bytes), ""};
    } catch (const model::DecodeError& bad) {
      return {std::nullopt, revision + " does not decode: " + bad.what()};
    }
  };
  const DefinitionRead absent{std::nullopt, revision + " is not in the store"};
  const std::string own_key = model::task_definition_key(task.project, task.family, task.revision);
  if (!task.definition_digest) {
    const auto bytes = store.get(own_key);
    return bytes ? read(*bytes) : absent;
  }

  const auto held = values_of(store, own_key);
  for (const auto& bytes : held)
    if (model::definition_digest(bytes) == *task.definition_digest) return read(bytes);

  const std::string family = model::task_definitions_prefix(task.project, task.family);
  std::set<std::string> others;
  for (const auto& entry : store.list(family)) others.insert(entry.first);
  // A key whose first version is a removal is not listed.
  for (auto& key : store.unsettled(family)) others.insert(std::move(key));
  others.erase(own_key);
  for (const auto& key : others) {
    for (const auto& bytes : values_of(store, key)) {
      try {
        auto definition = model::decode_task_definition(bytes);
        definition.revision = task.revision;
        if (model::definition_digest(model::encode(definition)) == *task.definition_digest) return {std::move(definition), ""};
      } catch (const model::DecodeError&) {
        // Another revision's damage is not this task's.
      }
    }
  }
  if (held.empty()) return absent;
  return {std::nullopt, revision + " in the store is not the one this task was made from"};
}

std::pair<std::string, Bytes> stop_record(const model::TaskStop& stop) { return {model::key(stop), model::encode(stop)}; }

}  // namespace louhi::store
