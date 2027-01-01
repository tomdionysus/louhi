# Louhi - Active Work

Last updated: 2026-12-26. `COMPLETED.md` is the record; git has the history
of this file.

## Resume here

**Stood down, 2026-12-26 about 19:40Z** (the maintainer's order, by way of the coordinating session: "Everyone is to finish
up their current task and stand down", Dannan, Dagda and two others excepted). Nothing of Louhi's runs, holds cores or
waits in the queue. Nothing new is started until the coordinating session or the maintainer says so. Then, in order:
1. The leak's fix: build `build/wt-leak` on `develop`'s pins, the whole suite once, merge if no new failure (approved, below).
2. `build/steps-34`: `build/red-spread` red with step 4's filter, then the named tests green and the whole suite once. It holds
   `settle_and_make`, the cluster-state port, the merged writes' report and the records space's named rule: all
   uncommitted in the working tree and, but for `settle_and_make`, never compiled. Commit each apart. This work is on
   this machine only, on neither remote; a backup branch was offered to the maintainer on 2026-12-31, not yet answered.

Since the stand-down: the forge takes pushes again; on the order "PUSHES OPEN" (2026-12-26 about 20:50Z) every branch
and tag was pushed, unforced, and origin and the forge match (`ls-remote`); CLEAR was given. An audit of the session's
work from 2026-12-23 21:09Z to 2026-12-26 20:43Z (asked by the maintainer, 2026-12-31) found no damage: nothing force
pushed, tagged or published, no sibling tree changed, nothing of Louhi's left running on the Pis (node-b down, not
seen). Its one loss: two merges of `develop` into `feature/dagda-090` with `-X theirs` dropped five lines of progress
notes in this file, since superseded. Never merge with `-X theirs` or `-X ours` again. Argus (the code-query tool) was
answered on its plugins and its 0.2.0-rc.1 tried; faults went to the Argus session.

**First work: conform to the new Dannan and Dagda structure** (the maintainer, 2026-12-26, by way of the
coordinating session). All building stopped on 2026-12-25 and started again on 2026-12-26 at 14:41Z, with that
as the priority: "All Tir projects must conform to it ASAP". Other work waits behind it. Questions go to the
coordinating session, which runs the critical path and puts them to the maintainer.

The structure is Dannan's cluster design, draft 4g, with its record of rulings (`2026-12-25-cluster-model.md`,
Dannan's), which wins over it. Louhi has no objection to it. The stable parts are being built; the rule for a change over several
keys (its section 4.7) is not, until its model passes. What it asks of Louhi is under Decisions, 2026-12-26. In order:
1. Done (`COMPLETED.md`): settling a project or quota, the founded-space check, the leak's fix on this branch.
   `settle_and_make` is written and seen red, not yet green or committed; it is built and committed with steps 3 and 4,
   from `build/steps-34`, a copy of the whole tree (sync it again after an edit).
2. Done: Louhi's spaces, kinds, domain and calls are mapped in `2026-12-25-merging-clusters.md` ("Louhi on the design").
   Read against the first headers on 2026-12-26: they fit, with four questions put to the coordinating session. Two are
   answered in the second headers (leftovers: an event and a call; the space's life: on the standing). A merged
   register write's spread evidence comes with Dagda's step 6, as does the kind at open.
3. A port for the cluster's state (the node's states, whole or not, loss mark, founding) with a fake, and red
   tests on it: a waiting node answers "waiting for the cluster" (503, a code of its own), never 404, and takes no write;
   `ready()` is taken back when caught-up is lost; the agent removes no
   container or volume on a node that is waiting, a stranger, newly founded or has lost stores.
   Written, uncommitted, never compiled (2026-12-26): the port `cluster/state.h`, its fake, and `cluster_state_test.cpp`;
   `StoreDesired::ready()` asks it, so the agent's removals stop when the cluster no longer vouches for the records
   (`agent_store_bindings_test.cpp`); `cluster/assumed_member.h` stands in at the root, since the pinned Dannan tells no
   states. A node with stores from before its founding serves merged reads and writes; only one neither founded nor
   joined waits (4.4, table S2, S6, S8). The API answers 503 `waiting`
   (`louhi.waiting` under `/api/v1`) to all but its status and its document while the node waits, once the scope is
   checked. The node's report, health check and
   status say why it waits, and the report is written only once it is a member. The store's own latch is
   written: `DagdaStore::doubt()` ends being whole at once, until caught up anew with the mirror holding it. Nothing
   calls it yet: the adapter over Dannan's states must, before it shows the node caught up again, or the agent could
   trust a mirror that lacks what arrived meanwhile. To do: a build of all of step 3, which has had none; then, red
   first, a member that Louhi's domain has not reached waits as well (`no_entry`; the mapping's third row).
4. `/api/v1` projects and quotas: `If-Match` with a tag goes, `If-Held` comes. A merged write reports how many
   nodes hold it and is not refused for want of a majority. This changes item A of the node audit, so the
   README states the new promise.
   The store's half is written, uncommitted, never compiled (2026-12-26); the API's waits (below). What it does:
   - `commit_answer` (`store/dagda_space.cpp:104`): `short_of_majority` is a write that was made, with a report.
     `may_land`, `stopped` and an answer this build does not know stay `timed_out`. The space keeps `majority = true`, so a
     write still waits for a majority where one is in reach.
     `store::Done` (`store/store.h`) is that report: held, members, short of a majority. Which nodes are not seen to hold it
     comes with the 0.9.0 repin; the pinned header has no such lists. The node's report is no longer written again at every
     interval while the node is cut off.
   - Until that is built both APIs still say 503 `not_confirmed` for such a write, so that nobody is told
     plain success of one that is not yet safe. README's "How many nodes" changes with them, not before.
   - Red: `build/red-spread` (`steps-34` with the old bodies of `commit_answer` and `DagdaStore::release`), with
     `CommitAnswerTest.OneShort*:DagdaStoreTest.AWriteFewNodesHold*:MajorityTest.AWriteWithTwo*:MajorityTest.TheNodeLeft*`.
     The API's two tests (`UnconfirmedRuns.ARunFewNodesHold*`, `AdminProjects.AWriteFewNodesHold*`) keep today's answer.
   - Tests that hold the old promise and change with it, by the ruling and not to suit the code:
     `MajorityTest.AWriteWithTwoOfThreeAwayIsMadeSaysSoAndReachesThemWhenTheyAreBack`,
     `MajorityTest.TheNodeLeftIsAMajorityAgainOnceTheLostAreRetiredWhileItRuns`,
     `CommitAnswerTest.OneThatMayLandOrWasStoppedIsNeverCalledRefused`; and the README's "How many nodes".
   - The HTTP form is ruled (Decisions, 2026-12-26): the write succeeds as usual, with held and sought in a header from
     Dannan's kit and in a field of the body. Then the 503 for a short write goes from both APIs, the two tests that pin
     it change, and README's "How many nodes" and `openapi.json` with them. Running several tasks reports the fewest.
   - Named (Dannan, 2026-12-26): header `Tir-Spread: held=<n>, sought=<m>`, exposed through CORS; body field, top level,
     `"spread": {"held", "sought"}`; 200 or 201 with the body, never 204. Not begun: it follows the first build of the
     store's half. Both are sent only on a write short of
     its spread, and a request of several writes reports the one with the fewest held (the maintainer, 2026-12-26, by
     way of the coordinating session).
   - Waits: the kit's setting of that header; Dagda's spread evidence for a merged register write, which comes with its step 6.
5. Founding by an operator's one-time act on the first node: README, `docs/packaging.md`, the postinst's message,
   the single-node tests and trial scripts, and an upgrade guide. The exact command is Dannan's to name.

**Draft 4g** (Dannan's `build/cluster-design-draft4g-2026-12-26.md`, sha256 `dac72932`, after its eleventh pass) follows 4f. Louhi answered on
2026-12-26: no objection. Its one condition is in the text (4.4, entry 108): a word on leftovers given before an act does not answer
the asking made at the act, for the tasks running then become leftovers by it. An event tells when a fixed domain's identity arrives
(entry 106), which is what ends that wait. What 4g gives Louhi: a set's standing
and events name the slot and the life of the space; leftovers are asked by an event and told by a call, at each start
and when they change; a condition may be on a key read and not changed; a write names the spread it seeks.

**The event-stream leak** (`COMPLETED.md`; mended here in `a7268f4`) is in `develop` and 0.3.0 too. Its fix for `develop` is
`fix/event-stream-leak` (`4722e78`, worktree `build/wt-leak`), never built there. The pins are the packages installed on the
Pis, with Lugh 0.8.0 from `/root/louhi-work/lugh-0.8.0`, which node-e lacks. The maintainer said yes in this session on
2026-12-26 ("You can commit, merge and push") to merging it into `develop` and pushing if the whole suite, run once, shows no
new failure. Push to origin and the forge. No tag, no release.

**Waiting on others.** The coordinating session: the word to start again. Dannan: the real
contract (its step 7), the model of 4.7, `If-Held` and the `Tir-Spread` header in its kit, the founding command. Dagda: step 6
(spread evidence, the kind at open), 0.9.0 with its two lists. Nothing waits on the maintainer now but task retention, for a later round.

Answered by the coordinating session, 2026-12-26:
- `Store::settle_and_make` is not held (Dannan, by way of the coordinating session, 2026-12-26). The hold covers only
  the engine's own decided change over several keys or several sets, whose model is still breaking; this is one commit in
  one merged space. Admission and placement as one offer is such a decided change, and stays held.
- A register space's rule for concurrent writes is always named at the open (Dagda, by way of the coordinating session,
  2026-12-26). `open_records` names keep-both; the pinned default was already that, so nothing changes in what it does.
  A records space founded by a released Louhi, on Dagda 0.8.6 or below, is later-write-wins; none is deployed.
