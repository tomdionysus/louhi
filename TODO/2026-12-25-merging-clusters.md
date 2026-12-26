# Two sides meeting again: how Louhi's data merges

Status: a design on paper, owed under the maintainer's ruling "Hosts must make merges work"
(2026-12-25, round seven of the cluster model). Brought to rounds one to thirty-one and draft 4f on
2026-12-26, to which Louhi has no objection. Building started again that day, and conforming to the
model is Louhi's first work (`ACTIVE.md`). A change over several keys (4.7) is not built until its
model passes. Each part is marked as existing, designed or proposed.

The model is Dannan's `TODO/2026-12-25-cluster-model.md`. **Two clusters founded apart never merge**
(the maintainer, 2026-12-26, round twenty-four): a node joins only if it is new or was once of this
cluster. Louhi does not need them to: an operator registers the definitions again in the other
cluster, starts the tasks there, and joins the old nodes as new once wiped.

Two sides still meet again in three ways: members cut off from each other for a time, a node that
comes back late, and a former member. There are no forks (round twenty-six): an operator's force on a
minority founds a new cluster from those nodes' stores. A node of the old cluster that returns and
cannot decide on its own joins as a former member: its merged data comes in as late data, and its
decided values are handed to Louhi. Where both sides can decide, each refuses the other, and the
operator rejoins nodes one at a time.

## The answer

Louhi never holds anything back for a person. Its records are merged data: a difference is kept and
settled afterwards, and both sides' tasks run throughout. What is planned as decided data can be
made again from the merged records. One case cannot be made right by merging and is a named
exception: `run_once`, below.

## Louhi on the design: spaces, kinds, domain and calls

| Data | Space | Kind | State |
|---|---|---|---|
| Every record below | one, Louhi's records | merged, keep-both; removal marks never dropped | exists (`store/dagda_space.cpp`) |
| Quota admission and task placement | one, together, so that one offer can cover both | decided | designed; waits on 4.7's model |
| Revision numbers | open: the same space, or one of their own | decided | designed |
| A service's task set, addresses, the node serving a gateway or balancer | open | decided | designed; no writer today |

- **Domain.** One, Louhi's. Louhi keeps no Dagda objects, so it needs no object class today; a class is
  fixed at a domain's birth, so one is chosen before the first object is kept.
- **Opening.** Every open names its kind and rule. The records space is the only one an upgraded node
  can hold from before its founding. The decided spaces are made once, at setup, and only opened after.
- **Calls used.** On the records: merged writes with their spread, local reads, a watch, and the space's
  `caught_up`. On the decided spaces: conditional change, strict read, a watch, the loss mark. No hold,
  and no register lease today.
- **States.** `louhi/cluster/state.h` is the one place that says what Louhi does in each (begun, not
  yet compiled or used):

| State of this node | Records read and written | A missing record means it does not exist | What runs with no record is removed |
|---|---|---|---|
| Not founded, or joining, with no stores | no: waiting | no | no |
| Unfounded, holding stores from before | yes | no | no |
| Member, but Louhi's domain has not reached it (Dagda's `no_entry`) | no: waiting | no | no |
| Member or leaving, caught up | yes | yes | yes |
| The same, not caught up | yes | no | no |
| Cut off | yes | only while still caught up | no |
| Stores lost, store unavailable, restored, retired, former | yes | no | no |
| Stranger, with any of the above | as that state | as that state | no |

The third row is found in Dagda's second header (2026-12-26) and is not in the port yet. Louhi's domain is a fixed
one: its identity is drawn once for the cluster and reaches a node with the member list, and until then
`Catalogue::look_fixed` answers `no_entry` and writes are refused by that name. Such a node is a member with no records,
so the API would answer 404 for a project that exists. To do: `cluster::View` says whether the domain is here, and
`waiting()` answers for it.

Late records (`LateDataPort`): Louhi keeps every one, by `keep_as_written`, which merges it at its own stamp and
lets a later write stand. It never needs `below_frontier_too`, since its removal marks are never dropped.

