# Louhi - Active Work

Last updated: 2026-12-25. `COMPLETED.md` is the record; git has the history
of this file.

## Resume here

**Resumed** (the maintainer, 2026-12-23; the stop of 2026-12-11 had been lifted for all on
2026-12-13). The forge hold is lifted: GitHub and the forge both take every push.

Since the stop (the coordinating session's plan): Dagda 0.8.5 and 0.8.6 are on apt; Dannan
0.15.0 is staged, not on apt; **the stack repins once, onto Dannan 0.16.0** (SONAME is
major.minor), and Dagda 0.9.0 (DurableStore, custody v2, P0 stage 1) is cut on it. The admin
API's slot: `/v1` moves to `/api/v1` with nested errors, onto Dannan 0.16.0's server kit, `/v1`
kept for one release; nothing server-side before that kit (the maintainer, 2026-12-13). The kit is on
Dannan's `develop` now, untagged, so the slot is built ahead on it (item 4 below).

**State (2026-12-25):** `develop` is at `c150a3a` (a container can join another's network; its hosted
run passed) and is merged in here. This branch's gate: 575 run, 571 passed, 3 skipped, 1 known red
(item 0 below). Everything before is on `develop` and both remotes (`COMPLETED.md`): Dagda
0.8.6 repinned, the two-node run done, the network drivers mended and proven on a kernel, the
package mended and its custody steps proven in a container, the dependency audit done (nothing to
update), the maintainer's ruling on a cluster of one applied.

**In hand (2026-12-24): settling's store side**, on this branch, against Dagda `31dd64440` and Dannan
0.15.0. The rule, the majority (gap A) and all four slices are committed (`COMPLETED.md`). Next:
0. Done 2026-12-25 with the branch's gate (`COMPLETED.md`): 575 run, 571 passed, 3 skipped, 1 failed.
   **One known red, Dagda's:** `MajorityTest.ANodeWhosePeersHaveStoppedIsNotCaughtUpAndNamesThem`. Seen
   on `31dd64440` (2026-12-25): with both peers stopped in an orderly way, the node left is called
   caught up, for the rule leaves out members that gave up their vote and a write's majority counts
   them. Dagda agrees it is a fault and mends it in 0.9.0, straight after its history cut, and sends
   the commit. The test stays in and red: no skip, no allowance in a gate, no workaround in Louhi (the
   coordinating session). On the mend: move the prefix, see it green, and say in the README that
   stopped members are brought back, or retired one at a time with the rest catching up between
   (retiring both would make the node left whole without a write only they hold).
1. Owed from the gate: tidy over the events publisher's sources, once a Lir release is on this Dannan.
2. The running cluster is done (2026-12-25, `COMPLETED.md`): settling, a member killed, named by the
   others' logs and brought back. A write's error names no member until item 3.
3. At the 0.9.0 repin, red first: a write short of its majority names the members not seen to hold it.
   Dagda's `MutationEvidence` gains two lists for it, filled with `short_of_majority` (the
   coordinating session, 2026-12-24): `not_offered`, members inactive in the writer's roster, and
   `unconfirmed`, offered with no confirmation in time. Neither proves a node down, so
   `commit_answer`'s words are "not seen to hold it". Until then that error has only Dagda's counts,
   and the cluster run reports exactly what it says. (`form_not_read` is another matter: members
   that have not said they read the form.)
