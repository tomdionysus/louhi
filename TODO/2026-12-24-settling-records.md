# Settling records two nodes wrote at once (design, draft 1)

Status: draft 1 with the maintainer's answers, 2026-12-24, before any code. Written from Dagda's draft 1 of keep-both
(its `TODO/2026-12-23-keep-both-design.md` at `9a556af4e`) and Louhi's code at `0e93a6d`, both by
reading. Dagda's keep-both is on its `develop` since `31dd64440` (2026-12-24); the last section says what it gives.

## What binds it (the maintainer, 2026-12-23, by way of the coordinating session)

- No acknowledged write is dropped. A cut-off node's write is "Kept, not yet safe", and the answer
  says how many disks hold it.
- A value kept aside goes "Only when the owner settles".
- A blind write to a conflicted key: "Refuse, showing both".
- Dagda 0.9.0 is held until this is in it, so Louhi's port merges after that.

## When it happens

Not only after a split. Dagda keeps both whenever neither writer had seen the other, so two calls
for one project on two nodes within the time a commit takes to travel also conflict.

## What each record needs

| Record | Can two nodes write it? | What settles it |
|---|---|---|
| Project | Yes: any node's API | Alike but for `created_unix_ms`: Louhi, keeping the earliest. Otherwise a person, through the API |
| Quota | Yes: any node's API | Alike but for `updated_unix_ms`: Louhi, keeping the latest. Otherwise a person |
| Task definition revision | Yes: each side numbers the next revision from its own records, so both make revision N with different contents | See below |
| Task | No: a random id, written by the node that took the call, and never rewritten by another | Nothing to settle; a conflict is logged as a fault |
| Task stop | Yes: two callers stop one task on two sides. The records differ (who, why, when) | Louhi, keeping the earliest: both say stop. The other's caller and reason are logged |
| Task status, node status | Only its own node. But a node that lost its disk writes as a new author, and its old record may be held by a peer | The node itself: its new report replaces what it finds |

"Louhi settles" is any node, on seeing the key unsettled. Two nodes doing so at once choose by the
same rule and write the same bytes, which Dagda does not count as a conflict.

A status is the urgent one: written blind today, it would be refused for ever once conflicted, and
the node would go on looking as it did before it lost its disk.

## Task definitions

The agent reads a task's definition by its revision (`agent/store_bindings.cpp`,
`StoreDesired::assignments`). If both sides made revision 4, a task run on one side can be started
again after the heal from the other side's revision 4: another image under the same name. This is so
today, when one of the two is dropped, and keeping both does not mend it alone.

Decided:
1. A task names the SHA-256 of its definition's bytes beside the revision (the task record's next
   version; a task without one is read as today).
2. The agent takes the version of the revision, value or kept aside, whose digest matches. When none
   does it starts nothing and says so in the task's status.
3. While a revision is unsettled, running a new task from it is refused (409, `conflict`).
4. Settling keeps one at N and registers the other as the family's next revision, in one commit. A
   task still naming the moved one finds it by digest among the family's revisions.

Point 1 changes a record's format, so it is its own step with its own tests.

## The port and the store

- `RegisterSpace`: an entry and a change carry the versions kept aside; an op may name the versions
  it settles; a refused commit answers with the entry it met, as its own error kind, since today
  `refused` is told to a caller as `not_written`.
- `Store`: `get` and `list` go on answering one value. New: a key's versions, the unsettled keys,
  and a put that settles. The mirror holds what was kept aside, so none of these waits.
- `MemoryStore` does the same, so the API's tests need no Dagda.
- A change that brings only a version kept aside still prompts the watchers.