The rows for a cut-off node and for lost stores say what Louhi asks; Dagda may still refuse for a store it cannot read, and
its reason is passed on.

## The records

A name identifies one thing for every named kind Louhi has (round twenty leaves this to the host):
project, definition family, service, VPC, subnet, route table, security group. Made or changed on
both sides, it is one thing, settled as `2026-12-24-settling-records.md` says. No kind uses a marked
name, and no key needs an identity beneath the name. Tasks have a random id. Owed when removal is
built: a project removed and made again under its name must be a new one, so that an old grant does
not reach it.

| Record | When both sides have it | Until it is settled |
|---|---|---|
| Project | Same name. Alike but for the time: the earliest, by Louhi. Otherwise a person | Both kept; the later is read; tasks run |
| Quota | Alike but for the time: the latest, by Louhi. Otherwise a person | The later is used (the maintainer, 2026-12-24) |
| Task definition revision | Numbers are given when decided (below), so two sides do not give one number twice, save after a force: then a person says which keeps it, the other takes the next | Running tasks find theirs by digest. No new task from that revision |
| Task | Cannot collide: the id is random | - |
| Task stop | The earliest, by Louhi | Stopped either way |
| Task status, node status | Each node writes its own | - |
| Service, VPC, subnet, route table, security group | Same names. Records with no writer today; proposed: as a project | Proposed: each task keeps what it was started with |

A merge therefore needs nobody present. It may leave a list for a person (`GET /api/v1/unsettled`,
written, not yet compiled), and nothing on that list stops a running task.

**Settling needs no majority.** The maintainer ruled (2026-12-25, round nine) that only a condition
the caller asks for is decided. A node's own guard, judged on what that node holds, is part of a
merged write. Settling names versions the node holds, so it is such a guard and works on a cut-off
node; so is refusing to make a project the node already holds. Two sides may each pass a guard, and
the merge then keeps both.

**Projects and quotas take no `If-Match`.** The maintainer ruled (2026-12-26, round eleven): a real
tag is always decided, and an object kept in merged data does not take one. It may carry a
held-version field, named as a guard, which promises "this node held what you saw" and never "nobody
else changed it". Louhi's projects and quotas are merged data, so `/api/v1` drops `If-Match` on them
and may take that field instead; a change made in two places is kept and settled. Today the admin
API still checks `If-Match` against this node's own copy (`louhi/api/admin_routes.cpp`,
`put_project` and `put_quota`). `If-Match: *` names no version and stays the node's own guard (round
ten). The web standard (1.5) names the guard header `If-Held`.

**A quota passed by the sum.** After a split heals, each side was within its quota, and together
they may not be. Proposed: nothing is stopped; new tasks are refused until the total fits. This is
what admission does with the numbers today (`Api::refusal`, `louhi/api/api.cpp`).

## Records that come back late

The maintainer ruled (2026-12-25, round ten): what a node brings back after being away longer than
the delete markers are kept, or from an old copy, is handed to its host marked late, to keep, drop
or ask about. Proposed: Louhi keeps it. No Louhi code removes a record today, so a late one is one
the cluster never saw, not one it deleted. When removal is built (finished tasks, a project), this
is decided again with it: a late finished task dropped, a late project put to a person.

**A wrong clock** (round eleven). A write stamped beyond the bound may not win by its stamp and is
handed to the host marked "clock out of bounds". Proposed: Louhi keeps both versions, unsettled. For
a quota, where the later version is used meanwhile, the marked one is not the one used.

Late data is held until Louhi answers each item, and goes to an operator past a set time (round
thirteen).

## Decided data (designed, nothing running uses it)

- **Revision numbers.** Ruled (round fourteen): accepted now, numbered when decided. A cut-off node
  registers a definition, which is held under its digest and gets its number when a majority can be
  reached. The reply to a registration must be able to say that the number is not given yet. Open:
  the number is part of what the digest covers today (`louhi/store/tasks.cpp`, `read_definition`).