4. **In hand from 2026-12-25: the Tir Admin plugin's server side, built ahead** (the coordinating session,
   the maintainer's higher priority). This plan had it blocked on Dannan 0.16.0, wrongly: the kit,
   `dannan::admin`, is on Dannan's `develop` (`docs/guide/admin.md` there). On `feature/admin-kit`, to be cut
   from this branch; merged only after the tags of Dannan 0.16.0 and Dagda 0.9.0, nothing packaged on it.
   - What to build on: Dannan `develop` at `c5f15a453`, with Dagda `31dd64440` merged with its
     `feature/dannan-0160` (`48b105b7c`) in a private clone, `build/dagda-trial.git`, tag `trial-160`
     (`017b76403`). It merges with no text conflict; whether it compiles is not known yet. The pair the
     coordinating session named (Dannan `5ad4c7ea`, Dagda `c32134309`) does not serve: that Dagda is from
     before keep-both, that Dannan from before the kit's password sign-on. Dagda has been asked for a
     commit of its own with both; if it names one, take that. The trial tree is never pinned or published.
     Dagda 0.9.0 will itself repin onto Dannan 0.16.0: one rebuild then.
   - Steps: (a) a private prefix of the pair, with Lugh's client on the same Dannan, on any free Pi, and
     Louhi's suite as it stands; (b) `/api/v1` through `admin::Api`, nested errors, `/v1` kept as it is
     for one release; (c) `/health`, `/ready`, the manifest, the module, CORS, `whoami`, `cluster` and
     `dannan/*` through `admin::Common` and `admin::DannanRoutes`; (d) the standalone page's files and its
     sign-in, `admin::PasswordSignOn`; (e) `GET nodes/{node}`, a task's events, unpark, settling's routes,
     retire on a running node (gap B). Tests first from Tir Admin's `docs/admin-api.md`.
   - Read: the kit's guide, `api.h` and `common.h` (reading copy `build/dannan-c5f15a453/dannan/admin/`),
     Tir Admin's `docs/admin-api.md`, Louhi's `api/routes`, `api.h`, `auth.h`, `http.h`. Not yet: the
     kit's `sign_on.h` and `tokens.h`.
   - **Scopes, the form being built, for the maintainer to confirm before the merge.** `admin::Api::add` takes one
     fixed scope for a route; Louhi's name a project. So Louhi's `admin::Verifier` (over its
     `Authenticator`) gives any credential holding a scope in some project one more in force,
     `louhi:projects.read`, and writes `louhi:<project>:*` out as its three actions. A project's
     routes are added at `louhi:projects.read`, and the handler then calls
     `Call::demand_scope("louhi:<project>:<action>")` before it says anything of the project; the kit
     lets `louhi:admin` past both. `louhi:read` is never given by a project's scope: it opens
     `cluster`, `node` and `dannan/*`, which show the nodes' addresses, and a project's user is not
     shown those today. So a console user of one project needs `louhi:read` granted beside it, since
     `whoami` asks for it by the contract. `louhi:read` alone shows no project.
   - **Errors on `/api/v1`:** the contract's own code where it says the same, else `louhi.<code>` at the
     same status. `not_confirmed` becomes `timed_out` (it may still be made); `not_written` and
     `runtime` become `unavailable` (it was not made). A good token with no scope of Louhi's resolves
     with none in force, so it is 403, as the design has it, and not 401.
   - **Written on `feature/admin-kit`, staged and not committed, since nothing has compiled it:**
     `api/admin_auth` (the verifier, `scopes_in_force`), `api/admin_errors` (the table),
     `Grant::reads_cluster` and `holds_action`, `Authenticator::authenticate_token`, with
     `api_admin_auth_test.cpp` and `api_admin_errors_test.cpp`. The same tests over empty bodies are in
     `build/red-160/`, for the red run.
   - Next, once the board gives 2 cores (`claim-board wait` in the background, log
     `build/stack-160/wait.log`; its last `held:` line names the Pi):
     1. `LOUHI_CI_JOBS=2 sh build/stack-160/prefix.sh <address> c5f15a453 trial-160 d71d9ad`, which
        builds the prefix `/root/louhi-work/stack-160/root/usr`; its log there ends `== exit N`. It has not
        run yet, and whether the trial pair compiles is not known.
        Lugh is `d71d9ad` (`feature/admin-verifier`, its client on Dannan 0.16.0), not `63dd57a`,
        which asks for Dannan 0.15 by minor and refuses this prefix.
     2. Done in the tree, not committed: Dannan 0.16.0 in `CMakeLists.txt` here and in
        `build/red-160/`, and in `README.md` and `docs/packaging.md`.
     3. Red: `LOUHI_TOP=<repo>/build/red-160` with `build/pi.sh`, `LOUHI_PI_DIR=/root/louhi-work/d160`,
        filter `ScopesInForce*:AdminSignin*:AdminErrors*`. Then green from the tree itself, then the
        whole suite once. Commit, push to both.
     4. The routes under `/api/v1`, projects and quotas first. Tests and code are written, neither
        compiled nor run: `louhi/test/api_admin_projects_test.cpp` (`AdminProjects`, 14),
        `api/admin_routes.h` (`api::AdminRoutes`) and `HttpServer`'s last parameter, the kit's `Api*`,
        none by default. The red run is `build/red-160/`: no routes, and `/v1`'s body bounded by the
        core. The node's root does not make the kit's `Api` yet. Then definitions, tasks and nodes.
   - **How `/api/v1` differs from `/v1`, from the contract** (its `PUT` always needs `If-Match`):
     - A project is made by `POST /api/v1/projects` (201; 409 `duplicate` when the name is taken) and
       only changed by `PUT`, which answers 404 for one that is not there.
     - A project with no quota answers 200 with every limit zero and an `ETag`, not 404: a zero limit
       allows none and a project with no quota may run nothing, so it says the same, and its first
       quota has something to match.
     - The `ETag` is the kit's `etag_of` over the JSON answered. `If-Match` is judged on this node's
       copy. Two changes to one record on one node at once must not both pass it: the second is
       refused `busy` while the first is being written.
     - The kit's routes go on the router first, then `/v1`. Dannan's server has one error body for the
       whole server and is not told the path, so with the kit it is the nested one; `/v1` answers its
       own 413 and unknown methods, to stay flat for its one release. A malformed or late head has no
       path and is nested.

