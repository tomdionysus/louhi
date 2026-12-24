//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// What Louhi settles by itself (model/settle.h; TODO/2026-12-24-settling-records.md,
// "What each record needs"): versions that mean the same, whatever order they
// come in, and nothing else.

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "louhi/model/settle.h"

using namespace louhi::model;

namespace {

Project project(std::string description, uint64_t created) {
  Project out;
  out.name = "web";
  out.description = std::move(description);
  out.created_unix_ms = created;
  return out;
}

Quota quota(uint32_t max_tasks, uint64_t updated) {
  Quota out;
  out.project = "web";
  out.max_tasks = max_tasks;
  out.updated_unix_ms = updated;
  return out;
}

TaskStop stop(TaskId task, std::string by, std::string reason, uint64_t requested) {
  TaskStop out;
  out.task = task;
  out.project = "web";
  out.requested_by = std::move(by);
  out.reason = std::move(reason);
  out.requested_unix_ms = requested;
  return out;
}

// The answer for `versions`, which must be the same for them reversed.
template <class T>
std::optional<T> either_way(std::vector<T> versions) {
  const auto forward = settle(versions);
  const auto backward = settle(std::vector<T>(versions.rbegin(), versions.rend()));
  EXPECT_TRUE(forward == backward);
  return forward;
}

}  // namespace

TEST(Settle, ProjectsAlikeButForTheirTimeKeepTheEarliest) {
  const auto kept = either_way<Project>({project("shop", 30), project("shop", 10), project("shop", 20)});
  ASSERT_TRUE(kept);
  EXPECT_TRUE(*kept == project("shop", 10));
}

TEST(Settle, QuotasAlikeButForTheirTimeKeepTheLatest) {
  const auto kept = either_way<Quota>({quota(5, 10), quota(5, 30), quota(5, 20)});
  ASSERT_TRUE(kept);
  EXPECT_TRUE(*kept == quota(5, 30));
}

TEST(Settle, StopsKeepTheEarliestWhoeverAskedAndWhy) {
  const auto task = TaskId::random();
  const auto first = stop(task, "zoe", "wrong image", 10);
  const auto kept = either_way<TaskStop>({stop(task, "ann", "done", 20), first});
  ASSERT_TRUE(kept);
  EXPECT_TRUE(*kept == first);
}

TEST(Settle, StopsAskedAtOneTimeAreChosenTheSameWayInAnyOrder) {
  const auto task = TaskId::random();
  const auto by_caller = either_way<TaskStop>({stop(task, "zoe", "a", 10), stop(task, "ann", "b", 10)});
  ASSERT_TRUE(by_caller);
  EXPECT_EQ(by_caller->requested_by, "ann");
  const auto by_reason = either_way<TaskStop>({stop(task, "ann", "b", 10), stop(task, "ann", "a", 10)});
  ASSERT_TRUE(by_reason);
  EXPECT_EQ(by_reason->reason, "a");
}

TEST(Settle, OneVersionIsKept) {
  const auto kept = settle(std::vector<Project>{project("shop", 10)});
  ASSERT_TRUE(kept);
  EXPECT_TRUE(*kept == project("shop", 10));
}

TEST(Settle, WhatDiffersWaitsForAPerson) {
  EXPECT_FALSE(either_way<Project>({project("shop", 10), project("shop", 20), project("blog", 30)}));
  // Every limit counts.
  for (auto limit :
       {&Quota::max_tasks, &Quota::max_cpu_millis, &Quota::max_memory_mib, &Quota::max_addresses, &Quota::max_volumes, &Quota::max_load_balancers}) {
    auto other = quota(5, 20);
    other.*limit += 1;
    EXPECT_FALSE(either_way<Quota>({quota(5, 10), other}));
  }
}

TEST(Settle, NothingIsSettledAcrossRecordsOrFromNone) {
  EXPECT_FALSE(settle(std::vector<Project>{}));
  EXPECT_FALSE(settle(std::vector<Quota>{}));
  EXPECT_FALSE(settle(std::vector<TaskStop>{}));
  auto elsewhere = project("shop", 20);
  elsewhere.name = "blog";
  EXPECT_FALSE(either_way<Project>({project("shop", 10), elsewhere}));
  auto another = quota(5, 20);
  another.project = "blog";
  EXPECT_FALSE(either_way<Quota>({quota(5, 10), another}));
  EXPECT_FALSE(either_way<TaskStop>({stop(TaskId::random(), "ann", "", 10), stop(TaskId::random(), "ann", "", 10)}));
}
