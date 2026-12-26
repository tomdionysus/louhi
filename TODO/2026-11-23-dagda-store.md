# Louhi's records on Dagda's register map (ACTIVE.md item 3): the design to build from

Drafted 2026-11-23, when Dagda's D6 went public on Dagda's develop (`00e0a9f`, contract version 3,
`Context::registers()`), before Dagda 0.5.0 is tagged. Questions for the maintainer are marked.

## What changes

`store::Store` (louhi/store/store.h) gains a second implementation, `DagdaStore`, beside
`MemoryStore`. Nothing above the interface changes: the API, the agent's bindings, the node status
reporter and the events read and write as they do.

## The space

- One register space, `louhi/records`, in the domain "louhi" (its key from the cluster key by HKDF
  under "louhi/storage/v1"), opened with `Registers::defaults()`: HLC stamps, tombstones **never**
  (a removed record is never revived by a peer's older write; keys are never reused, since every
  record's key carries a random task id or a name the caller owns).
- "Never" also keeps it clear of Dagda's window limit (2026-12-11, read from the code): a node
  started on state older than a space's window can return removed keys. Nothing that withdraws
  a right may be a removal: it is an entry that stays.
- A key is the record's key as model/keys.h makes it; a value is the record's bytes as the codec
  writes them, each under Dagda's 64 KiB bound. A task definition over it is the one exception the
  plan names: it goes to a Dagda object named by the register. Today none comes near it (a
  definition is bounded far below 64 KiB by the records' own limits); the object path is built when
  one does, not before.

## The Dagda node in louhi-node (Dagda, 2026-11-23)

- One `dagda::Node` on louhi-node's Dannan node (one per Dannan node: it binds the store's and
  the heads' message types on that node's routes). A Lugh or Lir on the same machine runs its own,
  on its own Dannan node, sharing nothing.
- `NodeOptions`: `state` = `<cluster.state>/dagda`; `domain` = `domain::Domain{id, "louhi",
  Role::member}` with an id Louhi fixes for "louhi" (space ids derive from the domain id and the
  space's name, so none collide with Macha's v1); `key` = a `StorageKey` of 32 bytes, HKDF of the
  cluster key under "louhi/storage/v1"; `heads` on, `spaces` empty (the records space is opened
  through `registers().open` after the node starts, and gates nothing); no DATA backend (Dagda
  showed a node with none serves register spaces and leases, 2026-11-24, with 0.5.0; the 64 MiB
  stand-in is gone); the control store, cache and ledgers at their defaults.
- **Key custody becomes required.** The node-local key that seals Dagda's ledgers comes from
  Dannan's key custody, so a louhi-node with the Dagda store needs `cluster.custody.*` (Dannan's
  shared settings), which today it does not. louhi-node refuses to start without it once the
  store is on; the README says how to set it up.
- The in-memory store stays for a node run without Dagda (`LOUHI_BUILD_DAGDA` off, and tests).

## The mirror

The interface's reads wait on nothing, and Dagda's reads take a deadline, so `DagdaStore` keeps a
copy of the space's registers in memory:
- at open: watch the space first, then list the first page at the current view, which names the
  head it read (`at`, Dagda 0.5.0), and page on with `list_at(at, ...)` while the space moves;
  the mirror then stands at `at` and catches up from it, so the load is exact;
- on each notice (`heads().watch`: posted in the order of the moves, each one's before the last
  one's after, so the chain misses nothing; on the store's strand), the registers that changed
  (`changed(before, after)`) are applied to it, and the watchers under each changed key's prefix
  are prompted;
- `put` and `erase` commit through `registers().commit`, and the commit's new head is applied the
  same way, so a write is visible here once its completion runs.
- The store keeps each write's deadline itself, since the records may not load for as long as it
  likes. At the deadline the caller is answered `timed_out`, and told which it is: in the records
  and not yet read back on this node, or unanswered by the records, so it may yet land. The API
  answers both as 503 `not_confirmed` (read before writing again), and only a write the store
  refused as `not_written`.
- Dagda's upkeep cuts a node's history to its current head (past 256 records or 64 MiB), so the
  head last applied may be gone when the next change is read. Any change read that fails is
  answered by loading the records anew, at once; only a failed load waits for the backoff
  (2026-12-11).
- The head followed to, and loaded at, is the newer of the last notice's `after` and the current
  view's. A peer's acceptance posts the notice before the view moves, and nothing tells of the
  view when it follows, so `current()` alone misses a peer's last write (2026-12-11).

## Whole, and discipline 3

`ready()` is false until the mirror is loaded **and** holds what this node's peers hold. The
adapter asks Dagda's `Heads::caught_up` (0.6.0, a fresh answer), which names the head it covers
("alone" answers caught up, with no peers compared); the store is whole once its mirror has
reached that head, not when the answer arrives, or the agent could take a peer's task for a
stranger. An answer of not caught up, or none before the deadline, is asked again later. That is a
point in time, not a guarantee (a member unreachable then, or a head landing just after, is not
covered), so a removal stays idempotent and retryable. Until then the agent removes nothing it
does not recognise, as with `MemoryStore::Whole::never`.
- **Decided (the maintainer, 2026-11-23):** a node alone, with no peer to compare with, is whole once
  its own head is loaded: there is nothing else to fold; a node joining later folds what it finds,
  and the merge keeps every record.
- **A space nobody has founded is never whole** (2026-12-25): Dagda calls it caught up at generation 1, so
  `caught_up_answer` takes generation 2 or more only, and the store asks again. The first write founds it: a
  node's own status report, which does not wait for whole. Dagda says to keep this check after its own mends.

## The task record and the absorbing stop

The design says a task's stop absorbs: once a task is wanted stopped, no write makes it wanted
running again. The register map orders a key's writes by (stamp, node id), the later winning, so a
stop in the same register as the rest of the task could be overwritten by a later write of the
running task from another node.
- **Decided (the maintainer, 2026-11-23):** the stop gets a key of its own,
  `task/<project>/<id>/stop`, written only ever as a stop (with its reason and who asked), never
  removed while the task's record exists. A task is wanted stopped when that key exists. Every
  other field of the task stays in `task/<project>/<id>`, last writer wins. The record kept in
  memory (model::Task) is unchanged: the store's bindings read both keys into one.
- The alternative, a register map whose merge knows Louhi's task, is Louhi's own owner of a head
  space: more code in Louhi for one bit.

## Not in this step

- The agreement registers (revisions, quota admission) on Dagda's durable `AcceptorStore`: after
  Dagda's D5 (ACTIVE.md item 5).
- Which nodes vote on Louhi's agreement space (`agree::Registers::found_on`, or the genesis set):
  with item 5. No caller names a set any more (2026-12-11).

## Tests, before the code

1. A put is read back here once its completion has run; an erase reads as absent.
2. A write on one node appears in another node's mirror after the fold, and its watchers under the
   key's prefix are prompted (Dagda's simulation harness, as admit_agreement_test runs Dannan's).
3. A stop written on one node and a later write of the running task on another: after the fold the
   task reads as wanted stopped on both.
4. `ready()` is false before the load and before the caught-up signal, true after.
5. A register that does not decode is skipped by list and logged, as `MemoryStore`'s readers do.
6. The space opened with other options (Lamport, a window) is refused, and the node does not start.