The four
build Pis have the prefix; a wiped one needs `build/stack-090/prefix.sh <address> 31dd64440 63dd57a` first, which now dates
the installed headers anew, so a kept build tree rebuilds what uses them. Only the merge waits on
Dagda's 0.9.0 tag.

- The settling rule (`louhi/model/settle.{h,cpp}`, `louhi/test/model_settle_test.cpp`) needs nothing of
  Dagda's: given the versions of a project, a quota or a task stop, the one Louhi keeps by itself, or
  none when a person must choose (`2026-12-24-settling-records.md`, "What each record needs" and
  Decided 1). Projects alike but for `created_unix_ms` keep the earliest; quotas alike but for
  `updated_unix_ms` the latest; stops always the earliest, a tie broken alike on every node. The
  answer does not depend on the order the versions come in.
- Gap A's tests are `MajorityTest.*` in `louhi/test/store_dagda_space_test.cpp`; one shows what B rests
  on, a retire on a running node. The README is written for A. B's route comes with item 4.
- A space founded from here on keeps both by default. Settling's routes come with item 4.

**The node audit is answered (2026-12-24)**, on paper, against the order the coordinator relays as the
maintainer's: any number of nodes; nodes come and go; nodes add redundancy and capacity; no node
special; no permanent role special. No node is special in the set-up and there are no roles. **No code
changes for C, D and E until the coordinator has sequenced them.** It takes the order A, B, D with E,
then C to the maintainer, with whether an upgrade may stop the whole cluster. The gaps:
- A. An acknowledged write can be lost with its node: `louhi/store/dagda_space.cpp:78` does not set
  `RegisterOptions::majority` (new in Dagda 0.9.0). Suggested with the 0.9.0 move.
  Started 2026-12-24 with the coordinator's word, ahead of keep-both: Dagda's `develop` counts the
  agreed members since `51f4bee7b`, so a cut-off node never confirms alone. It makes B matter more:
  with one of two nodes lost, no write is confirmed until the lost one is retired, which today means
  stopping the node left. So **A and B land in the same release** (the coordinating session,
  2026-12-24), tests first for both. That release waits on Dannan 0.16.0, which now waits on Dannan's
  placement design (the maintainer's ruling, by way of the coordinating session).
- B. `--retire` runs with the node stopped, on each node in turn (`tools/louhi_node.cpp:42-51, 352`).
  Wants a retire on the running node; waits on Dannan 0.16.0's kit.
- C. Every node holds and mirrors every record (`louhi/store/dagda_store.h:26-46`). A full copy is a
  valid design for small data every node reads (the maintainer, 2026-12-24, by way of the
  coordinator: "there are valid cases for full replication"), which projects, quotas, definitions and
  node statuses are. Task records and their statuses are not: they grow with use, and nothing in
  Louhi removes a record, so each finished task stays on every node, in memory too. Wants either a
  bound on how long finished tasks are kept, or those records spread over subsets (Dannan 0.17.0 and
  Dagda on it). How long to keep them is the maintainer's to decide. Not started.
- D. A task runs on the node asked (`louhi/api/api.cpp:597`); a dead node's tasks are not placed
  again and hold their quota until stopped; logs come from that node only. Next, item 5.
- E. Client tokens are in the asked node's memory (`louhi/api/api.cpp:560, 605`): a retry through
  another node runs the tasks twice. With D.
Item 5 must run `agree::Admission` from the start, or the genesis set holds the slots for ever.

**The Tir Admin plugin's screens are done** (`COMPLETED.md`; its server side is item 4 above); Tir Admin has mounted the
built module in its console, and will again once Louhi serves it. What is left of it,
with its CI job done:
1. In hand, item 4 above: Louhi serves the manifest and module and answers
   CORS, and the standalone page signs in. `whoami`, `cluster` and `dannan/*` come then too: each
   section then names its own scope and `louhi:admin` as a list, since `whoami` answers scopes as
   granted and `louhi:admin` includes every other (Tir Admin, 2026-12-23). Until then no section
   is hidden.
`sh build/dashboard-pi.sh <address>` runs it all on a Pi with one claimed core (node-a has the
browser); that script is not in git.

**In progress: the Dagda 0.9.0 move, on `feature/dagda-090`** (merged only once
Dagda 0.9.0 is tagged; nothing packaged on it). It compiles and its tests pass
(`COMPLETED.md`, 2026-12-24). Found by reading:
- It is more than the `settled` answer: Dagda 0.9.0 needs Dannan 0.15.0, and one process has one
  Dannan, so Lugh's client has to be on 0.15.0 too. Built against, in a private prefix on a Pi:
  Dannan 0.15.0 (the tag, `01acfe94`; its `-dev` package unpacked, not installed), Dagda `develop`
  `cbe0fbf78` (which still calls itself 0.8.6), and Lugh's `feature/crypto-update` `63dd57a` with
  `LUGH_BUILD_NODE=OFF`. Lir stays off (`LOUHI_BUILD_LIR`): no release of it is on 0.15.0.
- Copies to read, not in git: `build/dannan-0150`, `build/dagda-develop`, `build/lugh-crypto`.
  The whole root is in Dannan's `README.md` and in Dagda's `README.md:95-110`.

Steps, in order:
1. **Built and run once, 2026-12-24** (`COMPLETED.md`): the port on Dannan 0.15.0 and Dagda
   `cbe0fbf78`. The prefix is on node-b at `/root/louhi-work/stack-090/root/usr` (`LOUHI_PI_PREFIX`),
   the tree at `/root/louhi-work/d090`; `build/stack-090/prefix.sh <address> 31dd64440 63dd57a`
   makes it on another Pi in under a minute. From gap A on, the Dagda commit is `31dd64440`
   (reading copy `build/dagda-31dd64440`). The Lir part of the node's root is off by default and
   waits for a Lir release on this Dannan.
2. The storage key stays on the version 1 derivation at 0.9.0, so existing records stay readable; it
   moves at Dagda 0.10.0 (Next, item 3). Checked: Dagda's `storage_key_label_v1` is
   "macha/storage/v1", for Macha's domain, and is not enforced; Louhi keeps "louhi/storage/v1".
3. `debian/control` and the documents are on 0.15.0 and 0.9.0 (2026-12-24): the one-way move and
   `dannan-custody upgrade` are in `docs/packaging.md`, unrehearsed. Left for the tags: Dagda's
   version in `CMakeLists.txt`, its exact-version check there (0.9.0 answers for its minor) and its
   SONAME comment; Lugh's version there and in `debian/control`. Then the gate once. Its tidy step
   builds with Lir on, which needs a Lir release on Dannan 0.15.0, or that step run with Lir off.

**A task names its definition's digest**: landed on `develop` 2026-12-24 (`47d7e5f`,
`COMPLETED.md`) and taken in here. It is points 1 and 2 of `2026-12-24-settling-records.md`, "Task
definitions", over the stored value alone; the versions kept aside come with Dagda's keep-both.