- **Quota admission.** A former member's register is dropped. The cluster's is recounted from the
  merged tasks before it admits anything more in that project.
- **Placement.** One register per task, and task ids do not collide. When a
  former member joins, the cluster's value stands, and a node running the task against it stops its
  copy. A task only the former member knew is put to the cluster as that task's first value, so it stays where it runs. No container is
  removed until this is done. A node named in a founding again that comes back after a set has opened hands its
  decided placements over in the same way (draft 4g, entry 118), and the same rule answers them. Before a handed-over
  placement is put as a first value, the task's merged record is read: a task that has ended is not placed again.
- **Addresses.** After a split, one subnet may have given out one address twice. By the design's rule
  the loser is replaced: its task is started again with another address. Proposed: the loser is the
  former member's.

Where several former members bring a placement for one task, Dannan hands them over in order, later formation
first, then higher ballot (draft 4g, entry 134). The first may have been decided and is not known to be, so it
settles where the task is placed and is no proof that the others never ran: a `run_once` task with any
handed-over placement counts as one that may have run.

## Named exception: `run_once`

After an operator's force, both sides may have run one `run_once` task. No merge undoes that. Its
fence, the placement register's `changed_at`, does not order two runs decided under different
foundings. Proposed: the promise is stated as holding within one founding, the fence carries the
founding, and the force command's warning says that such tasks may run twice.

The promise can also be lost with no force: when a set is re-formed after more than half its holders
are gone, a placement only they knew of may be decided again. The event
`set_reformed` says so, and the fence must carry the set's formation number; a rise in that number
alone is not a loss (condition A below).
A set opened at a founding where no named node held a store carries the same mark, with the loss unknown
(draft 4g, entry 130). Louhi reads unknown as a loss: an absent placement there does not prove that the
task was never placed.

A placement register is never removed while its task's record exists: a task that has ended is written as ended. A
decided key that was removed reads the same as one never written ("nothing held", draft 4g, entry 92), so a removal
would let a `run_once` task be placed a second time.

## What a node does while it merges

A node that knows it held data and finds none refuses that data's reads and writes until it meets a
holder or an operator says to start without it (round fourteen). Louhi leaves such a node's
containers running. Louhi may hold an automatic retire for the spaces it names (round twenty-six); proposed: it holds none.

1. The agent removes no container or volume until the other side's records are in (it waits for
   `ready()`, `louhi/agent/agent.cpp:284`). Needs from Dannan and Dagda: a node that is waiting,
   joining or merging never reads as whole, nor does one just founded on empty stores.
2. A node keeps its id when it joins again as a former member. Its tasks are placed on that id.
3. "Whole" counts real nodes heard. The even-list tie-break must not make a node read as whole: it
   allows a decision, and says nothing of what the other half holds.

## Founding (round twenty-six)

A node founds only by an explicit one-time command; started without it, it waits, whatever its
configuration. The package does not run it: it installs the service disabled and cannot tell a first
node from a joining one. The operator runs it once, on the first node only. Owed when Louhi takes
that release of Dannan, since each starts a lone node today and expects it to work: the README's
first-node steps, `docs/packaging.md` and the postinst's message, the tests, the trial scripts.

Upgrading a cluster that has stores: every node stops once, the new build goes on all, the act is
run, they start. Louhi has one records space, opened at every start with its keep-both rule, so a
waiting node records that rule at its first open and the act reads it. Every node must run the same
build: if their recorded rules differ, the act refuses and names them. If no node was started before
the act, the operator names the rule at the act, or the space becomes decided, which would be wrong
for Louhi: the upgrade guide must give the exact command. It must also say that after its first
write on the new build a store cannot be read by the old one.

## A node waiting for its cluster