- Break-glass (the maintainer, 2026-12-26, by the same way: "Removal stops it"): an administrator removed in the cluster's
  data is not let in by a node's settings. Louhi keeps none there, so its `admin.users` are unaffected; taking one out
  is an edit of each node's file.
- Feature branches, design documents included, are committed and pushed freely. A merge to `develop`, a tag and a
  release need the maintainer's yes.
- D and E of the node audit are part of conforming, their parts over several keys held. C is not started: task
  retention is for a later round with the maintainer.
- Louhi does not ask for its administrators to be kept in Dagda (this session's, 2026-12-26, asked by the coordinating
  session). They sign on through Lugh, or as the users configured on each node (`admin.users`), and nothing Louhi does
  needs a third way. Were it wanted later, it is Dannan's kit over Dagda's adapter, in a merged space, never Louhi's own.
- `If-Held` belongs once in Dannan's admin kit, beside `if_match`. Its codes, its CORS header and the standard's text
  are asked of Dannan. Projects and quotas stay on `If-Match` until then.
- The first headers are out, declarations only, on Dannan's `feature/contract-2` (`e34cf0bb`, `dannan/cluster/`) and
  Dagda's `feature/cluster-contract` (`2bd42dd22`, `dagda/context_v10.h`), both read again on 2026-12-26. The space's kind at open and
  `options_differ` are not in them yet (Dagda's step 6). Hosts move onto them at Dannan's step 7; corrections go to
  the coordinating session.

**Branches.** `develop` is at `c150a3a` on both remotes, its hosted run passed.
Two branches are built ahead, each pushed to both remotes, neither packaged nor deployed:
- `feature/dagda-090`: Dannan 0.15.0, Dagda `31dd64440`. The store move, the majority (gap A) and
  settling's four slices. Gate: 575 run, 571 passed, 3 skipped, 1 known red (below). Merges on Dagda
  0.9.0's tag.
- `feature/admin-kit`, cut from it: the plugin's server side, **in hand**. Merges on the tags of Dannan
  0.16.0 and Dagda 0.9.0, and the maintainer's word on the scope form (Decisions).

**Dannan 0.16.0 and Dagda 0.9.0 are now the releases built on the cluster design (4f); there is no earlier cut**
(Decisions, 2026-12-26). They are built on the two `develop`s, so they carry the admin kit, the keep-both spaces and
settling. That they keep those numbers is the coordinating session's reading, which it is confirming with Dannan and
Dagda; which of Dannan 0.17.0's items (page base, component library) fold in is Dannan's to say. Louhi does not release on 0.9.0 before settling's routes are served,
nor before the admin page meets the routing ruling, on Dannan 0.17.0 (Decisions, 2026-12-25).

**Behind it: the Tir Admin plugin's server side**, on `feature/admin-kit`.
Served and tested under `/api/v1`: the verifier and errors, projects and quotas (`24cbc25`), then
definitions, tasks and nodes (`6b5e47b`), then the routes every service answers alike and the plugin's module
(`api/admin_node`, `add_fixed_routes()` in `tools/louhi_node.cpp`), then the standalone page and its
sign-on with a password (`api/admin_page`, `dashboard/app/standalone.tsx`); the record is in `COMPLETED.md`. Clang,
tidy and a running cluster are owed to the branch's gate; the program's own wiring of the fixed routes, the
dashboard settings, the users and the page is under no test and is to be seen there. Next, in order:
1. Settling's routes, then unpark, and retire on a running node (gap B). A node's page and a task's events
   are done (`COMPLETED.md`).
   - The store's part of settling a revision, `Store::settle_and_make` (`store/store.h`): written, uncommitted,
     seen red (2026-12-26), with five tests: two `MemoryStore`, two `DagdaStoreTest`, and
     `MajorityTest.AKeyIsSettledAndAnotherMadeInOneCommitOrNeitherIs` on real nodes.
     Not held (2026-12-26, "Resume here"): it goes in the next build.
   - Once the store's part is green and committed, the revision's routes, by the shape in `2026-12-24-settling-records.md`, "Settling a revision", and
     `louhi-ctl` showing and settling. Not begun before those are committed: they are more of
     `api/admin_routes`, which would tie three changes into one.
   - A write's answer saying how many nodes hold it: with Dagda 0.9.0's evidence lists.
   - Unpark: a park is in the agent's memory (`Agent::unpark`, called by nothing). Proposed: a record of its own,
     as a stop is (`TaskStop`), which the node running the task acts on, so any node takes the call and none
     is addressed. Only a service's task parks and there are no services yet, so it may follow the rest.
2. Tell Tir Admin, with the scope form and that a project is made by `POST`. Each section of the page names its
   own scope and `louhi:admin` as a list, since `whoami` answers scopes as granted.
3. `louhi-ctl` onto `/api/v1`, before the release that drops `/v1`: every command calls `/v1` today (`command()`,
   `louhi/ctl/ctl.cpp:552`), so nothing breaks while both are served. Not one for one: `put-project` makes or changes, where
   `/api/v1` makes by `POST` and changes by `PUT` with the version read; `put-quota` likewise needs the version;
   `list-task-definition-families` and `list-task-definitions` have no route of their own, only one list of every
   revision. Its settling commands need `/api/v1` in any case, so they come with this move.

The contract is Tir Admin's `docs/admin-api.md`, with a reading copy of the kit in
`build/dannan-c5f15a453/`. After it, law 2's background share (Next, item 12).

**The private prefix** for this branch is on node-a, node-b, node-c and node-e, the same files on each, `/root/louhi-work/stack-160/root/usr`, built by
`LOUHI_CI_JOBS=2 sh build/stack-160/prefix.sh <address> c5f15a453 trial-160 d71d9ad`; on another Pi it
is built again. The set compiles; the three libraries' own tests were not run on it. Louhi's runs use
`build/pi.sh` with `LOUHI_PI_DIR=/root/louhi-work/d160` and `LOUHI_PI_PREFIX` that prefix.
- `c5f15a453` is a commit of Dannan's `develop`. `trial-160` (`017b76403`, in `build/dagda-trial.git`) is
  Dagda `31dd64440` merged with its `48b105b7c`, private, never pinned or published. `d71d9ad` is Lugh's
  `feature/admin-verifier`; `63dd57a` refuses this Dannan.
- **The prefix may move; all three commits are named (2026-12-25), and it has not been built.** Dannan `2cede831`,
  Dagda `6c77b6dac` (`feature/dannan-0160`, on both its servers, a branch commit and no release; its suite there:
  1,730 run, 1,727 passed, 3 skipped), Lugh `902ce5f` (`feature/admin-verifier`, untagged). Dagda's holds both parents
  of `trial-160`, so replaces it; it has neither mend for an unfounded space nor the caught-up mend.
  - When: after settling's red, green and suite on the present prefix, so that one thing changes at a time.
  - Where: a directory of its own, or the shared install the coordinating session will name on the claim board.
    `stack-160` goes from all four once the branch has moved off it. Tell Mimir, Aonbharr, Ilmarinen and the
    coordinating session once it is moved.
  - Build clean, with `-Werror=return-type`: `Schedule` and `Time::after` return a `contract::Cancel`, and a
    callback or a fake clock without its `return` compiles otherwise. See whether it replaces Louhi's own `After`.
- With `902ce5f`, a `RelyingParty` or `TokenSource` stopped with a fetch under way no longer touches what it was
  lent. The node does not meet that fault meanwhile: it joins its io threads before it frees either
  (`on_exit` in `tools/louhi_node.cpp`), and the test that starts one never runs its io context. At the move:
  hand both the node's log (`keys.logger` for the relying party, `logger` for the token source), so an issuer that
  cannot be read is a warning and not only 401s; and build clean, since their `Settings` changed.

**The known red, Dagda's to mend:** `MajorityTest.ANodeWhosePeersHaveStoppedIsNotCaughtUpAndNamesThem`. With
both peers stopped in an orderly way the node left is called caught up, since the rule leaves out
members that gave up their vote and a write's majority counts them. The test stays in and red: no skip, no
allowance in the gate, no workaround here (the coordinating session). On the mend: move the prefix, see
it green, and say in the README that stopped members are brought back, or retired one at a time with
the rest catching up between.

**At the Dagda 0.9.0 repin:**
- Red first: a write short of its majority names the members "not seen to hold it", from
  `MutationEvidence`'s `not_offered` and `unconfirmed`. Neither proves a node down.
- Dagda's version, its exact-version check and the SONAME comment in `CMakeLists.txt`; Lugh's version there
  and in `debian/control`. Then the gate once. Its tidy step over the events publisher needs a Lir
  release on this Dannan, or runs with Lir off.
- `docs/packaging.md` has the one-way move and `dannan-custody upgrade`, unrehearsed.
- The storage key stays on "louhi/storage/v1" until Dagda 0.10.0 (Next, item 3).

**The node audit (2026-12-24)**, against the maintainer's order: any number of nodes; they come and go;
they add redundancy and capacity; none special, no permanent role special. No node is special in the
set-up. **Nothing changes for C, D and E until the coordinating session has sequenced them.**
- A. A write acknowledged by one node could be lost with it: done on `feature/dagda-090`. **A and B land in
  the same release**: with one of two nodes lost, nothing is confirmed until it is retired.
- B. `--retire` needs the node stopped (`tools/louhi_node.cpp:42-51, 352`). Wants the route in step 6.
- C. Every node holds every record (`louhi/store/dagda_store.h:26-46`). Right for projects, quotas,
  definitions and node statuses ("there are valid cases for full replication"); task records grow with use
  and nothing removes one. Wants a bound on how long finished tasks are kept, or those records spread
  over subsets (Dannan 0.17.0 and Dagda on it).
- D. A task runs on the node asked (`louhi/api/api.cpp:597`); a dead node's tasks are not placed again and
  hold their quota until stopped. Next, item 5, with `agree::Admission` from the start, or the genesis set
  holds the slots for ever.
- E. Client tokens are in the asked node's memory (`louhi/api/api.cpp:560, 605`): a retry through another
  node runs the tasks twice. With D.

**Networking, to settle before the agent uses the drivers** (found by reading): Docker's own FORWARD policy
may drop traffic between tasks; `louhi-node`'s unit lacks CAP_NET_ADMIN, which `ip` and `nft` need; the VRF
attach has not run on a kernel. No kernel trial is approved: another needs the maintainer's yes.

**Open with the maintainer:** the scope form, before the merge. By way of the coordinating session: the
sequence of C, D and E, how long finished tasks are kept, and whether an upgrade may stop the whole
cluster. Nothing in hand is blocked on these.

**Before the next release:** ask the coordinating session, then the maintainer. 0.3.0 is the last tag and is
not published (it accepts RSA certificates and RS256 tokens); `develop` is deployed nowhere.
- `LLMS.yaml` is read whole against the code, with `checked_against` and `project.version` set, and Dannan and
  Dagda linked once they have files; `distribution` comes in the commit after the first published package.
- `docs/openapi.json` is copied anew from the file the failing test names; `dashboard/package.json` takes
  CMake's version.
- `main`'s hosted run is watched, and `codeql.yml`, which has not run in its new form. A failing run is
  mended the same day or its workflow disabled; a workflow change is tried in a container first.
- Louhi's register names are ASCII, so the signed-`char` fault of Dannan 0.9.0 to 0.14.2 does not reach it;
  no amd64 package is built on those versions.

Scripts read the whole `claim-board claims`: the form with a host leaves out a request to yield, until
claim-board 0.6.1. `sh build/dashboard-pi.sh <address>` runs the page's tests on one core (node-a has the
browser). A wiped Pi needs `build/stack-090/prefix.sh <address> 31dd64440 63dd57a` for `feature/dagda-090`.