**Dagda 0.9.0 was held for keep-both** (the maintainer, 2026-12-23: "Hold 0.9.0 for it"), which is on its
`develop` since `31dd64440` (2026-12-24); the tag has no date yet.
Two register writes that had not seen each other will both be kept, and a plain write to such a key
refused until it is settled. Louhi has to settle projects, quotas, definitions, stops and its own
statuses: `2026-12-24-settling-records.md`, its four questions answered. Dagda's
API for it is there now and its store side is the work in hand, above; its
routes wait for Dannan 0.16.0's kit, and **Louhi does not release on Dagda 0.9.0 before them**. Found
on the way: two sides of a split can both make revision N of a family; a task is now started only
from its own.

The network drivers hold on a real kernel (`COMPLETED.md`). Found by reading, not mended, each to
settle before the agent uses them: Docker's own FORWARD policy may drop
traffic between tasks on a real node, which a private namespace cannot show; `louhi-node` runs as
`louhi`, and its unit grants CAP_SYS_ADMIN but not CAP_NET_ADMIN, which `ip` and `nft` need. The
VRF attach has not run on a kernel. The two runs approved are spent: another needs the maintainer's yes.

**What of a task's network namespace needs no address is done** (`COMPLETED.md`): a container spec
names the container whose network it joins, a listing gives its process id, and the host end answers
ARP at once (set, not timed on a kernel). The agent makes no sandbox until a task has an address
(Next, item 5), nor does the unit gain CAP_NET_ADMIN before then: nothing would use either.