Louhi's checks need records: that a project exists, its quota, what is already admitted. A waiting
node has none, and today's API does not look: it would answer 404 for a project that exists.
Proposed: a waiting node answers every project call with "waiting for the cluster" (503, a code of
its own). A new node takes no write of cluster data until it is founded or has joined (round
twenty-seven); its own status report is refused too, kept, and tried again at the next interval, as
`louhi/node/reporter.cpp` does today with any failed write. A node that has been a member keeps
serving when cut off. An upgraded node that holds stores and waits to be founded over them serves
merged reads and writes from them; what is decided is refused `not_founded`, so it keeps its tasks
and admits no new ones once admission is decided.

A late record may name a Dagda object already collected (round twenty-seven: objects from before a
founding are kept for a set time). Louhi keeps no objects today. When it does, such a record is
shown to an operator as unreadable and not used.

## Tests

1. Two sides of a split that each made one project name: after the heal it is one project, its two
   versions listed as unsettled, with nobody present and no container restarted.
2. A split where both sides registered a definition: each side's task starts again from its own, the
   two get different numbers after the heal, and no project is marked.
3. The sum passes the quota: nothing stops, a new task is refused, and is admitted once it fits.
4. A node coming back, late or as a former member, removes no container before it holds the other
   side's records.
5. A node founded on empty stores, or wiped and joined as new, with containers present removes none.
6. A waiting node answers "waiting for the cluster", never 404, and takes no caller's write.
7. A task placed on both sides of a force: one copy is left once the former member has joined.
8. A node started and never founded waits, and its answer names the command to run.

## Settled with Dannan's session (2026-12-26)

1. `run_once` holds within one founding (settled as "one line", before round twenty-six ended forks).
2. A cut-off node starts no new tasks, with a named reason, and keeps those it runs: a quota across
   the cluster needs a majority. Louhi's choice, and allowed by the model.

Louhi's own: a merged total above the quota stops nothing and refuses new tasks.

## Asked of the design (`2026-12-26-cluster-design.md`, Dannan's)

Checked against draft 4f on 2026-12-26 (its changed sentences, sections 5, 6 and 9, and Louhi's own
sentences; 4.7's rule for several keys is the model's to prove): no objection. Both conditions
put to draft 4b are met:

- A. Every set keeps a loss mark, readable at once: the formation number of its newest opening with a
  reported loss, the cause and the seats lost. A rise in the formation number alone is not a loss.
- B. "Make this node new" sets leftover stores aside, so that the node can found or join.

When a node is made new, Dannan asks each host whether it keeps leftovers there. Louhi answers from the
task containers it finds, and tells when they are gone; the node reads `stranger` until then.

Admission and placement are to be one offer over several keys of one space. A local read answers the
value beneath until the offer is whole, so a node never starts a task on a placement that may be put
back; an answer of "not known" is read again, never placed twice. The rule is to be modelled before it
is built. Louhi makes its decided spaces once, at setup, and afterwards only opens them: a "never born"
after that may be a lost birth, so Louhi stops and tells the operator and does not make the space again.

Louhi may delay its own
member's retirement at a stand-down, to move tasks off first. After "No exception" (round
twenty-eight), a first of a pair that placed tasks while alone is refused by name and moved by the
operator.

Asked before, and all met:

1. A node's present states readable at start, not only as events.
2. A former member's decided values kept until Louhi has answered each one.
3. Louhi's line in the force command's warning: "Tasks marked run once may run a second time: the
   machines left out may still be running them. Turn those machines off first, or check these tasks
   afterwards."
4. A node wiped and joined as new, with its old containers still running, reported as a stranger.
5. A former member keeps its node id (proposed in the model, not yet ruled).
6. The waiting state names the command to run, so that an upgraded node does not wait silently.
7. A node waiting with old stores never reads as whole or caught up. It serves alone, exchanging
   nothing with its peers, and a write made there is at one copy until the founding (round
   twenty-seven's addendum).

Not asked for: that the first of a pair be stopped for an operator when it decided a placement the
second never saw while both were up. Draft 4c does so where the vote was kept by exactly half of the
set. Where it does not, the node rejoins by itself and the value is handed over marked decided: the
cluster's stands and the extra copy is stopped.