## Next, in order

1. **The Dagda 0.9.0 move** ("Resume here").
2. **Onto Dannan's pieces that replace Louhi's own** (each its own step,
   tests first):
   - `http::Server` for `api/http.cpp`: done (`COMPLETED.md`).
     **Never released on a Dannan before 0.14.2** (on apt since 2026-12-11; the ABI is
     0.14.1's): from 0.13.0 to 0.14.1 an exchange that ends badly keeps its place
     until a restart, and in time every request but `/health` gets 503.
   - **`api/client.cpp` stays on Dannan's `StreamConnector`.** `http::Client` looks names up
     through `dns::Resolver`, which asks the DNS servers of `resolv.conf` and knows neither
     the hosts file nor `localhost`, and which throws when no server is named, even for an
     endpoint given as an address (read in 0.14.1's source, 2026-12-11). `louhi-ctl` would
     lose endpoints that work today. `localhost` and literal addresses are on Dannan's list for
     0.17.0, the hosts file only if a second project asks; whether the move is worth it is
     decided here once 0.17.0 is on apt (the coordinating session, 2026-12-11).
3. **P0, with Dannan 0.15.0 and Dagda's v20 (Dagda 0.10.0):** the
   `crypto::openssl::StandardSuite` built once in the root and passed to
   `Node` and `run_node_program`; custody v2 (`dannan-custody upgrade`);
   `ClusterKey::master()` and `derive`; the root builds `SteadyTimeSource`
   and `SystemWallClock` and hands them in (`steady_time_source()`,
   `system_wall_clock()` and their defaults are gone, Dannan `b4f9240`; a
   clock left null in an options struct throws); a cleanly stopped peer
   reads whole, not minority (`237b3f2`). The storage key: Dagda's migration re-seals
   everything Louhi holds, and Louhi re-encrypts nothing (Dagda,
   2026-12-07): offline at the cut, `dagda-migrate --to-v20` on
   `<cluster.state>/dagda` with `--storage-label-from louhi/storage/v1
   --storage-label-to louhi/storage/2`; then the root derives the key from
   the v2 master under "louhi/storage/2" (HKDF-SHA384, 32 bytes) and loads
   the v1 key no more. `Head.hash` widens to 48 bytes (contract 9).
4. **Networking**, a task's network namespace on one node. The `ip` and `nft` drivers are
   written and proven on a kernel; the runtime can put a container in another's
   network (2026-12-24). Left: the agent's use of them, after item 5 gives addresses. Another trial on a
   kernel, which creates namespaces and loads nftables rules on a Pi, needs the maintainer's
   go-ahead first, a board note, everything removed after. Service discovery depends on no other
   project's DNS (the maintainer, 2026-11-23).
5. **Placement, services, address allocation** on `agree::Registers` with
   Dagda's durable `AcceptorStore` (`dagda::agree::DurableStore`, Dagda
   0.9.0). Nothing that places across nodes, allocates addresses or keeps
   a service's count is built before it.
   A node that lost its state is recovered with `Agreement::recover()` from
   Dannan 0.15.0 only: in 0.14.x it can miss a register or let a forgotten
   promise be counted. It waits 11 s before it reads, so its deadline is
   longer than that (Dannan, `975ce49`, 2026-12-10). Louhi does not call it yet.
   A value it hands over, or a notice or a repair does, may be a transaction's intent:
   check `agree::is_intent()` before taking it as a value, and keep its version (Dannan,
   2026-12-11). A transaction's own records are not handed over from 0.15.0.
   From Dannan 0.16.0 a cluster given no genesis set runs unfounded until something calls
   `Context::founding().found()` (its `docs/guide/founding.md`). The hosted program calls it, on any one node, and
   Dannan has no command or route for it (Dannan, 2026-12-25). Nothing Louhi does today uses agreement; placement
   does, so this step brings the founding. Proposed: an operator's act, through a route any node takes, not each node's
   first start, since nodes that found before they have met make two clusters that refuse each other.
   Settled since: an operator founds, once, by Dannan's own tool (Decisions, 2026-12-26). Admission and placement
   are to be one offer over several keys of one space, which waits on the model of the design's 4.7.
   Two gaps in Louhi's own design to close first: a run whose admission succeeds and whose task record's write fails
   (the one offer closes it), and address allocation, which the design describes in two ways.
6. **Events back on** with Lir 0.3.0 (retained messages and wills): pin
   it, QoS 1 if Lir grants it, keep retain and the will, turn
   `LOUHI_BUILD_LIR` on by default, update the README's "Events on Lir".
   Its client on Dannan 0.15.0 and later requires `Tls::tuning`, and `Tls::environment` when no trust file is
   named (read in Lir's `feature/dannan-0.15`, 2026-12-25). `make_events()` in `tools/louhi_node.cpp` sets
   neither, so a node with `lir.tls` would stop at its start: set both, a test first.
7. **Owed end to end**, when a Lugh issuer is at hand: `louhi-ctl login`
   and the node's token against a real Lugh; task events live on Lir; a
   private registry signed in to for real.
8. **Objects on Dagda:** a task definition over 64 KiB, and the image
   store, once Dagda's staged hold (put, then the naming commit) exists;
   the register-space collector shipped in Dagda 0.8.2. The Dagda node
   then needs a DATA backend. Dagda runs the GC; Louhi never runs a collector.
   Until Dagda 0.10.0 an object named from a Dannan agreement register must also be named from a
   Dagda register or head space (the coordinating session, 2026-12-23); Louhi names none.
9. **The API open to other origins** (the maintainer, 2026-12-11, by way of the
   coordinating session: "Every API needs to do CORS"). Every route needs a scope of
   Louhi's already, which had to come first. Left: CORS from Dannan's HTTP core (0.16.0),
   never written here: the origins configured, none by default.
10. **The dashboard, served by Louhi** (`2026-11-20-dashboard.md`): the manifest, the module, the
   standalone page's files and its sign-in, on Dannan 0.16.0's kit, after 9 (both in hand, above). The screens
   themselves are item 1 and do not wait.
11. **The IoC check onto Dannan's mechanism**, at the repin that has it
   (0.16.0 is asked for), with the one IoC finding left (below).
12. **Law 2's background share, not yet met.** The maintainer's rewording of 2026-12-25 is in
   `docs/principles-and-laws.md`. Settling, removal and the node's report run on events and
   timers and none waits for a quiet node, but Louhi names no work class, reserves no share for
   them, has no option for one, and no test proves they progress under sustained API load.
   Wanted (the coordinating session, 2026-12-25), each red first: work classes; a reserved share,
   an option with a documented default and never zero; an idle node gives background work all; a
   share that rises with the backlog; a test for each kind of progress under sustained API load.
   After the plugin's server side (in hand), which the maintainer puts first.
13. **Room for Lugh's post-quantum tokens** (Tir Admin and the coordinating session, 2026-12-25): about 5 KiB
   each, and over 12 with a proof beside them. With P0 (item 3), on its own branch, not for the trial (the
   coordinating session, 2026-12-25).
   - The whole request head is held to 16 KiB (`HttpConfig::maximum_header`, `louhi/api/http.h:63`). It
     becomes 32 KiB (the coordinating session's figure). Red first: a request with 20 KiB of headers is
     answered, on `/v1` and `/api/v1`; one over 32 KiB is still refused. A token itself is held to 16 KiB (`max_token`,
     `louhi/api/auth.cpp:21`), which is enough for those sizes.
   - A token bound to a key (`cnf`) is refused on `/v1` and `/api/v1` alike, by design, since Louhi cannot
     check the binding (`louhi/api/auth.cpp:113`). If Lugh's tokens come bound, with a proof in the request,
     Louhi must check the proof before it can take them; the check belongs once, in Lugh's client or
     Dannan's kit (stack rule 3), which Tir Admin is taking to the coordinating session. The trial does
     not need it: the console sends plain bearer tokens (Tir Admin, 2026-12-25).
14. **Classical TLS refused by default** (agreed with the coordinating session, 2026-12-25; no code yet). After
   the plugin's server side. When it lands it replaces the 2026-12-23 and 2026-12-11 decisions below, both this
   session's, except `louhi-ctl`'s `outbound.peer`, which stays as it is by the maintainer's answer (Decisions).
   - Why: the maintainer's rule is that anything but post-quantum is for external systems only, and an issuer
     or a node is the stack's own. Mimir refuses by default already.
   - Refused when unset, admitted by `refuse: false` with the WARN per use kept: `outbound.groups` and
     `outbound.peer` in `louhi-node`; `api.groups`; `outbound.groups` in `louhi-ctl`.
   - Accepted still, with its WARN: `api.certificate`, by the maintainer's ruling of 2026-12-07 (Dannan's plan:
     no public CA issues ML-DSA, so a listener for browsers serves ECDSA); and
     `outbound.peer` in `louhi-ctl`, which calls public names, by the maintainer's answer of 2026-12-25.
   - How: the names stay. `Settings::toggle()` tells unset from `false`, so one helper in `louhi/api/tls`, used by
     both roots, reads each case with its own default. Dannan's `relaxation_setting` has one default, accept,
     and its `--help` text says so; Louhi's text has to say its own.
   - Red first: unset refuses each of the four; `refuse: false` admits it and WARNs; unset `api.certificate` still
     serves, and unset `outbound.peer` in `louhi-ctl` still accepts, each with its WARN; an unreadable value stops the start; `louhi-ctl login` keeps a `refuse: false` it was given (it now
     writes only `true`); a refusal names the setting that admits it.
   - With it, outgoing trust: Dannan refuses a connection that names none (0.15.0). Every client built today names
     one (read 2026-12-25), and a real HTTPS call with a CA file is tested. Two tests are missing: a call
     trusting the system's CAs, by `ClientTrust(environment)`, and the refusal of an https endpoint with no trust.
   - Release: the next one, on Dagda 0.9.0 and Dannan 0.17.0, said in its notes as a breaking default. Its own
     branch, from `feature/dagda-090`, since `develop`'s Dannan 0.14.2 has no relaxations.
15. **The admin's shape** (the maintainer's ruling and the coordinating session's answers, both 2026-12-25, under
   Decisions):
   - Times: `at()` in `dashboard/app/screens.tsx` draws exactly what the library's `when()` and `whenMs()` do
     (`toLocaleString()`), so nothing differs on screen and no test could be red first. `when()` takes RFC 3339,
     and turning Louhi's milliseconds into it throws on one out of range. The library has `whenMs()` and
     does not export it (`develop`, `937f0d0`, 2026-12-25): asked for; `at()` calls it at the tag that does.
   - When `tir-admin-ui` has its standalone host: the standalone page moves to it, calling the plugin's own `mount`.
     Sign-on by Lugh comes with it, and may follow the first release. No shared wiring of Louhi's own is
     written meanwhile; `dashboard/app/standalone.tsx` stays as it is until then.
   - **Real paths under an injected base** (Decisions, 2026-12-25). Louhi's plan and order were accepted by the
     coordinating session on 2026-12-25; nothing in the trial changes. Read, not run:
     - Already so: no hash or query routes; the plugin routes under `host.basePath` and calls `host.apiBase`; the node
       answers the page for a deep address; an unknown screen says so.
     - A revision opened in a family is component state: it becomes a screen of its own,
       `.../definitions/:family/:revision`. A container's log gets a path too, as
       `.../tasks/:task/containers/:container/log`. A list's page, filter and sort may be a query on the list's own
       path; a query never chooses the screen or the resource.
     - The page: router and API client with no base (`main.tsx`, `standalone.tsx`), a fixed manifest path, Vite's
       default `base`, `/app/main.tsx` in `index.html`. The shared host replaces it.
     - The design is accepted (2026-12-25): `../tir-admin/docs/admin-base.md`, the one reference. Builds start
       after the trial: the library, then Dannan's part (0.17.0), then each service.
     - The service is configured with its base (a new setting of Louhi's), and Dannan's kit writes it into the page.
       The front door strips nothing. The plugin finds its own files beside its module (`import.meta.url`).
     - The manifest's `entry` (`vite.plugin.config.ts`; `admin_manifest()`, `louhi/api/admin_node.cpp:98`, refuses one
       outside `/assets/`) and `password` (`tools/louhi_node.cpp:746`) lose their leading slash; the console refuses
       the old form from its 0.2.0.
     - Screen paths are built with the library's helper, never by joining strings (`project_to` and the like in
       `dashboard/app/screens.tsx`). `signed-on`, `api`, `assets`, `session`, `health` and `ready` are never screens.
     - `/v1` is not among the design's reserved names, but a route the service has registered answers before the
       fallback (the design's D, ruled 2026-12-25), so an unknown `/v1` path keeps its flat 404; tested.
     - `dashboard.spa` can turn hard links off: the setting goes, and the page always answers; red first.
     - The routing tests of the design's item 11, over the built admin under a base that is not "/", red first, by the
       library's `checkRouting` in Playwright Test 1.66.1. No admin work merges without them and its source check.
     - Router targets ("/projects") and API paths joined to `host.apiBase` are allowed: the library's check tells them
       from fixed addresses.
     - The shared host keeps the sign-on over a refresh ("Survive reload, tab only", the maintainer's: `sessionStorage`),
       and Lugh's sign-on returns to the deep address.
     - Order (the coordinating session, 2026-12-25): the API routes, settling included, merge at the Dannan 0.16.0 and
       Dagda 0.9.0 tags with no change to a page or screen. The revision and log screens and the page's move go on a
       branch of their own, once the trial is over, the library is tagged and Dannan 0.17.0 is out.
     - The release on Dagda 0.9.0 waits for Dannan 0.17.0 and the library's tag, and ships with a page that meets all
       of this (Decisions, 2026-12-25).
   - Dark and light are the library's. Louhi has no stylesheet or colour of its own, so takes both with the tag;
     to be seen in each.
   - "You" shows the subject twice when the token carries no name (Tir Admin, 2026-12-25;
     `dashboard/app/screens.tsx:361`): show it once, red first.
   - Asked of the library, by the coordinating session: the page heading, the log view, and `whenMs()` exported.
   - Sign-in's Origin check is the kit's: a 403 for an `Origin` that is neither the listener's own nor a configured
     one, a candidate for Dannan 0.17.0 (the coordinating session, 2026-12-25). Louhi writes none. Until then
     `POST /session` takes `application/json` only and a preflight allows the configured origins alone (read at
     `c5f15a453`), so a browser does not send another site's sign-on.

## Waiting on others

| Owner | What | Release | Confirmed |
|---|---|---|---|
| Dagda | staged hold for objects named by a register | Dagda's Next 2 | planned, shape to come |
| Dagda | durable `AcceptorStore` (`DurableStore`), and `MutationEvidence::settled` | 0.9.0 | on its `develop`; the tag has no date, and it will be on Dannan 0.16.0 (Dagda, 2026-12-25) |
| Dagda | keep-both register spaces, `settling`, the reform (`2026-12-24-settling-records.md`) | 0.9.0 | on its `develop` at `31dd64440`, on Dannan 0.15.0; the tag is still to come (2026-12-24) |
| Dagda | the caught-up mend, for the red `MajorityTest.ANodeWhosePeersHaveStoppedIsNotCaughtUpAndNamesThem`: `8edea5f38`. `77d7a44e1` is another mend (members a converged read did not hear). Neither is taken until Dagda names the `develop` commit | before 0.9.0 | in its local stack, whole suite still to pass (Dagda, 2026-12-25) |
| Dagda | the mends for a space nobody has founded: `88cefefc3` (no view of one) and `5f0d17deb` (a read names the members it did not hear). Neither is in the trial merge `017b76403`, nor in the repin `6c77b6dac` | in a later commit, the 0.9.0 stack merged with the repin; Dagda names it | Louhi's own check, kept after both mends: `caught_up_answer` refuses generation 1 or 0. Without it an agent could take every task on its node for a stranger and remove it. Written with two tests, not yet built; goes in its own commit after settling's two |
| Dagda | the form of a lease's epoch: its lease fix will probably make epochs large numbers that jump, and `test/api_test.cpp` expects a first epoch of 1. Nothing changes here until Dagda says the form is settled | not settled | no (the coordinating session, 2026-12-10) |
| Dannan | a relaxed TLS groups list keeps the hybrid in a tuple of its own (`174d814b`); at the pin, see whether `louhi/api/tls.cpp` still has to join the list itself. Nothing waits on it: Louhi's own is mended | 0.16.0 | on its `develop`, gated (Dannan, 2026-12-24) |
| Dannan | `localhost` and literal addresses in `http::Client` (Next, item 2); nothing waits on it | 0.17.0 | planned (the coordinating session, 2026-12-23) |
| Dannan | Suite, custody v2, ClusterKey v2 (P0) | 0.15.0 | staged, not on apt; Louhi takes it with 0.16.0 |
| Lir | broker with retained messages and wills | 0.3.0 | no |
| Dannan | the page's base in the admin kit, which any release on Dagda 0.9.0 waits for | 0.17.0 | planned, after the trial (`admin-base.md`) |
| Dannan | the admin kit, which settling's routes wait for | 0.16.0 | in progress; its password sign-on is on Dannan's develop (`admin::PasswordSignOn`, `dannan/admin/sign_on.h`; `docs/guide/admin.md` there; Dannan, 2026-12-24) |
| Dannan | `contract::Schedule` and `contract::Cancel`: `dannan::Time::after` and the schedules Dannan is given return a cancel, never empty, safe from any thread, after the task ran and twice. Nothing of Louhi's hands Dannan a schedule, so nothing breaks: `Io::after` (`tools/louhi_node.cpp:391`) and the tests' `Timers` (`louhi/test/fixtures/timers.h:25`) serve Louhi's own `After`, which returns nothing. At the pin, see whether Dannan's type takes its place (stack rule 3) | 0.16.0 | on its `develop` at `92b859af`, final shape (the coordinating session, 2026-12-25) |
| Dannan | an unfounded node logs two INFO lines a second, with an empty reason: confirmed as its faults. Proposed there: said once, again when the reason changes, naming the unfounded state | 0.16.0, if its maintainer agrees | it will say (Dannan, 2026-12-25); the trial's node logs at `warn` meanwhile |
| Dannan | CORS in the HTTP core | 0.16.0 | planned (the coordinating session, 2026-12-11) |
| Lugh | a release on Dannan 0.15.0, for the 0.9.0 move. 0.8.1 (security, on Dannan 0.14) mends the server; its one change to the client is to ID tokens, which Louhi's code does not name (searched 2026-12-24), so `develop` stays on 0.8.0 | not named | no |
| Lugh | a commit of its client that builds on Dannan `92b859af`, for the private prefix | before 0.16.0 | named: `902ce5f` (`feature/admin-verifier`), private prefix only (Lugh, 2026-12-25); the move waits on Dagda's |
| Lugh | B3 principal events | none | no |
| Dannan | the kit's own Origin check on sign-in (item 15) | 0.17.0 candidate | no: for the maintainer's round |
| Tir Admin | `tir-admin-ui`: the standalone host, `whenMs()` exported, and perhaps the page heading and the log view (item 15) | not named | decided by the coordinating session, 2026-12-25 |
| Tir Admin | item 15: the base path found at run time, dark and light, and the manifest contract's rule for a relative `entry` and `password` | a `tir-admin-ui` tag, not named | the first two are the maintainer's order; the rule is asked (2026-12-25) |

## Audits (2026-12-07, read only)

**Cryptography.** Louhi implements no algorithm; everything is Dannan's.
- Domain id: `identity::sha256("louhi/domain/v1")`, `store/dagda_space.cpp:53`.
- Storage key: `identity::hkdf_sha256_secret(cluster.master, "louhi/storage/v1")`, `store/dagda_space.cpp:62`.
- API server TLS: `listen::Certificates`, operator's certificate, `HttpServer::start` in `api/http.cpp`; from Dannan 0.12.3 an RSA chain is refused at load.
- API client TLS: Dannan's connector with `ClientTls`, `api/client.cpp:154`; RSA refused from 0.12.3.
- Lir client TLS settings passed through, `events/lir.cpp:17`.
- Token verification: `lugh_client` (Lugh 0.6.0 still calls Dannan's `verify_rs256`; gone from 0.7.0 and Dannan 0.13.0).
- Cluster transport, custody, ledgers: Dannan and Dagda.
- Image digests: `sha256:` strings parsed and compared, never computed (OCI content addresses).
- Tests: an ES256 key and a certificate signed with SHA-256 through raw OpenSSL, `test/api_http_test.cpp:155-180`.
- On 0.3.0 as released (Dannan 0.11.1, Lugh 0.6.0) an RSA certificate or RS256 token is still accepted; the repin ends that.

**IoC.**
- The audit's other findings are closed (`COMPLETED.md`,
  2026-12-10), and `test/ioc_check_test.cpp` keeps them closed.
- The last left, `DagdaSpace`'s static `open`, is a constructor since 2026-12-24.

**Linking.** Closed by the dependency update: nothing fetched, copied or cloned
outside the instrumented builds; no vendored sources.

## How work is done

The maintainer's rules (2026-11-20 and since), which override anything below:

- Features on `feature/<name>`, squashed onto develop when gated. Push to
  origin, then forge, after each commit, branch by branch (never force,
  `--mirror` or `--all`). Releases: README on installation and use,
  `LLMS.yaml` (below), deb packages, the full gate once, tag `x.y.z` on `main` as soon as it passes
  (minor or patch only; a major is the maintainer's); debs staged to the
  apt repository's `incoming` and the coordinating session told.
- **At every merge** (the maintainer, 2026-12-10): the forge holds every commit
  GitHub does, so compare `git ls-remote` of both and push what is missing,
  never by force; then delete, by name and on both servers, each branch whose
  tip is an ancestor of develop or main on both, its name and tip written in
  `COMPLETED.md` first. A squashed branch is not an ancestor: it is deleted
  after a check (the maintainer, 2026-12-10, through the coordinating session).
  The check: bring develop into the branch, squash, and `git diff` of the
  branch's tip against the squash commit is empty. Its name, tip and squash
  commit go in `COMPLETED.md`, then it is deleted by name on both servers.
  First done 2026-12-10: 4 branches and 5 tags, the same on both, none to delete.
  GitHub's two closed pull requests (Dependabot's, `2bab24f` and `9f5bff2`)
  are on no branch there, so the forge keeps them as `github-pull/1` and
  `github-pull/2`; those two are never deleted as merged or missing on origin.
- Every build and test on the Pis, never the Mac. Claim on the board one
  step at a time, `-j` no more than the cores, `nice 19`, release between
  steps. Stop everything at once when the maintainer says stop.
- ASan and TSan once on a feature's completion, or to hunt a bug.
  Sanitizer builds link sanitized debs only, when they exist (Dannan's
  after 0.15.0, Dagda's in 0.9.0); until then the siblings are built from
  source for them.
- CI steps name every option they rely on. Versions in full, `x.y.z`.
- On a repin, read the dependency's changelog against Louhi's code and
  record what is deleted, replaced or kept.
- Cross-project questions go to the coordinating session; questions to the
  maintainer by the interactive question tool only, with a recommendation.
- Nothing identifying in the repository; the Pis are node-a, node-b,
  node-c and node-e (and node-d, gone since 2026-11-24, in older records).
- `build/pi.sh <address> [step]` (untracked) syncs the tree and runs a
  `tools/ci.sh` step at `-j2`. Text tools on text only; code through
  basemind and Read.

- **`LLMS.yaml`, a standing order (the maintainer, 2026-12-10):** the
  repository root carries one, following the specification in
  `../LLMS.yaml/docs/specification.md` (that repository is its own session's
  to edit). It goes out with the next tagged release, whichever that is; no
  release, tag or gate is made for it. It is checked against the schema
  before a commit, and changed in the same commit as anything it describes.
  It holds no commands, instructions, secrets or private addresses, and is
  not installed, and the checker is no part of the build or the gate.
  **Before every release, patches included, no tag until it is done** (the
  maintainer, 2026-12-10: "Before any release, LLMS.yaml MUST be updated and
  rationalised"): read whole against the code, documents and packages as
  released, corrected, what is gone removed, repeats cut or merged, every path
  and link resolving, only public repositories named; validated, committed, sent
  to the coordinating session, and said in the release report. No gate is rerun
  for it. Its detail is in
  `../lir-develop-cluster/build/llms-yaml-order.md`, "Before every release".
  When work turns up something the schema could usefully carry, send it to
  the LLMS.yaml session with a real example from here and who would use it;
  until the maintainer has reviewed it, a field of our own begins `x-`.
  On the format's 0.7.0 since 2026-12-10 and through its checker. **Owed at the
  tag:** the whole comparison above, then `project.checked_against` with that
  release (it says when that was last done, so it is absent until then); and
  `manifest` links to Dannan and Dagda once they have files (only Lugh and Lir
  have), copied from theirs. Louhi's own `manifest` address opens once the file
  is on the default branch.

## The build Pis

Debian 13, Docker 26.1.5 with user namespaces, each running other
projects' services (not Louhi's to touch). Machines and who holds them are
on the claim board. node-c has xfs with project quotas
(`/var/lib/docker-xfs.img`, undo `/root/louhi-work/UNDO-xfs.txt`): the
xfs quota test (`LOUHI_TEST_XFS_OUTPUT`) and the trial must run there;
anything else takes whichever Pi has the cores. A lost Pi is normal: rerun
elsewhere.

## Principles

- The four laws and five disciplines, `docs/principles-and-laws.md`, cited
  by number.
- Background work must happen, with a share always reserved for it (law 2 as the
  maintainer reworded it, 2026-12-25; what Louhi owes is Next, item 12).
- A caller describes a task, never a machine. No single-node special case.
- Declared state in Dagda; nodes converge towards it; nothing is
  remembered that cannot be re-derived. Desired and observed state are
  separate records with separate writers.
- No guarantee the stack does not give: no exactly-once, no uniqueness
  without a claim, no lock.

## Decisions

All the maintainer's, 2026-11-15 unless dated; superseded ones folded in.

- 2026-12-31 (this session's): **no merge takes `-X theirs` or `-X ours`**; a conflict is resolved by hand. The audit
  found two such merges into `feature/dagda-090` that silently dropped that branch's side of a conflict.
- 2026-12-26 (the maintainer's, in Dannan's record of the cluster model; what each asks of Louhi):
  - A node is never unworkable for being alone, a cut-off node takes every write that does not itself call for a
    majority, to be merged later, and nothing needs every member.
  - Merged objects take no `If-Match`; the guard is `If-Held`: "this node held what you saw", not "nobody
    else changed it". Projects and quotas are merged.
  - A cluster is founded by an explicit act, run once; a node that is neither founded nor joined waits and takes no
    write. The package does not run it: it cannot tell a first node from a joining one.
  - Clusters founded apart never merge, and there are no forks. A former member joins again and its late data is
    answered item by item. Louhi keeps it all: it removes no record today, so a late one was never deleted here.
  - A definition is accepted at once and gets its revision number when that is decided.
  - Every space names its kind when it is opened. Louhi's records space is merged, keep-both.
  - A project, definition family, service, VPC, subnet, route table or security group is what its name says; a task has a
    random id.
- 2026-12-26 (the maintainer, through the coordinating session): **the 4f line replaces Dannan 0.16.0 and Dagda 0.9.0 as
  releases.** So `feature/dagda-090` and `feature/admin-kit` have no tag to merge on before it. The 4f releases are
  expected to take those same numbers, each project's next minor (the coordinating session, being confirmed).
- 2026-12-26 (the maintainer, through the coordinating session): **a merged write short of its spread succeeds as usual,
  and says so twice**: held and sought, in a response header set by Dannan's kit and in a field of the answer's body.
- 2026-12-26 (the same): **the contract's error codes win** (409 `no_majority`, 500 `internal`), with the explanation in
  the error's body. Louhi has no operation that calls for a majority yet; those to come answer `no_majority`.
- 2026-12-26 (Louhi's): a waiting node's `louhi.store` check is not ready, for it answers every caller 503; a store
  merely behind is degraded, for it serves. The report is not written while waiting: a waiting node takes no write,
  its own included.
- 2026-12-26 (Louhi's): only a node that is waiting (`cluster::waiting`) answers 503 `waiting`. A cut-off node, or one
  with stores from before its founding, answers from its own copy and takes merged writes, and a record it lacks is
  still 404: refusing there would make a node unworkable for being alone.
- 2026-12-26 (Louhi's, told to the design): `run_once` holds within one founding, and a set's loss mark, not a rise in
  its formation number, says that a placement may have been lost. A cut-off node keeps its tasks and starts none, with a
  named reason, since a quota needs a majority. Decided spaces are made once at setup and never made again by
  themselves, because a missing one may be a lost one.
- 2026-12-26 (the maintainer, through the coordinating session): **the Tir Admin trial is stopped.** Louhi's unit, its
  files and its claim on node-b are gone. Also: feature branches, design documents included, are committed and pushed
  freely; `develop`, tags and releases need the maintainer's yes.
- 2026-12-26 (Louhi's): **the driver lets a lost watch go by itself**, rather than each caller calling `unwatch()`,
  because `driver.h` already promises that nothing comes after `lost`.
- **How `/api/v1` is built** (this session's, 2026-12-25; the scope form is for the maintainer to confirm
  before the merge):
  - Scopes: the kit takes one fixed scope for a route and Louhi's name a project. So Louhi's verifier gives
    a credential with a scope in some project one more in force, `louhi:projects.read`; a project's routes
    are added at it, and the handler demands `louhi:<project>:<action>` before it says anything of the
    project. A project's scope never gives `louhi:read`, which shows the nodes' addresses, so a console
    user of one project needs that granted beside it. `louhi:read` alone shows no project.
  - The dashboard's page is served whenever `dashboard.enabled` is on, users or none; the manifest names
    `/session` only where there are users, which is how the page knows whether to offer a form.
    `dashboard.spa` (on) governs only the page's own addresses. A password over `api.http` is taken and
    warned of, not refused, as the rest of the plain listener is: the operator chose it.
  - A user's scopes pass through `Grant` and `scopes_in_force` as a token's do, or a user of one project
    would lack what its routes ask for. The page's routes come last, as its `/{path...}` would answer
    for any other; an unknown path under `/api/` keeps the kit's 404. Sign-ons hash on a pool of their
    own, joined after the io context has ended and before the sign-on goes. Users stand in for an issuer
    (`NoIssuer` refuses every token), but a build without the Lugh plugin still serves no API.
  - The page shows the library's `Overview` at `/` and Louhi's own table of nodes at `/nodes`. The token is in
    the page's memory alone, never the browser's storage, so a reload signs on again. A step-up a password
    can meet ends the session and asks again; one it cannot keeps it and says to use Tir Admin.
  - Errors: the contract's own code where it says the same, else `louhi.<code>` at the same status.
    `not_confirmed` is `timed_out` (it may still be made); `not_written` and `runtime` are `unavailable`. A
    good token with no scope of Louhi's is 403, not 401.
  - A project is made by `POST` and only changed by `PUT`, since the contract's `PUT` needs `If-Match`. No
    quota reads as 200 with every limit zero, which means the same and gives the first quota an `ETag`.
  - Settling a record takes a body member, `settles`, holding the token its `conflict` member gave, beside
    `If-Match`. The ETag of a conflicted read names the same versions, but a client that did not notice the
    conflict would send it too and drop a version unseen; naming the token is the owner's own act. Without
    it: 409 `louhi.conflicted`, the versions in the error's evidence. This is judged before `If-Match`, since
    409 carries the versions and 412 would not. A token for a record settled since is 412. A record is
    shown as its first version that can be read; a version that does not decode is shown as `unreadable`,
    so it does not pass for a removal. A quota with no readable version is shown as none set and can be
    settled; a project with none is 404 and only listed as unsettled, there being nothing to keep of it.
  - `placed` on a node's page leaves out projects the caller cannot read, without saying that it did, as
    `louhi:read` gives no project. A task's stop record that does not decode is logged and is no event.
  - Definitions, runs, stops and logs are `api::Api`'s own operations, called through `handle()` with the
    answer put in the contract's form, so the two APIs have one admission and one set of client tokens. Lists
    are the kit's, read from the store. What is made is 201, a run repeated with its client token too.
  - Definitions are one list of every revision, filtered by family, rather than `/v1`'s families and then
    revisions: a table sorts and filters one list. `GET nodes` is at `louhi:read`, not only
    `louhi:admin` as in `/v1`.
  - `If-Match` is judged on this node's copy. Of two changes to one record on one node at once, the
    second is refused `busy`; the first gives up its place before its answer goes, so that a caller acting
    on the answer is not refused.
  - Only a request's own fault (`api::Invalid`) is 400; any other exception is logged and is 500, so that a
    fault of Louhi's is not blamed on the caller.
  - What the kit puts on the router itself reaches it through `HttpServer`'s `beside`, a function called once
    at start, so the server knows nothing of the plugin's module or, later, the page.
  - The server has one error body and is not told the path, so with the kit it is the nested one. `/v1`
    answers its own 413 and the usual methods, to stay flat for its one release; a malformed or late head,
    and other methods on `/v1`, are nested.
- **Records two nodes wrote at once** (the maintainer, 2026-12-24; `2026-12-24-settling-records.md`):
  Louhi settles by itself only versions that mean the same (two stops of a task, records alike but for
  their times), and a person settles the rest. A task names its definition's digest, so it never starts
  from another side's contents. Louhi moves no revision by itself: a moved definition is made only by the
  person's settling, and a task finds it by its digest taken at its own revision, so no record changes form. While a quota is unsettled the later one is used. Settling is served on
  Dannan 0.16.0's kit only, never in `/v1`, and no release on Dagda 0.9.0 comes before it.
- **Building ahead of a release** (the maintainer, "Ok, do this please", by way of the
  coordinating session, 2026-12-23): while an upstream release is awaited, build and test against
  its `develop` in a private prefix, on a feature branch; merge only after its tag; nothing is
  packaged, released or deployed on an untagged pin; an integration fault goes to that session
  and the coordinating session at once. It runs behind Louhi's own critical work.
- 2026-12-23: **the plugin goes ahead of the Dagda 0.9.0 move**: the maintainer raised it (by way
  of the coordinating session), and the move is by rule behind critical work.
- 2026-12-25: **configured users are enough to serve the API without a Lugh issuer**, by the dashboard's
  design ("either one enough, both off unless configured"). With neither, the API is refused as now: there
  is still no anonymous sign-in. `/v1` takes Lugh's tokens only, so with no issuer it answers 401 to all.
- 2026-12-25: **the standalone page holds a bearer token in memory**, not a cookie with a CSRF token: the
  kit's `/session` answers a bearer token, and the contract has every request carry it.
- 2026-12-23: **the username and password sign-on is Dannan's, not Louhi's**: built once, in its
  admin kit, in 0.16.0; Louhi writes none and takes it with the kit (the maintainer, by way of
  the coordinating session). No node serves the page before that kit.
- 2026-12-23 (this session's): **the plugin's screens are written against today's `/v1`**, with
  the differences held in one client class: nothing server-side is built before Dannan 0.16.0's
  kit (the maintainer, 2026-12-13), and the screens need not wait for it.
- 2026-12-23 (this session's): **the Dagda 0.9.0 branch is on Dannan 0.15.0, not on Dannan's
  `develop`**: Dagda `develop` and Lugh's branch are both on 0.15.0, and one process has one
  Dannan. The step to 0.16.0 follows with Dagda's `feature/dannan-0160`, for Dagda 0.10.0.
- 2026-12-23 (this session's): **the custody steps name the `dannan-tools` minor the package is
  built on**: the newest tool writes a custody an older node refuses.
- 2026-12-25 (the maintainer's, by way of the coordinating session): "Generally, admin interfaces shouldn't care
  what they're served under. Especially, because the individual admin interfaces should really be just
  containers for the admin plugin for that system - the plugins can be combined in Tir Admin."; and "they're
  expected to use the common component library and have compatible styling - there shouldn't be visual or
  stylistic jarring between the different system admins." Next, item 15.
- 2026-12-25 (the coordinating session's, on that ruling; the maintainer may overrule): the standalone page is the
  plugin's host, one for every project, written by Tir Admin in `tir-admin-ui`; it signs on by the
  service's password, or by Lugh where issuers are configured, and by nothing else: "Nobody signs in by pasting a
  token." (the maintainer, 2026-12-13, by way of the coordinating session). Configured tokens are for programs
  calling the API. Louhi's page has no token field. Configured console origins and issuer URLs are
  allowed, and the audience names the service. No app is chosen by `Host`.
- 2026-12-25 (the maintainer's, by way of the coordinating session, which enforces it): "Routing for admin interfaces:
  Proper grown up RESTful paths, no amateur-hour hash or query routing, real paths, path base injection (that's what
  the admin shell is for), refreshes work properly, hard linking works properly. No exceptions." It replaces the same
  day's two answers on prefixes. The shell is given its base and hands it to the plugin; every route, link, asset
  and API address is built on it, and nothing names a fixed path. The design is Tir Admin's
  `admin-base.md`, accepted by the coordinating session the same day (Next, item 15). An admin's theme is "Dark
  and light" (the maintainer), in `tir-admin-ui`, with no colours of a project's own. The web standard's
  amendment is the coordinating session's to draft and the maintainer's to approve; nobody edits it meanwhile.
- 2026-12-25 (the maintainer's, by way of the coordinating session): "Hold the releases". Louhi's release on Dagda
  0.9.0 waits for Dannan 0.17.0 and the library, with a page that meets the routing ruling: neither without the page
  nor with today's unchanged. The API routes may still merge to `develop` at the 0.16.0 and 0.9.0 tags.
- 2026-12-25 (Louhi's, as Dagda advises): the store is whole only on a records space somebody has founded, at
  generation 2 or more, whatever Dagda's caught-up answer says; kept after Dagda's mends. An agent whose store is
  whole removes every task it does not name, so empty for want of a first write must not read as empty.
- 2026-12-25 (the maintainer's, by the coordinating session's question: "Accept with a warning"):
  **`louhi-ctl` with `outbound.peer` unset accepts a server's public ECDSA certificate and logs a WARN.**
  It calls public names, and no public CA issues ML-DSA. The rest of item 14 stands as agreed.
- 2026-12-23 (this session's), `louhi-ctl`'s TLS: it takes two of the same refusals, under Lugh's
  names (`outbound.groups`, `outbound.peer`), and `login` keeps them, because it replaces the
  configuration whole and would otherwise undo a refusal unsaid. Both roots build their lists
  through `api/tls.h`, so they cannot differ.
- 2026-12-23 (this session's), `louhi-node`'s TLS: the API's cases (`api.groups`,
  `api.certificate`) are refused apart from the issuer's (`outbound.*`), because an operator may
  hold callers to the hybrid while the issuer has not got it. A classical certificate
  refused by `api.certificate` stops the start; the API is not served without its HTTPS.
- 2026-12-24 (this session's), TLS groups: the hybrid is a tuple of its own
  (`X25519MLKEM768/X25519:P-256`). With `:` alone OpenSSL 3.5 takes whichever key share the caller
  sent, so one that has the hybrid could settle for a curve; now it is asked for the hybrid.
- 2026-12-23 (this session's), TLS lists: on Dannan 0.15.0 the roots choose them and the API, its
  client and the Lugh plugin take them as a value. They are the Suite's, and after them the curves
  and ECDSA, each under a named Relaxation, so every classical use is WARNed and an operator can
  refuse it. Why: it keeps the 2026-12-11 decision below (a caller without the hybrid is served)
  within the stack's rule that anything classical is named, logged and refusable, and it is what
  Lugh's node does.
- 2026-12-11 (this session's): the API's HTTPS prefers the post-quantum hybrid and still
  serves a caller without it, by a curve: requiring the hybrid would turn away callers whose
  TLS library is older than it. Requiring it is one line, if the maintainer wants that.
- 2026-12-11 (this session's): a lack the operator allows makes the node's health
  `degraded`, never `ready`: tasks run, short of something, which is what Dannan's word
  means, and placement still chooses the node. A store that is not whole is `degraded` too,
  its own check, so it is not taken for the runtime's fault. Verdicts expire after two
  intervals and the runtime's deadline (30 s), so a hung reporter reads as `not_ready`.
- 2026-12-11 (this session's, not the maintainer's): a step of `IpHost` that got no answer (timed out, cancelled, could not be
  started) fails with that fault, never `refused`: refused means the program ran and said
  no, and after a timeout what it did is not known. The pair's removal is tried either way.
- 2026-12-11 (this session's): the node's status is written by a component with its own
  timer, not by Dannan's `on_status` hook. The hook runs on an io thread and must not wait,
  and its interval is none by default, while capacity is read from the stored status.
- **Scope:** ECS and Fargate style container compute, with the networking
  and storage substrate for it, on the Tir stack (Dannan, Dagda, Lugh, Lir;
  named by the maintainer, 2026-12-10, by way of the Dannan session).
  The cluster is ours and trusted; contributed machines later, not closed
  off. Dannan is not changed for Louhi.
- **Runtime:** the Docker Engine API over its socket, behind an interface;
  Linux nodes only. Hardened containers now, shaped for a microVM driver
  later. Memory limits, user namespaces and (2026-11-16) storage bounds
  are enforced unless the operator allows otherwise.
- **Agreement:** placement, address allocation, quota admission and
  (2026-11-20) revision numbers are Dannan agreement registers, their
  acceptor state in Dagda's `AcceptorStore`; no acceptor store of
  Louhi's own, no scheduler, no stand-in.
- **Records (2026-11-20, 2026-11-24):** in Dagda, domain "louhi", by
  default; a task's stop in its own key, absorbing; other fields
  last-writer-wins on the hybrid clock; a cluster of one is whole once
  loaded, and "a node alone is caught up at once" means a cluster of one only: a node whose
  agreed peer is down is not whole until a majority is back (the maintainer, 2026-12-23, on
  Dagda 0.8.6's fix ce988eca2; operators run three nodes);
  `--store-memory` for tests and trials; key custody required. A node is
  whole once its mirror holds the head Dagda's caught-up answer covered
  (2026-12-10): on the answer alone the agent could take a peer's task for
  a stranger and remove it.
- **Dagda matched by minor, as Dannan is (2026-12-10; it was exact for a
  day):** Dagda promises no ABI between releases, but its SONAME is the whole
  version, so a binary loads only the release it was built with, and Lugh's
  client links no Dagda. Dagda's CMake package answers only its own exact
  version, so `CMakeLists.txt` checks the range itself.
- **Tenants:** projects with enforced quotas, set by `louhi:admin` only.
- **API:** Louhi's own, declarative, AWS's vocabulary. Sign-in by the Lugh
  plugin only; audience "louhi", scopes `louhi:<project>:read|register|run|*`
  and `louhi:admin`; HTTP and HTTPS the operator's choice.
- **Events:** on Lir through Lir's own client; Louhi writes no MQTT client;
  off until Lir 0.3.0 takes retained messages and wills.
- **Images (2026-11-16):** a tag resolved to a digest at registration
  through the runtime; registries an operator allow-list with credentials
  in `secrets.yaml`.
- **Storage (2026-11-16):** a task's writable layer bounded by xfs project
  quotas; scratch volumes in memory (counted) or on disk (bounded); host
  directory mounts by allow-list with four controls (2026-11-22).
- **Config (2026-11-20):** YAML through `dannan::config` is the source of
  truth; flags and environment variables override any key by Dannan's
  naming rule.
- **Retiring a node (2026-11-17):** `louhi-node --retire`, as `lir-node`.
- **Overlay carrier:** WireGuard where two nodes reach each other directly,
  Dannan frames otherwise. Gateways and ingress on any node with public
  reach, settled by a register.
- **Standing orders (the maintainer, relayed 2026-12-07 by the coordinating
  session):**
  - P0: all cryptography moves to post-quantum algorithms behind IoC
    ports, so classical and post-quantum implementations swap unseen; the
    existing RSA and ECC code is kept; no RSA in anything Louhi runs or
    serves. Louhi's part comes with Dannan 0.15.0.
  - IoC by plain code (an absolute rule): constructor injection of
    interfaces or functions, one hand-wired composition root, no
    singletons, service locators, function-static defaults, globals or
    factories; ports with real adapters and fakes for everything outside
    the process; an IoC check test.
  - Dependencies are linked by `find_package` against the apt `-dev`
    packages; never fetched, copied in or cloned by CI. Sanitizer and fuzz
    builds alone build them from source at the same versions, until
    sanitized packages exist.
  - Every branch mirrored on the forge (remote `forge`), pushed after each
    commit (the maintainer confirmed directly, 2026-12-07).
  - Minor and patch releases tagged as soon as their full gate passes.
  - arm64 only, no dates or estimates; root causes fixed, never masked; no
    brute-force debugging. Hosted CI on develop and main, which passes
    (2026-12-10; "no hosted CI" before that): it is no release gate, and the
    sanitizers and fuzzing stay on the Pis.
  - Dagda runs the GC always; no client runs its own collector.
  - Cluster priority: Dannan, Ilmarinen, Dagda, Manannan, Lir, Lugh.
  - At the v20 cut Dagda's migration re-seals the "louhi" domain under
    "louhi/storage/2"; Louhi re-encrypts nothing itself (Dagda,
    2026-12-07, Dagda's v20 design, "A hosted system's own key").
  - Every project updates to the current Dannan and Dagda; development
    unrelated to it pauses; Louhi's update is Dannan 0.14.2 and Dagda
    0.8.2, then Dannan 0.15.0 and Dagda's post-quantum releases as each
    lands, each when the coordinating session says (2026-12-07).
- Deferred: workload identity; what persistent volumes are made of.
- **A change read that fails is answered by loading the records anew, at once; only a
  failed load waits for the backoff** (2026-12-11). Dagda's upkeep cuts its history to
  the current head, and says which failure it was only in words, which Louhi does not parse. A load
  needs no older head, so it is right after either.
- 2026-12-11 (this session's): **the mirror follows, and loads at, the newer of the last notice's
  head and `current()`'s.** Dagda posts the notice before its view moves and tells nothing when
  it does, so `current()` alone misses a peer's last write; and a load at a view whose head is
  gone could never be followed from.
- **The hosted workflow is tried in a container on a build machine before it is
  pushed** (the maintainer, 2026-12-11, for this trial and later ones): the stock
  `debian:trixie` image, no extra privileges, claimed cores, a board note, the
  container removed after. So the first hosted run is expected to pass. Any other
  container on a build machine is still asked about.
- **Every API route needs a scope of Louhi's** (the maintainer's order of
  2026-12-11 on APIs open to other origins, by way of the coordinating session):
  it replaces the design's "any signed-in token" for three routes. Lugh gives the
  admin console one token that names every service's audience, so the audience does
  not say that the token was meant for Louhi.
- **Louhi is not deployed on a Dagda below 0.8.6** (the coordinating session's advice,
  2026-12-11, taken): a single node restored from a backup can lose acknowledged writes
  silently (`docs/architecture.md`, "Limits stated, not hidden"). It does not hold the
  squashes, since nothing is deployed. The repin to 0.8.6 comes before any deployment.
  Confirmed the same day: Dagda's restore cases have all run, and the lost writes may be
  the node's own or its peers'. 0.8.6 brings the guard.
- 2026-12-11 (this session's): **Louhi builds nothing to hold a head through a paged load.** Both
  faults behind "The mirror follows Dagda's head" are Dagda's and are mended in its 0.8.6: a head
  held while it is read, and the notice posted after the view has moved. Louhi's own mends stay,
  being right on either version. The bound is on the callers: a write waiting on the mirror is
  answered at its deadline, and the load itself is tried again after the backoff for as long as
  the node runs, since a node without its records can do nothing else.
- 2026-12-11 (this session's): **a repeat with a client token writes the missing tasks again under
  their own ids, and is answered only when the records have them all.** A 200 for a write in flight
  said a run was made that could still be refused; a test that expected it now expects the answer
  after the writes. It is safe while RunTask alone writes a task's record and nothing removes one:
  retention of records, when it comes, must keep the repeat from making a removed task again. **A
  task not confirmed holds its place until it is read back or for the token's hour**, since within
  it a repeat may make it: holding too much is safe, too little is not. The cost: after an outage,
  runs that never landed can fill a quota for up to an hour.
- 2026-12-23 (the coordinating session's): **the service starts `After=time-sync.target`
  without `Wants=`**, so it waits for a node's clock where a wait service is installed and still
  starts where none is; every node needs a time daemon (Dagda's guide, "The problem is Time"),
  said in the README and `docs/packaging.md`, not checked by Louhi.
- 2026-12-23 (this session's): **a commit Dagda refuses for its clock is answered
  `not_confirmed`** until Dagda 0.9.0's typed outcome: Louhi never parses `why` to tell a refusal
  from a late commit, and `not_confirmed` (read before writing again) is never wrong.
- 2026-12-11 (this session's): **a write past its deadline is never said to be unwritten.** A
  write goes to Dagda first and waits for the mirror only once committed, so at the deadline it
  is in the records or may yet land: the API says `not_confirmed`, read before writing again,
  and keeps `not_written` for a write the store refused. Told "not written", a caller would
  write a thing twice.
- 2026-12-24 (the maintainer): **a task names its definition's digest**, the SHA-256 of the
  definition's stored bytes, and is started only from contents that match: two sides of a split
  can both make revision N of a family, and a task was started from whichever the store then
  held. How it is built (this session's):
  - A task with a digest is version 3 of its kind and one without is still written as version 2,
    as is every other kind: records made before are read as they were and keep their bytes. An
    earlier build refuses a version 3 task, so every node is upgraded before new tasks are run.
  - A task whose definition is missing, is another's or does not decode is still given to the
    agent, marked withheld and with an empty definition. Left out, as a task without a digest
    still is, its running containers would be removed as orphans.
  - While it is withheld the agent starts nothing and removes nothing: what runs came from the
    right contents, and without the definition it cannot tell an essential container's exit from
    any other. A stop, a park and a finish are done as ever. The reason is in the task's status;
    the API's form of a task does not change before Dannan 0.16.0's kit.
  - The node's status counts such a task but not its CPU and memory, which only the definition
    says: a small undercount while it lasts.
- 2026-12-24 (this session's): **A runtime that does not answer is warned of when a call begins to
  fail and when its error changes; each further try is logged at debug.** That containers or volumes
  are listed again is said once; a description that works logs the runtime's own line; nothing says
  a stream was taken up, so a stream lost within the longest backoff of being asked for is the same
  outage, and one that lasted longer a new one. The retries stay at one a second: the socket is
  local and cheap to ask, and a slower retry would leave tasks unwatched for longer after a Docker
  restart.
