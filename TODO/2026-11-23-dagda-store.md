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
- A key is the record's key as model/keys.h makes it; a value is the record's bytes as the codec
  writes them, each under Dagda's 64 KiB bound. A task definition over it is the one exception the
  plan names: it goes to a Dagda object named by the register. Today none comes near it (a
  definition is bounded far below 64 KiB by the records' own limits); the object path is built when
  one does, not before.

## The mirror

The interface's reads wait on nothing, and Dagda's reads take a deadline, so `DagdaStore` keeps a
copy of the space's registers in memory:
- at open: watch the space first, take its current head H, list every live register at H, page by
  page (Dagda 0.5.0's list at a named head; until it lands, keep the last head applied and diff
  from it), and apply `changed(H, first notice's before)` when they differ;
- on each notice (`heads().watch`: posted in the order of the moves, each one's before the last
  one's after, so the chain misses nothing; on the store's strand), the registers that changed
  (`changed(before, after)`) are applied to it, and the watchers under each changed key's prefix
  are prompted;
- `put` and `erase` commit through `registers().commit`, and the commit's new head is applied the
  same way, so a write is visible here once its completion runs.

## Whole, and discipline 3

`ready()` is false until the mirror is loaded **and** this node's head has folded what its peers
hold. Dagda's caught-up signal (per space: caught up, behind, alone) comes after D5 and the durable
`AcceptorStore` (Dagda, 2026-11-23), not in 0.5.0. Until it does, a removal of what the agent does
not recognise is preceded by a converged read of the space (`heads().read(space,
HeadRead::converged, deadline)`: the reachable peers' heads surveyed, imported and folded), and is
retried later if the read fails. That is a point in time, not a guarantee (a member unreachable
then, or a head landing just after, is not covered), so the removal stays idempotent and retryable.
Until the read succeeds the agent removes nothing it does not recognise, as with
`MemoryStore::Whole::never` today.
- **For the maintainer:** a node alone, with no peer to compare with, is it whole? Recommendation:
  yes once its own head is loaded, since there is nothing else to fold; a node joining later folds
  what it finds, and the merge keeps every record.

## The task record and the absorbing stop

The design says a task's stop absorbs: once a task is wanted stopped, no write makes it wanted
running again. The register map orders a key's writes by (stamp, node id), the later winning, so a
stop in the same register as the rest of the task could be overwritten by a later write of the
running task from another node.
- **For the maintainer:** recommendation: the stop gets a key of its own,
  `task/<project>/<id>/stop`, written only ever as a stop (with its reason and who asked), never
  removed while the task's record exists. A task is wanted stopped when that key exists. Every
  other field of the task stays in `task/<project>/<id>`, last writer wins. The record kept in
  memory (model::Task) is unchanged: the store's bindings read both keys into one.
- The alternative, a register map whose merge knows Louhi's task, is Louhi's own owner of a head
  space: more code in Louhi for one bit.

## Not in this step

- The agreement registers (revisions, quota admission) on Dagda's durable `AcceptorStore`: after
  Dagda's D5 (ACTIVE.md item 5).
- Which replica set serves Louhi's agreement slots (`Serving`): with item 5.

## Tests, before the code

1. A put is read back here once its completion has run; an erase reads as absent.
2. A write on one node appears in another node's mirror after the fold, and its watchers under the
   key's prefix are prompted (Dagda's simulation harness, as admit_agreement_test runs Dannan's).
3. A stop written on one node and a later write of the running task on another: after the fold the
   task reads as wanted stopped on both.
4. `ready()` is false before the load and before the caught-up signal, true after.
5. A register that does not decode is skipped by list and logged, as `MemoryStore`'s readers do.
6. The space opened with other options (Lamport, a window) is refused, and the node does not start.
