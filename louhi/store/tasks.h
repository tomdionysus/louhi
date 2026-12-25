//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "louhi/model/records.h"
#include "louhi/store/store.h"

// A task as wanted: its record (task/<project>/<id>) with its stop
// (taskstop/<project>/<id>) applied, the one way every reader takes tasks, so
// a stop absorbs whatever order the writes of a task arrive in (records.h,
// TaskStop). Reads of this node's copy; they wait on nothing.
namespace louhi::store {

// Told of each record skipped, by key, and why.
using Skipped = std::function<void(const std::string& key, const std::string& why)>;

// The task, or nothing when it has no record. Throws model::DecodeError for a
// record that does not decode. A stop that does not decode still stops it:
// absorbing is the safe side.
std::optional<model::Task> read_task(const Store& store, const std::string& project, const model::TaskId& id);

// Every task of `project` ("" for every project's), in key order, each with
// its stop applied; a record that does not decode is skipped and told.
std::vector<std::pair<std::string, model::Task>> read_tasks(const Store& store, std::string_view project, const Skipped& skipped);

// `task`'s status as the node it is placed on last reported it; nothing where
// it is not placed, has not been reported, or the report does not decode, which
// is told.
std::optional<model::TaskStatus> read_status_on_its_node(const Store& store, const model::Task& task, const Skipped& skipped);

// A task's definition, or why there is none.
struct DefinitionRead {
  std::optional<model::TaskDefinition> definition;
  // Empty where there is a definition.
  std::string why;
};

// The definition `task` was made from, as it stood at the task's revision. A
// task that names its definition's digest gets that one and no other: from the
// versions of its revision, or, where settling them moved it, from another
// revision of the family. A task that names none is read by its revision alone.
DefinitionRead read_definition(const Store& store, const model::Task& task);

// What a stop writes: the stop's key and bytes for `task`.
std::pair<std::string, Bytes> stop_record(const model::TaskStop& stop);

}  // namespace louhi::store