Owed to Louhi on its return (the coordinating session, 2026-12-23), for the record: Dagda 0.9.0
is DurableStore on Dannan 0.15.0 and 0.10.0 is v20 with P0 stages 2 to 4 on Dannan 0.16.0, both
one-way (read an older "0.9.0" for v20, or "0.11.0", as 0.10.0); `http::Client`'s `localhost`
and literal addresses come in Dannan 0.17.0; until Dagda 0.10.0 an object named from a Dannan
agreement register must also be named from a Dagda register or head space (Louhi names none).

After those, in order (on cores, the release gates of Dannan, Dagda, Ilmarinen and Lugh go
first):
1. Dannan 0.16.0 and Dagda 0.9.0 once tagged (Next, item 3): the one repin, with the admin slot
   `/api/v1`, CORS and the `not_written` answer.
2. While waiting, Dannan's pieces in place of Louhi's own (Next, item 2), each its own branch
   and step. Done (`COMPLETED.md`): the command runner, `run_node_program`, readiness and
   health, `agree::Registers`, the API on `http::Server`. `louhi-ctl` does not move.

**`louhi-node`'s rules on `run_node_program`** (the design is in `tools/louhi_node.cpp`):
- Dagda's node is made in `prepare` with `OpenLater` and opened in `host`, never in
  `prepare`: a failed start destroys Dannan's node first, and only an unopened Dagda node
  touches no context as it goes.
- **The order of freeing is Louhi's threads, the hosted objects, Dagda's node, Louhi's io
  context.** Dagda's workers hold the last completions, and with them strands of that
  context, until its node goes. Louhi's io is its own, and not the helper's, because the
  helper has no hook after its own threads end; it can move there once the API is on
  `http::Server`.
- `on_status` and `on_drain` reach Louhi's objects through one guarded pointer, null before
  they are made and before they are freed: both run on the helper's io threads, and a
  signal may come while `host` is still building.
- `on_stop` stops the reporter first, before Lir's `node_gone` clears the retained status,
  and the agent again, for a start that failed and so had no drain.
- `dead_after` is Dannan's (six heartbeats); the telemetry interval is the heartbeat only
  where `cluster.telemetry_ms` is absent.

**State.** 0.3.0 is released (tag `0.3.0` on `main`: Dannan 0.11.1, Dagda 0.4.0, Lugh
0.6.0, fetched by FetchContent). `develop` is ahead of it, unreleased and deployed
nowhere:
- The records live in Dagda by default (`--store-memory` for tests and trials); key
  custody is required, and the Dagda node has no DATA backend.
- The stack is linked from its apt `-dev` packages: Dannan 0.14.2, Dagda 0.8.6 or a later
  0.8, Lugh 0.8.0, Lir 0.2.1, Boost 1.92.0, each version a cache variable. Nothing is
  fetched but by `tools/ci.sh asan`, `tsan` and `fuzz`
  (`LOUHI_INSTRUMENTED_DEPENDENCIES`).
- `louhi-ctl login` asks for `offline_access`, which the operator lists for the client
  (README). Signing in to a running Lugh is not covered by any test yet (Next, item 7).
- Every API route needs a `louhi:` scope. Inversion of control is checked by a test.
  `docs/openapi.json` is checked against the code; **each release copies it anew**, since
  it carries the version: raise the version, run the suite, copy the file the failing
  test names.

No release unless the repin needs one, and then ask the coordinating session first.
Scripts read the whole `claim-board claims`: the form with a host leaves out a request
to yield, until claim-board 0.6.1.