The shapes (2026-12-24, from Dagda `31dd64440`'s `heads/register_map.h`):
- `Version`: a value, or none for a removal, and its token (32 opaque bytes, the same on every node,
  `RegisterMap::token`). A removal is a version because one side may have erased what the other wrote;
  the key then reads as absent with a live version beside it.
- `Entry` and `Change` gain `versions`: every version of a key that holds more than one, the one read
  as its value first, and empty for a key that holds one. So the common record costs nothing more.
  An entry's value becomes optional, for the removal above a live version.
- `Op` gains `settles`: the tokens the caller read, empty for a plain write. It becomes
  `RegisterExpect::settling`, which replaces exactly that set or is refused.
- `Store::versions(key)` and `Store::unsettled(prefix)` read the mirror; `Store::settle(key, tokens,
  value, ...)` writes. A settle naming no token is refused unsent: Dagda reads that as "absent".
- The error kind `conflicted` is for a key that is unsettled or was settled otherwise meanwhile:
  nothing was written, and `versions` has what to show once the mirror follows.
- `MemoryStore` has one call more than the interface, which puts a key in conflict as a peer's
  arriving write would, for the tests of what stands on the store.

Found by reading Dagda `31dd64440` for slice 1 (2026-12-24):
- `RegisterMap::list` gives a key whose first version is a removal when a live one is beside it, with
  its siblings (`heads/register_map.cpp:1836`), and `Context::Registers` passes that on, so a load by
  `list` sees every conflict. The header's comment says otherwise (`heads/register_map.h:500-505`);
  Dagda corrected it at `73c2c9e16`. Nothing more is asked of Dagda for slice 1.
- Dagda's evidence names a key in `conflict` when its condition failed. A plain write of Louhi's has
  no condition of its own, so `refused` with a key named is `conflicted`, and `refused` with none
  stays `refused`: `CommitAnswerTest.RefusedOverAKeyNamesIt` changes with it.
- `Store::settle` takes an optional value, none settling the key as removed. The tokens must be
  exactly those now held, in any order; otherwise `conflicted`.
- `/v1` needs nothing for the new error kind: a write's answer is `not_confirmed` for `timed_out`
  and `not_written` for every other (`louhi/api/api.cpp:156-157`).
- The fakes to follow the port: `test/fixtures/fake_register_space.h`, `test/fixtures/held_store.h`,
  and `HeldPages` in `test/store_dagda_space_test.cpp`.

In slices, each red first: (1) the space and both stores carry, name and settle versions; (2) the
node settles by `model/settle.h`'s rule on seeing a key unsettled, and its own statuses by its new
report; (3) the agent takes the version whose digest its task names, and a run from an unsettled
revision is refused; (4) the log and the answer name the members not heard.

Slice 2's shape (2026-12-24, from reading the agent, the reporter and the root):
- `node::Settler` (`louhi/node/settler.{h,cpp}`), handed the `Store`, this node's id, the clock's
  timer, the executor, a logger and a `restate` function, and wired, started and stopped by
  `tools/louhi_node.cpp`. It watches `project/`, `quota/`, `taskstop/`, `task/` and `taskstatus/`, and
  on each prompt goes over the unsettled keys. What `model/settle.h` answers, it settles; what it does
  not, a version that is a removal or does not decode included, it leaves and says so in the log once
  for each set of versions. A task record in conflict is logged as an error and left.
- One set of versions is acted on once, and again after 10 s if the key still holds it, by one timer.
  A settle answered `conflicted` is not a warning: another node was first, or the mirror will prompt.
- A status is not chosen by a rule: only its own node knows which is true. The settler calls
  `restate` (the root gives it the agent's `poke`) when one of this node's task statuses is unsettled.
- `Assignment::status_unsettled`: `StoreDesired` sets it, with the readable version of the highest
  sequence as `status`. The agent then goes by its own last report where it has made one, never by an
  older one found, and reports it again with a sequence above every one it has seen.
- `StatusReporter` writes its report again when it finds its own key unsettled, at its next interval.
- Both write by `store::replace` (`louhi/store/replace.{h,cpp}`): a put, or a settle naming every
  version held when the key is unsettled. It is only for a key one node alone writes.

Slice 3's shape (2026-12-24, from reading every place that reads a task's definition):
- One lookup by task, `store::read_definition(store, task)` in `louhi/store/tasks.{h,cpp}`: the
  definition, or why there is none. `StoreDesired::assignments`, `Api::usage`, `Api::node_usage`, a
  repeated run and `get_task_logs` use it; today each reads by revision alone.
- A task that names no digest is read as today, by the value at its revision. One that names a digest
  takes whichever version at its revision has it, the value or one kept aside.
- If none there has it, the definition may have been moved to another number. Each version of the
  family's other revisions is read with `revision` set back to the task's, encoded again, and its digest
  compared. A match is returned as it stood at the task's revision, so a running task's containers see
  no change. No record's format changes: encoding a decoded record gives its bytes back (`codec.h`).
- A new run from a revision with versions kept aside, named or the highest, is refused with 409
  `conflict` before anything is made. A repeat with a client token is not a new run: its tasks name
  their digest, so it is looked up by task.
- Admission says in the log why it did not find a task's definition (a missing one was silent), and
  counts the task without CPU or memory, as today. Logs answer 404 with the reason.
- `Settler` watches `taskdef/` too: it warns once for each set of versions, and writes nothing.
- The commit that settles a revision and registers the moved one is not built here: its only caller is
  the settling route, which waits for the kit. Until then `Store` has no commit of several keys.

Settling a revision, its shape (2026-12-25; to build, tests first):
- `RegisterSpace::commit` already takes several ops, all or nothing. An `Op` gains "only where the key is
  absent", which Dagda's `RegisterExpect` has. `Store::settle` gains a form that also makes named new keys
  in the same commit: `conflicted`, nothing written, when the versions are others by now or a new key is
  taken. `MemoryStore` does the same.
- `GET .../task-definitions/{family}/{revision}` shows `conflict` as a project does, each version with its
  `digest`, which is what a task names it by.
- `POST .../task-definitions/{family}/{revision}/settle` at `louhi:{project}:register`, with `settles` (the
  token) and `keep` (a digest). It is not a PUT: a revision's contents never change, only which of them
  has the number. The version kept stays at N; each other takes the family's next number, in the order
  shown. The answer names the numbers given.
- A removal among the versions is dropped. A version this node cannot read is refused, not dropped: it may
  be a newer build's, and a node that reads it can settle it.
- A number taken meanwhile is the same 409 as a stale token: the caller reads again.
- The store's part, from reading Dagda `017b76403` (2026-12-25; written, not yet compiled or run). `RegisterExpect::absent()`
  (`heads/register_map.h:241`) takes a key never written or removed, and a refusal should name the key taken as it
  does a stale one, so `commit_answer` should need no change: the test on a real space is to show both. `Op` gains `absent`, read by
  `expected_by()` (`dagda_space.cpp:52`) and `FakeRegisterSpace::settles()`. The new form is a call of its own,
  so that `settle`'s callers stay as they are: `settle_and_make(key, tokens, value, made, ...)`, `made` being keys
  with their values. It is implemented by `DagdaStore` (`write()` takes several ops), `MemoryStore` (checks and writes under one lock,
  then prompts for each key), and the wrappers in `held_store.h`, `api_admin_projects_test.cpp` and
  `node_settler_test.cpp`.
- Its tests: both stores settle and make in one write, read back at the completion; a stale token makes nothing; a
  new key already taken, or unsettled and reading as absent, settles nothing; naming no token is refused unsent; and on a real Dagda space
  (`MajorityTest`), the same all or nothing, the `Op` alone.

## The API and `louhi-ctl`

- A read of a conflicted record answers the value, with a `conflict` member listing every version
  and a token naming that exact set.
- A PUT to a conflicted project or quota without the token: 409 `conflict`, with the same list. With
  it, the PUT settles. A token for a set that has since changed: 409 with the new list.
- One call lists what is unsettled, under `louhi:admin`.
- `louhi-ctl` shows both versions and settles by naming one.
- A write's answer says how many nodes hold it, and of how many.
- The routes come on Dannan 0.16.0's kit with the rest of `/api/v1`; nothing server-side is added
  before that kit (the maintainer, 2026-12-13, and again 2026-12-24). Without them a conflicted quota
  or project cannot be written at all, so **Louhi does not release on Dagda 0.9.0 before the kit**.

## While a quota is unsettled

Admission uses the later one, the value Dagda reads, as it does today.

## An existing records space

Corrected 2026-12-26: nothing may need every member present (the cluster model, rule six). A node names
the keep-both rule each time it opens the space; the first open on the new build records it, and the
operator's act that founds over the old stores reads it. See `2026-12-25-merging-clusters.md`, "Founding".

## Tests, before the code

1. Two sides put different descriptions: both are there after the heal, a plain PUT gets 409 with
   both, a PUT with the token settles it on every node.
2. Two sides stop one task: it is stopped, and the key settles itself to the earliest.
3. Two quotas alike but for the time settle themselves; two that differ do not, and admission takes
   the later.
4. A node that lost its disk reports over its old status, for the node and for a task.
5. Both sides register revision 4: each side's task starts again from its own; a new task from 4 is
   refused; after settling, both contents are there under two revisions.
6. A settling token gone stale is refused with the new set.
7. A conflict that changes no value still prompts the store's watchers.

## Decided (the maintainer, 2026-12-24)

1. Louhi settles by itself only where the versions mean the same: two stops of one task, and records
   alike but for their times. Projects and quotas that differ wait for a person.
2. A task names its definition's digest, and settling moves the other contents to the next revision.
3. No exception in `/v1`: settling comes on Dannan 0.16.0's kit, and Louhi does not release on
   Dagda 0.9.0 before it has it.
4. While a quota is unsettled, admission uses the later one, the value Dagda reads. The lower of
   each limit was recommended and not taken.

## What Dagda's draft 2 gives (its `TODO/2026-12-24-keep-both-design-2.md` at `f599a9d6d`, read 2026-12-24)

Accepted by the coordinating session; no code yet. All that Louhi asked for is in it:
- A refusal carries every conflicted key's whole entry, and why as a value: `stale`, `unsettled`,
  `tombstoned`. `RegisterExpect::settling(tokens)` names versions by an opaque token, the same on
  every node, so the API's token for a set can be made from them. One commit may settle one key and
  put another.
- `list`, `list_at`, `changed` and the watch carry what is kept aside.
- The rule is the space's, `keep_both` or `later_write_wins`. Louhi has one space, so it is one rule
  for every record. An existing space stays later-write-wins until its host calls the reform; one
  founded on 0.9.0 keeps both.
- **Louhi asks for the reform only in a release that serves settling.** Whether the node or an
  operator asks for it is Louhi's to choose, and open.
- Founding or reforming is refused, retryably, until every agreed member has said it reads the new
  form. **As built (Dagda `31dd64440`, read 2026-12-24)** the open is not refused: `SpaceOpened` has
  `opened` set and names the members in `form_not_read`, so the node starts. The first commit into the new space is refused, nothing written, its evidence naming
  the same members, and `commit_answer` makes that `refused`, a caller's `not_written`, naming
  them; `DagdaSpace` warns with the same names when it opens (slice 4). A member not yet heard blocks until
  heard or retired; one heard that shows no Dagda does not.
- Louhi's tombstones are never swept, so the held sweep does not touch it.