**Dannan on signed `char`** (the coordinating session, 2026-12-11): Dannan 0.9.0 to 0.14.2 can
lose a name holding a byte of 0x80 or more when a node on x86-64 or macOS moves an agreement's
slot. Louhi's two register names are ASCII by the model's name rule, `louhi-node` does not yet
run the registers, Dagda 0.8.2 does not use agreement, and nothing of Louhi's runs on such a
machine. Louhi's own code has no such comparison. The clang step builds with `-fsigned-char`
since 2026-12-11, and the whole suite passes so. No amd64 package is built on these versions.

**Dagda versions.** 0.8.4 is not used (on apt for amd64 only, by mistake): 0.8.2 until
0.8.5. Before 0.8.5 it can collect live DATA in a store 0.5.0 first wrote, where a register
space shares its author with another; Louhi has no such store, and builds no objects
(images, volumes) on anything below 0.8.5. Louhi is not deployed below 0.8.6, for the
restored node's fault (Decisions).

**`LLMS.yaml`.** The public copy on `develop` points to detail and does not hold it (the
maintainer, 2026-12-10: the format has a maximum size, 1 MB). Before the next tag it is
read whole against the code again, `checked_against` is set to that release,
`project.version` is added (the format's 0.8.0; not pushed for that alone), and Dannan
and Dagda are linked once they have files. It has no `distribution` section, because no
Louhi package is published: add one in the commit that follows the first. That is the
next release: 0.3.0 is not published, since it accepts RSA certificates and RS256
tokens (2026-12-10), and none of its debs wait to be signed.

**GitHub CI.** The maintainer, 2026-12-10: "There absolutely should be Github CI. But it
should work properly" (relayed; the order is
`../lir-develop-cluster/build/github-ci-order.md`). It passes on `develop` since
2026-12-11. Left: `main`, at the next release, whose run is watched and reported; and
`codeql.yml`, which runs on main and weekly, has not run in its new form, and leans on
CodeQL's beta support for arm64 Linux. `ci.yml` runs on pushes to develop and main only:
six of `tools/ci.sh`'s steps in a trixie container on the arm64 runner. A run that fails
is fixed the same day or the workflow is disabled until it is. A change to a workflow is
tried first in a container on a claimed Pi (the maintainer allowed it, 2026-12-11, for
this and later trials: the stock `debian:trixie` image, no extra privileges, claimed
cores, a board note, the container removed after).

**The IoC check** is Louhi's own until Dannan's testing library has its mechanism (put to
Dannan for 0.16.0; Lugh needs the same, stack rule 3); Next, item 11.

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
     0.16.0, the hosts file only if a second project asks; whether the move is worth it is
     decided here once 0.16.0 is on apt (the coordinating session, 2026-12-11).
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
6. **Events back on** with Lir 0.3.0 (retained messages and wills): pin
   it, QoS 1 if Lir grants it, keep retain and the will, turn
   `LOUHI_BUILD_LIR` on by default, update the README's "Events on Lir".
7. **Owed end to end**, when a Lugh issuer is at hand: `louhi-ctl login`
   and the node's token against a real Lugh; task events live on Lir; a
   private registry signed in to for real.
8. **Objects on Dagda:** a task definition over 64 KiB, and the image
   store, once Dagda's staged hold (put, then the naming commit) exists;
   the register-space collector shipped in Dagda 0.8.2. The Dagda node
   then needs a DATA backend. Dagda runs the GC; Louhi never runs a collector.
9. **The API open to other origins** (the maintainer, 2026-12-11, by way of the
   coordinating session: "Every API needs to do CORS"). Every route needs a scope of
   Louhi's already, which had to come first. Left: CORS from Dannan's HTTP core (0.16.0),
   never written here: the origins configured, none by default.
10. **The dashboard, served by Louhi** (`2026-11-20-dashboard.md`): the manifest, the module, the
   standalone page's files and its sign-in, on Dannan 0.16.0's kit, after 9 (both in hand, item 4 above). The screens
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
   After the plugin's server side (in hand, item 4), which the maintainer puts first.

## Waiting on others

| Owner | What | Release | Confirmed |
|---|---|---|---|
| Dagda | staged hold for objects named by a register | Dagda's Next 2 | planned, shape to come |
| Dagda | durable `AcceptorStore` (`DurableStore`), and `MutationEvidence::settled` | 0.9.0 | on its `develop`; the tag has no date, and it will be on Dannan 0.16.0 (Dagda, 2026-12-25) |
| Dagda | keep-both register spaces, `settling`, the reform (`2026-12-24-settling-records.md`) | 0.9.0 | on its `develop` at `31dd64440`, on Dannan 0.15.0; the tag is still to come (2026-12-24) |
| Dagda | a commit with keep-both on Dannan's `develop`, and a new shared pair, in place of Louhi's private trial merge | before 0.9.0 | it will name the commit once built and its suite run (Dagda, 2026-12-25) |
| Dagda | the caught-up mend, for the red `MajorityTest.ANodeWhosePeersHaveStoppedIsNotCaughtUpAndNamesThem`: `8edea5f38`. `77d7a44e1` is another mend (members a converged read did not hear). Neither is taken until Dagda names the `develop` commit | before 0.9.0 | in its local stack, whole suite still to pass (Dagda, 2026-12-25) |
| Dagda | the form of a lease's epoch: its lease fix will probably make epochs large numbers that jump, and `test/api_test.cpp` expects a first epoch of 1. Nothing changes here until Dagda says the form is settled | not settled | no (the coordinating session, 2026-12-10) |
| Dannan | a relaxed TLS groups list keeps the hybrid in a tuple of its own (`174d814b`); at the pin, see whether `louhi/api/tls.cpp` still has to join the list itself. Nothing waits on it: Louhi's own is mended | 0.16.0 | on its `develop`, gated (Dannan, 2026-12-24) |
| Dannan | `localhost` and literal addresses in `http::Client` (Next, item 2); nothing waits on it | 0.17.0 | planned (the coordinating session, 2026-12-23) |
| Dannan | Suite, custody v2, ClusterKey v2 (P0) | 0.15.0 | staged, not on apt; Louhi takes it with 0.16.0 |
| Lir | broker with retained messages and wills | 0.3.0 | no |
| Dannan | the admin kit, which settling's routes, and so any release on Dagda 0.9.0, wait for | 0.16.0 | in progress; its password sign-on is on Dannan's develop (`admin::PasswordSignOn`, `dannan/admin/sign_on.h`; `docs/guide/admin.md` there; Dannan, 2026-12-24) |
| Dannan | `contract::Schedule` and `contract::Cancel`: `dannan::Time::after` and the schedules Dannan is given return a cancel, never empty, safe from any thread, after the task ran and twice. Nothing of Louhi's hands Dannan a schedule, so nothing breaks: `Io::after` (`tools/louhi_node.cpp:391`) and the tests' `Timers` (`louhi/test/fixtures/timers.h:25`) serve Louhi's own `After`, which returns nothing. At the pin, see whether Dannan's type takes its place (stack rule 3) | 0.16.0 | announced (the coordinating session, 2026-12-25) |
| Dannan | CORS in the HTTP core | 0.16.0 | planned (the coordinating session, 2026-12-11) |
| Lugh | a release on Dannan 0.15.0, for the 0.9.0 move. 0.8.1 (security, on Dannan 0.14) mends the server; its one change to the client is to ID tokens, which Louhi's code does not name (searched 2026-12-24), so `develop` stays on 0.8.0 | not named | no |
| Lugh | B3 principal events | none | no |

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
- 2026-12-23: **the username and password sign-on is Dannan's, not Louhi's**: built once, in its
  admin kit, in 0.16.0; Louhi writes none and takes it with the kit (the maintainer, by way of
  the coordinating session). Until then the page takes Lugh or a configured token; it does neither
  yet, and no node serves it before that kit, so nothing is built for the time between.
- 2026-12-23 (this session's): **the plugin's screens are written against today's `/v1`**, with
  the differences held in one client class: nothing server-side is built before Dannan 0.16.0's
  kit (the maintainer, 2026-12-13), and the screens need not wait for it.
- 2026-12-23 (this session's): **the Dagda 0.9.0 branch is on Dannan 0.15.0, not on Dannan's
  `develop`**: Dagda `develop` and Lugh's branch are both on 0.15.0, and one process has one
  Dannan. The step to 0.16.0 follows with Dagda's `feature/dannan-0160`, for Dagda 0.10.0.
- 2026-12-23 (this session's): **the custody steps name the `dannan-tools` minor the package is
  built on**: the newest tool writes a custody an older node refuses.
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
