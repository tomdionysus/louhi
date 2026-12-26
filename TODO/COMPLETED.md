# Louhi - Completed Work

The record, newest first. `ACTIVE.md` is the plan. Paths under
`/root/louhi-work` in entries before 2026-11-18 are gone: the Pis were
wiped that day.

## Settling a project or quota, the founded-space check, and the event-stream leak (2026-12-26)

On `feature/admin-kit`, GCC, Release, the same private prefix, two cores; three commits: `733763a`, `b7ada99`, `a7268f4`.
- `/api/v1` shows a project or quota changed in two places with both versions and a token, settles it by a `PUT` that
  carries the token, and lists what is unsettled at `GET /api/v1/unsettled` (`louhi:admin`).
- `caught_up_answer` takes generation 2 or more, so a space nobody has founded is never whole.
- `DockerDriver::watch` holds its streams weakly and drops the ended: a runtime that was down cost about 16 KiB a try.
- Red on node-e, once: 40 run, 28 passed, 12 failed, each at the behaviour its change adds. That run held
  `settle_and_make` too, since held back and not committed. `UnfoundedSpaceTest` passed on the old code as well: a real
  unfounded space is already not whole on the pin, so it stays as the test of what Louhi relies on.
- Green on node-b, from a copy without the held change: 25 of 25. Whole suite once: 650 run, 646 passed, 3 skipped, 1
  failed, Dagda's known one (`MajorityTest.ANodeWhosePeersHaveStoppedIsNotCaughtUpAndNamesThem`).
- Clang, tidy, check and a running cluster are the branch's gate.

## The Tir Admin trial ended (2026-12-26)

The maintainer stopped it. On node-b the unit `louhi-trial` was stopped, its state, key, program and scripts deleted, and
its light claim released; the private prefix stays while the branch is tested on it.
- Seen by Tir Admin in its console, with a real token (`louhi:admin`, `louhi:trial:read`): Overview, Projects, Nodes,
  Members, Peers, Partition and Clock, with no refused request and no browser error; a reload at a deep address
  returned to it. Not seen: the other screens, any record, any change.
- The unit ran 19 hours 50 minutes without a restart, on 135 s of processor time and 388 KiB of state, and grew to 1.2 GiB
  of heap: Louhi's leak in `DockerDriver::watch` (`ACTIVE.md`). Its heap was sampled before the stop
  (`build/evidence-2026-12-26/trial-heap.log`): the event stream's request, about 9,000 times in 178 MiB.

## louhi-node's first real run, for the Tir Admin trial (2026-12-25)

On node-b, the program built from `a58e81c` (GCC, Release, the private prefix), one node on loopback with a
throwaway cluster and no Docker. No test suite was run for this.
- The private prefix copied unchanged from node-b to node-a and node-c: 349 files, every sha256, link and
  mode the same.
- First run (`build/node160-remote.sh`): no check wrong. The page, manifest and module; signing on with a
  password, a wrong one refused, signing out; cluster, node, nodes, projects, members; a project created, read
  and changed, and its quota; CORS for the named origin and no other; `/ready` 503 with no Docker; a clean stop.
- Second run, on the trial's settings: the node fetched the real issuer's keys over TLS with classical
  algorithms refused, and took a real token of its own making (`louhi:read`): `whoami`, `cluster`, `node` and `nodes`
  200, `projects` 403, the token with one character of its signature changed 401. No check wrong.
- Then left running for the trial as the transient unit `louhi-trial` (`build/trial-start-remote.sh`): health and
  manifest 200, `whoami` 401 without a token; state, key and passphrase readable by root only.

## A node's page and a task's events (2026-12-25)

On `feature/admin-kit`, node-b, two cores, the same private prefix, GCC, Release. `GET /api/v1/nodes/{node}`
answers the node's last report and, as `placed`, the tasks there not yet reported stopped, in projects the
caller may read. `GET /api/v1/projects/{project}/tasks/{task}/events` is a kit list of the run, the stop asked
for, and each node's last start and end. `store::read_status_on_its_node` moved out of `Api`, which both use.
- Red over the code before it: `AdminTasks.*`, 18 run, the 7 new failed. The code was written before that run,
  the machines being full, but the tests ran from a copy without it. Green: 18 of 18.
- Whole suite once: 642 run, 638 passed, 3 skipped, 1 failed, Dagda's known one (below).
- Clang, tidy, check and a running cluster are the branch's gate.

## The standalone page and its sign-on with a password (2026-12-25)

On `feature/admin-kit`, node-b, the same private prefix, GCC, Release, each run once.
- **The node's half** (`api/admin_page`, two cores): the kit's `PasswordSignOn` over `admin.users`, each user's scopes put in
  force as a token's are; the page after every other route; `password` in the manifest; users standing in
  for an issuer. This code was written before its tests were seen to fail; they were then run over stubs.
  Of the 19 tests named, 5 failed over the stubs. Two page tests passed there and so were never seen
  red: the page's own addresses, which the stub served, and an issuer's token beside a session, which is Dannan's
  `FirstOf`. One of the 5 failed for a fault of its own: it tried a wrong password first, and the kit then
  has the address wait a second (429). It was put last, and the test seen red again over the stubs for the right reason
  (403). Whole suite: 635 run, 631 passed, 3 skipped, 1 failed, Dagda's known one (below).
- **The dashboard** (one core): the client moved from `/v1` to `/api/v1`, the library's overview and Dannan
  screens, the sign-in form. With the old client under the new tests and stand-in, all 23 tests of the screens and the
  page failed, and the stand-in's own 19 passed (they were not seen red). With the code: typecheck
  clean, 42 of 42 passed, both entries built.
- `louhi-node` was built, not run: no test covers its wiring of the users and the page, and the page
  has been seen only against the stand-in. That, clang, tidy and check are the branch's gate.

## The routes every service answers alike, and the plugin's module (2026-12-25)

On `feature/admin-kit`, node-b, two cores, the same private prefix, GCC, Release. `/health`, `/ready`, `whoami`,
`cluster`, `node`, Dannan's own routes, the plugin's manifest and its module, with CORS for the origins an
operator names; `louhi-node` serves them, by `admin.cors_origins`, `dashboard.enabled` and `dashboard.root`.
- Red, over empty bodies: 11 of 12 failed; the twelfth is satisfied by an empty answer. One of the 11,
  the CORS test, failed for a fault of its own: it asked for `/api/v1/nodes`, which its server does not
  have, so its red run proves nothing. It was not run red again once mended. By reading, it would fail
  there: `/api/v1/node` is on the router only through `beside`, which the red tree did not call.
- With the code: 11 of 12, the same test failing alike; it was mended to ask for `/api/v1/node`.
- Whole suite once, with it mended: 628 run, 624 passed, 3 skipped, 1 failed, Dagda's known one (below).
- `louhi-node` was built, not run: no test covers its wiring of these. Clang, tidy, check and a running
  cluster are the branch's gate.

## Projects, quotas, definitions, tasks and nodes under `/api/v1` (2026-12-25)

On `feature/admin-kit`, on Dannan's admin kit; the README's table has the routes, and `/v1` answers beside
them as it did. On node-b, two cores, the private prefix (Dannan `c5f15a453`, the trial merge of Dagda
`31dd64440` and `48b105b7c`, Lugh `d71d9ad`), GCC, Release, each run once:
- **Projects and quotas** (`24cbc25`): the verifier, the error table and the routes. Over empty bodies 27 of
  30 tests failed; the three that passed ask only that something is not done. With the code, 30 passed.
  Whole suite: 605 run, 601 passed, 3 skipped, 1 failed.
- **Definitions, tasks and nodes** (`api/admin_task_routes`): 11 of 11 failed over an empty `add()`, then 11
  passed. Whole suite: 616 run, 612 passed, 3 skipped, 1 failed.

The one failure in both is Dagda's known one, `MajorityTest.ANodeWhosePeersHaveStoppedIsNotCaughtUpAndNamesThem`;
the skips are the network drivers' kernel test and the two that need project quotas. Clang, tidy, check and a
running cluster were not run: they are the branch's gate. The first compiles found two faults, both
mended: the admin options in the test fixture set in part, and `model/names.h` not included.

## Three nodes running, on one Pi's loopback (2026-12-25)

`95bb01e` on Dagda `31dd64440` and Dannan 0.15.0, the gate's clang build, on node-a, one core, one run;
no containers, no runtime, every process ended. The driver is `build/three/three.py` (scratch).
- **A member killed.** C ended by SIGKILL while A wrote: 117 writes confirmed, none refused or unsure,
  p50 43 ms, longest 286 ms. With B killed too, A's write is answered 503 `not_confirmed`: "commit
  generation 127 is held by 1 of the 2 nodes a majority of 3 members needs". It names no member; that
  comes with the 0.9.0 repin.
- **Settling.** A wrote `project/web` and `project/api` alone and was killed; B, with C, wrote both unseen,
  `web` alike and `api` not. C was killed and A came back: B settled `web` within the second and the
  earliest time was kept, `api` was left to a person on every node, and refused a blind write (503
  `not_written`, "settle it"). C came back and held the same. `web` then took a write.
- B logged "settling project/web" twice in that second. By the code (`Settler::due`) the second is
  not a retry: the key's versions were a different set by then, or had been none for a moment. What
  changed them the logs do not tell (A settled nothing). The outcome was right and it did not go on.
- **A clean stop of both peers**, then A stopped and started alone: A was not called whole in 20 s. So
  Dagda's fault did not show here; the test shows it in a node that was running when they stopped.
- The run's one failed check was the driver's: it looked for the members' names in B's log after 20 s,
  and the question that names them may wait 30 s (`DagdaStore::Options::call`).
- **The members away, named.** A second, short run on node-c (same binary, one core, all checks held):
  all three ended, B started alone and watched for 45 s. In that time it logged "not caught up with the
  peers' records (behind on 0 of the peers' heads, nodes not heard: <A> <C>); not whole yet, asking
  again", after SIGKILL and after clean stops alike. The time is the store's settings
  (`DagdaStore::Options`): the first load finds no view decoded and is tried again after `backoff`, 5 s;
  then the caught-up question waits for the peers up to `call`, 30 s, and names them when it ends. So at
  most 35 s from the first load, and the check's window is that sum and 10 s for the start itself on a shared
  core, written so in the driver. The first start of it ran the full driver again by
  a mistake in the script; it was stopped and its output not kept.

The run also showed a false condition: B said its store "holds only what was declared since this node
started" with 122 records loaded. It now reads "the store may lack records that the cluster holds",
true of both stores. Two tests seen red, then `NodeStatus.*:NodeReporter*` 28 passed on node-c; the full
gate was not run again for it.

## The branch's gate, and a node not caught up names the members away (2026-12-25)

On `feature/dagda-090`. A node not yet caught up logs the ids of the members it has not heard, not a
count of them (`store::caught_up_answer`, apart from the space so that it is tested on Dagda's answer
as `commit_answer` is). On node-a, two cores, Dagda `31dd64440`, Dannan 0.15.0: `CaughtUpAnswerTest`'s
naming test red on the count, then green; check clean; the whole clang build with `-fsigned-char` and
its suite once: 575 run, 571 passed, 3 skipped (project quotas twice, the network drivers' kernel
test), **1 failed**; tidy clean over 90 files, Lir off, so the events publisher's sources are owed until
a Lir release on Dannan 0.16.0.

The one red is Dagda's and known: `MajorityTest.ANodeWhosePeersHaveStoppedIsNotCaughtUpAndNamesThem`.
With both peers stopped in an orderly way the node left is called caught up: an orderly stop gives up
the vote, Dagda's caught-up rule leaves such members out, and a write's majority counts them. Dagda
confirmed it by reading and mends it in 0.9.0 (`ACTIVE.md`, "In hand"). The test stays in.

## The members not heard are named: settling's slice 4 (2026-12-24)

On `feature/dagda-090`. While a member has not said that it reads the keep-both form, the records
space cannot be founded: the node starts, warns once with those members' names, and a write is
`refused` with the same names and what to do (upgrade and start each, or retire it), until each is
heard. The names are Dagda's `form_not_read`, not its reason text. `DagdaSpace` is made by its
constructor, which opens the space and takes a logger; its static `open`, the last IoC finding, is
gone. On node-e, one core, incremental, Dagda `31dd64440`, Dannan 0.15.0: both new tests red on the
stub (after two faults of the tests' own: a logger with no sink, and a space opened twice on one node,
which Dagda refuses, so the test restarts the node); with the code in 15 named tests passed, then the
rest of the suite once. Together 571 tests: 568 passed, 3 skipped (project quotas twice, the network
drivers' kernel test). Check clean. Not run: clang and tidy, and a running cluster of several nodes,
owed at the branch's gate.

## A task keeps the definition it was made from: settling's slice 3 (2026-12-24)

On `feature/dagda-090` (`2026-12-24-settling-records.md`, "Slice 3's shape").
`store::read_definition` is the one lookup of a task's definition: the version of its revision whose
digest the task names, or that definition under the number settling moved it to, read as it stood; a
task naming no digest reads by its revision alone. The agent, admission's counts, a repeated run and
the logs use it. A new run from an unsettled revision is refused (409, `conflict`), a task whose
definition is not found is counted as a task and logged, its CPU and memory unknown, and the settler
logs a definition's versions once and leaves them. A definition registered again unchanged within the
same millisecond has the same digest but for its number, so the lookup takes it for the moved one:
harmless, the content being equal. One core, Dagda `31dd64440`, Dannan 0.15.0, the steps on three Pis
as cores came free: 90 named tests, 10 red on the stub; with the code in 89 passed, and the last, whose
own set-up was wrong (that same registration), passed once mended; then the rest of the suite once.
Together 569 tests: 566 passed, 3 skipped (project quotas twice, the network drivers' kernel test).
Check clean. Not run: clang and tidy, owed at the branch's gate, and a running cluster of several nodes.

## The node settles what it may: settling's slice 2 (2026-12-24)

On `feature/dagda-090`, which merges after Dagda 0.9.0's tag (`2026-12-24-settling-records.md`,
"Slice 2's shape"). `node::Settler` watches the records and settles those whose versions mean the same,
by `model/settle.h`; what a person must choose it leaves and logs once, and a task's record in conflict
it logs as a fault. A node's own statuses are not chosen by a rule: the agent reports a task's status
again above every sequence seen, and the reporter the node's own at its next interval, each replacing
every version (`store::replace`). A settle that is lost is made again after 10 s. On node-a, one core,
a cold build against Dagda `31dd64440` and Dannan 0.15.0: 77 named tests, 14 red on stubs and 63
passed; then all 77 passed with the code in; then the rest of the suite once. Together 557 tests: 554
passed, 3 skipped (project quotas twice, the network drivers' kernel test). Check clean. Not run: clang
and tidy, owed at the branch's gate, and the settler in a running cluster of several nodes.

## The store carries, names and settles versions: settling's slice 1 (2026-12-24)

On `feature/dagda-090`, which merges after Dagda 0.9.0's tag (`2026-12-24-settling-records.md`, "The
port and the store"). A key two nodes wrote unseen by each other keeps both: `Store::versions` gives
each with its token, `unsettled` the keys, those read as absent included, and `settle` replaces
exactly the versions named, or removes the key. A plain write of such a key is `conflicted`, a new
error kind, with nothing written. `DagdaSpace`, `DagdaStore` and `MemoryStore` all do it, and a
removal above a live version is loaded and followed as unsettled. On node-b, one core, against Dagda
`31dd64440` and Dannan 0.15.0: 38 named tests, 13 red on stubs and 25 passed; then all 38 passed with
the code in; then the rest of the suite once. Together 542 tests: 539 passed, 3 skipped (project
quotas twice, the network drivers' kernel test). Check clean. Not run: clang and tidy, owed at the
branch's gate. Nothing above the store uses it yet, and no route shows it.

## A write is done only when a majority holds it; the settling rule (2026-12-24)

On `feature/dagda-090`. Gap A of the node audit: the records space opens with
`RegisterOptions::majority`, so an acknowledged write outlives the node that took it; one short of a
majority stays on its node, is answered `timed_out` (`not_confirmed` in `/v1`), and reaches the others
when they are back, with no second write. `MajorityTest` proves it on three real Dagda nodes in one
process, and that a node left alone writes again once the lost are retired while it runs, which B
rests on. Its first form failed once by the test's own fault: a list reads the decoded view, which may
follow the confirmed head, and the fixture had Dagda's upkeep off; it became two tests with the upkeep
on. The settling rule (`louhi/model/settle.h`) keeps by itself only versions that mean the same. Red
first: 9 tests, 7 failed. Its last run is the one above, with slice 1 in; the majority's commit was
not built on its own.

## A container can join another's network namespace (2026-12-24)

The part of a task's network namespace that needs no address (design, "A task's network namespace";
`develop` `c150a3a`). `ContainerSpec::network_of` names the container joined, empty for a namespace of
its own as before; `ContainerInfo::pid` is the first process as the node numbers it, bounded by the
kernel's largest; `attach_plan` sets the host end's `proxy_delay` to 0. Proven on a real Docker
26.1.5: `/proc/<pid>/ns/net` of the two joined containers agree, and a third's differs. Five tests
red on the declarations alone, one run, then green. Gate on node-b, one core, one run of each: g++
and clang 507 passed, 3 skipped (project quotas twice, the network drivers' kernel test); check and
tidy clean. Not run: the ARP delay on a kernel. Nothing in the agent uses any of it yet.

## The agent warns once of a runtime that does not answer (2026-12-24)

Left by the custody run: with no Docker socket the agent logged five warnings a second, two retry
loops at once (the lost event stream's, and the failed list's) and two warnings a pass. It now warns
when a call of the runtime begins to fail and when its error changes, logs each further try at debug,
and says once that containers or volumes are listed again. It still tries every second. A stream
that is lost again within the longest backoff (a minute) is the same outage, since nothing says that
a stream was taken up. Three tests red on the old code, one run, then green. Gate on node-b, one
core, one run of each: g++ and clang 505 passed, 3 skipped (project quotas twice, the network
drivers' kernel test); check and tidy clean. Not run: a node whose Docker is really stopped.

## A task names its definition's digest (2026-12-24)

Found by reading, while designing how records two nodes wrote at once are settled: both sides of a
split can make revision N of a family, and a task was started from whichever the store then held.
A task now names the SHA-256 of its definition's bytes, and the agent starts it from nothing else
(`ACTIVE.md`, Decisions, 2026-12-24; `docs/architecture.md`). Six tests red on the shapes alone,
one run, then green. Gate on node-b, one core, one run of each: g++ and clang 502 passed, 3 skipped
(project quotas twice, the network drivers' kernel test); check and tidy clean. Not run: the fuzz
target with its new seed (compiled by tidy only), and a split of real nodes. **Every node is
upgraded before new tasks are run**: an earlier build refuses the record.
## The port to Dannan 0.15.0 and Dagda `develop` builds and passes (2026-12-24)

On `feature/dagda-090`, not merged. Built on node-b, two cores, g++ release, against a private
prefix: Dannan 0.15.0, Dagda `cbe0fbf78`, Lugh's client at `63dd57a`; Lir off. The library, both
programs and the tests compile. The whole suite, once: 502 passed, 3 skipped (no suitable host: a
kernel for the network drivers, bounded Docker storage, project quotas), 1 failed. The failure was
a fault in the branch, never released:
- **A caller with the hybrid could settle for a curve.** The group list joined the hybrid and the
  curves with `:`, one tuple, in which OpenSSL 3.5 takes the key share already sent. `/` gives the
  hybrid its own tuple (`api/tls.cpp`). The test now serves with Louhi's own list: red on the old
  one, green on the new, with the three `ApiTls` tests.
With the digest merged in from `develop` (`e320986`) the whole suite was run once more, the same
prefix, one core: 512 passed, 3 skipped, none failed.
Before it, `CommitAnswerTest`'s two new cases were red on the old answer: a write that may still
land is never called refused, and a refusal says why (`store/dagda_space.cpp`).
This is the g++ build only: the gate (clang, tidy, the checks) is still to run.

## The dashboard's CI job (2026-12-23)

`tools/ci.sh dashboard` (Node 24, `npm ci`, `tsc`, the tests in Node and Chromium, the build) and
the hosted job `dashboard`; the header check covers `.ts` and `.tsx`. The job's commands were tried
once on node-b in a temporary `debian:trixie` container, one core, Node 24.24.0 from nodejs.org in
place of `setup-node`: 30 of 30 tests, both builds. Container and files removed.
The hosted run on `develop` (`aa81565`) passed all seven jobs, this one among them.

## The Tir Admin plugin's screens (2026-12-23)

`dashboard/`: the Cluster, Projects, project, family and task screens, the standalone page and the
console's plugin (contract 1) on `tir-admin-ui` 0.1.7, over today's `/v1`. On node-a, one core,
Node 24, one run (`build/dashboard-pi.sh`): `tsc` clean; the 13 browser tests red on stub screens,
then 30 of 30 with the real ones (13 in Chromium; 17 in Node, which hold the stand-in to
`docs/openapi.json`); the plugin builds as one module of 461 kB (123 kB compressed) with its
manifest. Not shown against a real Louhi, which does not serve it or answer CORS yet. No C++
changed, so no gate.

Mounted the same day by Tir Admin in its built console (headless Chromium, 1280 px), against the
stand-in on an origin of its own, with Tir Admin's own CORS and manifest route: every screen, a log, a confirmed
stop, a reload, an unknown address, Back, and leaving and returning; no console error or content
policy refusal. Not tried: a refused or expired token, one without `louhi:admin`, Firefox, WebKit.
Found: the log buttons touched (`.actions` spaces only in a page header; now `form-actions`, not
looked at since), and a badge that breaks over two lines, which Tir Admin takes to the library.

## The package installs, and its custody steps proven (2026-12-23)

The steps of `docs/packaging.md`, "To bring a node up after installing", run as written (with
`-y` for apt) in a temporary unprivileged `debian:trixie` container with the built package and a
throwaway key, on the maintainer's yes; three runs, one per fix, and two faults found:
- **The package did not install on a fresh machine.** At debhelper level 13 `dh_installsysusers`
  runs only when asked for, so `debian/louhi.sysusers` was never packaged, no `louhi` user was
  made, and the postinst's `chown` failed. Mended by `dh-sequence-installsysusers` in
  `debian/control`; the user is made before the service and secrets steps; lintian clean. No
  Louhi package was ever published.
- **The document installed a key tool the node cannot follow.** `apt install dannan-tools` gives
  0.15.0, whose custody is version 2; the node on 0.14.2 said "not a key custody file". The
  step now asks for `dannan-tools=0.14.*`.
The third run: the install and all six commands before `systemctl edit` ended well; the node, as
`louhi` with the credential opened by hand, took its custody, ran for 20 s and stopped cleanly;
without the credential it refused, naming it. Not run, there being no systemd: `systemctl edit`,
`enable --now` and the unit's own confinement. No TPM: `systemd-creds` sealed to the host's key.
No Docker there, so no task ran. No C++ changed, so no gate. Containers, keys and files removed.

## The network drivers on a real kernel, and the node's own traffic filtered (2026-12-23)

Found by reading before the trial: `render()` hooked forwarded packets only, so a task and its own
node reached each other whatever its groups said, against the design. The rules now stand on the
input and output hooks too (`louhi/net/firewall.cpp`). Text tests first and red
(`NetFirewall.TheTasksOwnNodeIsHeldToTheSameRules`, `NetFirewall.NoGroupsAllowNothing`), then the
mend. The gate, on node-c with one core: release with g++ 494 passed and 2 skipped (storage quotas,
and the kernel test, which skips in a host's own network); clang with `-fsigned-char` the same;
check and tidy clean.

`louhi/test/net_kernel_test.cpp` is new: two tasks attached to one node, reachability with no
rules, then with them, then the tables and pairs gone. It ran twice on node-c under
`unshare --net`, each run approved by the maintainer: with the mend it passed (7.9 s); on the old
rules it failed at lines 255 and 257 and nowhere else, task to node and node to task both
connecting where no rule allows it. The host's nft ruleset, addresses, routes and forwarding
settings were the same before and after each. The kernel had loaded `nft_ct` for the test's rules;
it was unloaded. The build tree was removed.

## The dependency audit (2026-12-23)

Tom's order through the coordinating session: third-party dependencies to their latest releases.
Before and after are the same, so no branch or gate: the Actions on their newest majors
(`actions/checkout@v7` at v7.0.1, `codecov/codecov-action@v7` at v7.2.0, `github/codeql-action@v4`),
`debian:trixie` the current stable with apt fresh each run, FetchContent naming only the stack (its
pins as planned), nothing vendored, GoogleTest, Boost and OpenSSL from Debian. Dependabot alerts
off; code scanning 20 open notes, none a CVE; no open pull requests. Reported.

## The two-node run on Dagda 0.8.6 (2026-12-23)

Run once on node-c and node-b, one core each, from `develop` `0c7e945` with the probe patch
(`build/pair/`, never committed); logs, output and config in `build/pair/logs-0.8.6`. 5601
writes acknowledged; 33 of 34 checks held: both nodes held every acknowledged write and agreed
after both wrote, after the 3000-record bulk and writes over it, after a node was killed
writing while its peer wrote on, after a clean stop, after both were killed, and when both wrote
the same records apart; 40 of 40 idle last writes arrived within 3 s; neither node logged an
error. The one failure: B started with A stopped stayed not ready for the 60 s (0.2 to 6.1 s
on 0.8.2 and 0.8.5). It loaded its 5591 records alone at 19:29:25Z, but Dagda's caught-up
answer was "1 peers not heard", so it was not whole until 19:30:23Z, a second after A came back;
it acknowledged writes meanwhile. Cause: Dagda 0.8.6's fix ce988eca2, the holders counted from
the agreed roster, a member down counting as unheard. Reported to the coordinating session, and the
maintainer ruled the same day: "a node alone is caught up at once" means a cluster of one only;
a node whose agreed peer is down is not whole until a majority is back. So the failure is the
spec: the decision (Records), the store's comment (`louhi/store/dagda_store.h:37-42`), the
README's new "How many nodes" (run three) and the driver's check follow it, with no rerun, the
log showing the sequence. The README's "Records across nodes, proven" caveat is gone. The Pis
were left as found.

## Dagda 0.8.6, and the service after time-sync (2026-12-23)

The gate, on node-a, on Dannan 0.14.2 and Dagda 0.8.6, from a fresh build tree: release with
g++, 492 of 494 passed and 2 skipped (both want storage quotas), built against 0.8.6 unpacked in
a prefix; with clang and `-fsigned-char`, 492 passed and the same 2 skipped, against the system
package once the coordinating session had installed 0.8.6 on the build Pis; tidy and check
clean.

- The pin moves to Dagda 0.8.6 (`CMakeLists.txt`, which CI's package step follows, and
  `debian/control`), as the coordinating session planned before the one two-node run.
- The unit starts `After=time-sync.target`, without `Wants=`; the README and
  `docs/packaging.md` say every node needs a time daemon and its wait service.
- 0.8.6 refuses a commit whose space is stamped past the wall's bound (`RegisterStampAhead`).
  Feared to reach the API as a 500; read instead in Dagda's source, its asynchronous commit
  returns every exception in its evidence, so the API answers 503 `not_confirmed`. No code and no
  test; the README corrected. Dagda 0.9.0 adds the typed outcome that lets Louhi say
  `not_written` (Decisions).

## A repeated run is whole, and an unconfirmed one keeps its place (2026-12-11)

The gate, on node-e, on Dannan 0.14.2 and Dagda 0.8.2: with clang and
`-fsigned-char`, 492 of 494 passed and 2 skipped (both want storage quotas); tidy and check
clean. With g++, 491 passed, 2 skipped and one failed, the older test below, corrected after it;
g++ was not run again here, the hosted run having it.

- Two faults in `Api::run_task`, found by reading. A run answered 503 left its client token
  behind, so its repeat got 200 with no tasks, for an hour, and nothing ran. And a task whose
  write was not confirmed stopped counting against the quota and the node's capacity, so a second
  was admitted beside it.
- A repeat writes again, under their own ids, the tasks the records do not show, admits anew only
  those that hold no place, and is answered by those writes. An unconfirmed task counts until it
  is read back, or for an hour. A task is published once, however many writes of it land.
- `not_written` is said only where nothing is made or may be: a run refused in part is
  `not_confirmed`.
- Red first: ten tests, all failing, each for its own reason. One older test expected the repeat
  of a run still in flight to be answered at once; it now expects that answer when the records
  have the tasks, its other assertions kept (Decisions).

## A write is answered by its deadline (2026-12-11)

The gate, on node-c, on Dannan 0.14.2 and Dagda 0.8.2: release with g++, 483 passed and 1 skipped
(the quota test); with clang and `-fsigned-char`, **all 484 pass**, the quota test on its xfs
among them; tidy and check clean. One line of a test was taken out after the g++ and tidy runs,
for clang's warning; those two were not run again here, the hosted run having both.

- A write that was committed and waited for the mirror had no deadline, so a mirror that could not
  load never answered it. `DagdaStore` now answers each write once, by whichever comes first: the
  space's refusal, the mirror, or the deadline. At the deadline it says whether the write is in
  the records and only not read back here, or had no answer and may yet land.
- The API answers such a write 503 `not_confirmed`, and keeps `not_written` for a refusal: a
  caller told "not written" would write twice.
- Red first: four tests, each failing for its own reason, one of them on a real Dagda node with
  every load cut. Two more on that node passed when first run: a load whose head is cut between
  two pages fails and gives no part, and the store then loads at the new head and ends with every
  record. The cut is forced, by Dagda's `truncate_history`, between the first page and the second.
- The bound is on the callers. The load itself is tried again after the backoff for as long as
  the node runs; Dagda 0.8.6 holds a head through a paged load.
- `tools/ci.sh clang` builds with `char` signed, as x86-64 and macOS have it (Dannan's fault of
  that day). It covers Louhi and the headers it includes, not the built libraries.

## The mirror follows Dagda's head (2026-12-11)

Two faults in `DagdaStore`, on `develop` only (0.3.0 has no Dagda store), found by two nodes on
node-c writing at once, on Dagda 0.8.2. The gate, on node-c: release with g++
and with clang, 477 passed and 1 skipped each, the skipped quota test passing by itself on its
xfs; tidy and check clean.

- **Writes stopped for good.** Dagda's upkeep cuts a node's history to its current head past 256
  records or 64 MiB; a mirror a step behind read for ever from a head no longer held. A failed
  change read now loads the records anew, at once; only a failed load waits for the backoff.
- **A peer's last write before both went idle was missed until the next.** Dagda posts the notice
  before the view `current()` answers from has moved. The mirror now follows the head the notice
  names, and loads at it: a load at the old view, its head cut, went round without end.
- Red first: three tests for the first fault, two for the second, one of which failed for its own
  reason only once the first half of the mend was in. A sixth, that each write waiting on a load
  is answered once, passed when first run.
- The run with 3,000 records, with the first mend and not the second: 5,540 writes acknowledged,
  all on both nodes at the end, through single and double kills; its two failures were the second
  fault. Both writing, 20 to 30 writes a second in all, each node loaded anew 14 times over 2,600
  writes of its own and as many of its peer's. One load lost its head to a cut. A write took
  0.18 s at the median with few records, 0.34 to 0.56 s with 3,000 and more, 7.0 s at worst. How
  long a load takes was not measured. **The second mend has not been run on two nodes**; the run
  on Dagda 0.8.5 does that.
- In an earlier, smaller run node B had no write acknowledged in the second before it was killed.
  Writes of several seconds were seen later, which may be why; not proved.

## The API on Dannan's http::Server (2026-12-11)

The gate, on node-a, on Dannan 0.14.1: release with g++ and with clang, **469 passed, 2
skipped** each (no xfs there), 471 being 462 and the 9; tidy and check clean.
Landed on Dannan 0.14.2, now the least the build and the packages accept, with `8ea00c6`
merged in: on node-c, release with g++, **all 472 pass** (the quota test run by itself on
its xfs); check clean. clang and tidy were not run again there: the hosted run has both.

- Louhi's own connection, parser and write loop are gone from `api/http.cpp`. The path and
  scope rules stay in the Api's route table: a catch-all for each method hands it every
  request. The query is still read by `api::parse_target`: Dannan's `Exchange::query()`
  makes '+' a space and takes a name twice.
- The token is checked for each request, before its body is read. Dannan's own answers have
  Louhi's JSON error body. `/health` is not served: nothing is answered without a token.
- The bounds are set, not Dannan's defaults (64 KiB of body, 30 s idle, which runs while the
  Api works): idle is longer than the Api's longest answer, and the body has Louhi's own
  read deadline, since a body sent a byte at a time never idles.
- `stop()` lets the requests in hand finish within `stop_wait` (5 s) and then closes them;
  before, it cut them off.
- **What callers see change:** a connection takes the next request, and a late head or body
  is answered 408 where it was closed unanswered.
- The Api is called under a shared lock that only the stop takes alone, so requests still go
  side by side.
- **Red first:** 6 of 24 failed on the old server. The long answer's test passed there (it
  had no idle bound) and fails with the idle bound left at Dannan's default.

## The HTTPS listener names its key exchange groups (2026-12-11)

The gate, on node-a: release with g++ and with clang, **461 passed, 2 skipped** each (no xfs
there), 463 being 462 and the 1; tidy and check clean.

- `X25519MLKEM768`, preferred even when the caller would rather not, then X25519, P-256 and
  P-384. A caller without the hybrid is still served. Unset before, so OpenSSL's defaults
  decided: they preferred the hybrid too, but also took the finite-field groups.
- **Red first:** a caller offering only `ffdhe2048` was served. The test's other four claims
  already held, and are now pinned.

## Louhi's registers on Dannan's agree::Registers (2026-12-11)

The gate, on node-a: release with g++ and with clang, **460 passed, 2 skipped** each (no xfs
there), 462 being 461 and the 1; tidy and check clean.

- `admit::Registers`, `AgreementRegisters` and `Serving` are gone. `take_revision`,
  `admit_tasks` and `release_task` take `dannan::agree::Registers&`, which finds a slot's
  set by itself, so no caller names one; the changes are its `Fn`, over one value.
- **Tests.** The simulation's two keep their claims, on Dannan's class and the world's time.
  New: a space moved onto three nodes answers a caller there that knew only the genesis set,
  and tells one outside them why it has no answer. The undecodable value is now written to
  a real register and read back unchanged, where a fake stood before.
- **Red first:** the tests did not compile against the old class; there was no behaviour to
  stub.
- Not used by the root yet: real use waits for Dagda's durable `AcceptorStore` (0.11.0).

## The node's health from what its runtime and store say (2026-12-11)

The gate, on node-a: release with g++ and with clang, **459 passed, 2 skipped** each (no xfs
there), 461 being 455 and the 6; tidy and check clean. Run there, the real node says
`not_ready` with no runtime, and with a Docker that cannot bound storage.

- `node::health_checks` (pure, `louhi/node/status.h`) makes `louhi.runtime` and
  `louhi.store` from the facts of the status record; the reporter gives both after every
  answer, with an expiry, to Dannan's `Readiness` through a function the root passes.
  Dannan advertises the worst in the node's record. Louhi places nothing by it yet: a task
  runs on the node asked, until services are placed.
- **Red first:** 6 tests failed on the stub, 26 of the same filter passing.

## louhi-node on Dannan's node program (2026-12-11)

The gate, on node-a: release with g++ and with clang, **453 passed, 2 skipped** each (no xfs
there); tidy and check clean.

- **The status reporter** (`louhi/node/reporter.h`), out of `main`'s loop: on its own timer
  every 10 s, whatever the node prints, and a report the store did not take is written
  again (the loop never did, so a stored status could stay missing). **Red first:** its 8
  tests failed on the stub, with the agent's and API's 77 passing. Then the suite, release,
  g++, on node-a: **453 passed, 2 skipped** (no xfs), 455 being 447 and the 8.
- **`main`** is `dannan::supervise::run_node_program`: settings, signals, the drain, the io
  threads and the node are Dannan's. Operators see `node.status_ms` and `node.seconds` for
  `timing.*`, a `node.status` line only when asked for, `--help`, `--init-custody`,
  `--show-identity`, and a second signal that stops at once (README, man page).
- **Run on node-a**, loopback, throwaway state: `--help`; no key, an old flag and no
  custody, each exit 2; records in memory; `--init-custody`, then two starts on Dagda with
  one id; `--retire`; a port in use, for the API and for Dannan, each exit 1; the API
  served. Every stop returned, so Dannan's node destroyed after the io threads end is safe
  in 0.14.1 (it hung once, 2026-11-16).
- **A crash found by running it and fixed before it landed:** SIGTERM within 0.35 s of the
  start crashed 20 of 60 runs. Three core files, one trace: Dagda's `Spaces::worker` freed
  the last store write's completion, and with it a strand of Louhi's io context, after that
  context had gone. The context now outlives Dagda's node: 250 early stops, no crash (9
  were signalled before the handler was installed). No unit test holds it: it is the
  root's order, and the root is run by hand until the two-node run is a script.

The rules it keeps, moved here from the plan (2026-12-25):
- Dagda's node is made in `prepare` with `OpenLater` and opened in `host`: a failed start destroys
  Dannan's node first, and only an unopened Dagda node touches no context as it goes.
- What is freed goes in this order: Louhi's threads, the hosted objects, Dagda's node, Louhi's io context.
  Dagda's workers hold the last completions, and strands of that context, until its node goes. The
  io is Louhi's own because the helper has no hook after its own threads end.
- `on_status` and `on_drain` reach Louhi's objects through one guarded pointer, null before they are made
  and before they are freed: both run on the helper's io threads, and a signal may come while `host` builds.
- `on_stop` stops the reporter before Lir's `node_gone` clears the retained status, and the agent again,
  for a start that failed and so had no drain.
- `dead_after` is Dannan's; the telemetry interval is the heartbeat only where `cluster.telemetry_ms` is absent.

## Dannan's command runner in place of Louhi's (2026-12-11)

`feature/dannan-commands`.

- `IpHost` and `NftFirewall` take `dannan::supervise::Commands&` and answer in Dannan's
  `contract::Outcome`; `net/command.{h,cpp}` and its IoC exemption are gone, and the IoC
  check refuses a `ProcessCommands` made outside a root.
- A step with no answer fails with the runner's fault (timed out, cancelled,
  unavailable); it was `refused` before. **Red first:**
  `NetHost.AStepWithNoAnswerFailsAsTheRunnerSaid` failed for all three faults.
- **Tests, 452 to 447:** `net_command_test.cpp`'s seven cases went with the runner. Six
  have their like in Dannan's `supervise_command_test.cpp` (0.14.1); the seventh, no
  shell, is `NetHost.AnArgumentIsNeverParsedByAShell`, against Dannan's real runner.
- **Gate on node-b:** release, g++, **445 passed, 2 skipped** (no xfs: project quotas and
  the bounded disk volume); clang, the same; clang-tidy, 81 files, nothing found; the
  check passes.
- Tip `265ff14`, squashed onto `develop` as `e7eac12` with the branch's exact tree, pushed
  to origin and forge. Hosted run 48716945314 passed, all six jobs. The
  branch is deleted on both servers.

## A scope of Louhi's on every route, and no hollow check (2026-12-11)

`feature/scope-every-route` and, on top of it, `feature/ci-no-empty-check`.

- `GET /v1/projects`, `/v1/status` and `/v1/openapi.json` took any signed-in token; one
  with no `louhi:` scope is refused now (403). `Scope::any` means any scope of Louhi's.
- **Red first:** 4 tests fail without the fix.
- **Gate on node-c:** release, g++, **451 passed, 1 skipped** (project quotas); clang, the
  same; clang-tidy, 83 files, nothing found; the check passes in a git tree.
- `tools/ci.sh check` and `tidy` fail when they find no source. Red first: with no git
  tree the old `check` passes having read nothing; the new one fails there and with an
  empty index, and passes on the real tree. The tidy above was run by it.

## Squashed onto develop, and the hosted CI passes (2026-12-11)

| Branch | Tip | Squash | Hosted run |
|---|---|---|---|
| `feature/dagda-store` | `637e6e6` | `a9fd065` | 48707786290: all six jobs pass |
| `feature/ioc-check` | `56c1bfe` | `49e4f8a` | 48708567259: all six jobs pass |
| `feature/openapi-file` | `74e0b33` | `fa6dee2` | 48709288381: all six jobs pass |
| `feature/scope-every-route` | `7e9e5f5` | `150d2c2` | 48710125451: all six jobs pass |
| `feature/ci-no-empty-check` | `92cf643` | `3771b7f` | 48710970235: all six jobs pass |

Each squash has its branch's exact tree, on a parent the branch contains; the branch is
then deleted on origin and forge. First run: release, clang and coverage 429 passed,
events 432, 14 skipped each; tidy 81 files; coverage 97.3% of lines; the longest job
5m14s. Second run: 435 passed, events 438,
14 skipped each; tidy 83 files; coverage 97.7% of lines. Third run: 436 passed, events 439,
14 skipped each; the same tidy and coverage. Fourth run: 438 passed, 14
skipped. Fifth run: 438 passed, events 441; tidy 83 files; coverage 97.7% of lines (5360 of
5485).

## The hosted workflow's commands pass in a container (2026-12-11)

`feature/dagda-store`, in `debian:trixie` containers on node-a, node-b and node-c, with
the stack from its published packages: Dannan 0.14.1, Dagda 0.8.2, Lir 0.2.1, Lugh 0.8.0.

- **check** passes; **tidy**, 81 files, nothing found.
- **release**, **events** and **clang** each built and failed one test,
  `HostFilesTest.AnOutputDirectoryIsMadeItsOwnersAloneAndRemovedFollowingNoLink`
  (428, 431 and 428 passed, 14 skipped each): it gave a directory to user 100000, which
  a container with remapped users does not have. It uses 1000 now (`637e6e6`).
- **coverage**, at `637e6e6`: **429 passed, 14 skipped**, that test among the passes; 97.3% of lines
  (5334 of 5482), 93.3% of functions (851 of 912). The three steps above were not run
  again: coverage runs the same suite.
- The skips: 13 want a Docker socket, 1 project quotas. The containers are removed.

## LLMS.yaml on develop (2026-12-10)

The maintainer, relayed: "push a live LLMS.yaml now to default branch on all
repos, in one commit".

- `908f88e` on `develop`, origin and forge: the file and its README link, saying
  only what `develop` has (records in memory, RSA chains not refused, no
  `docs/openapi.json`), `checked_against` 0.3.0. Its public address answers 200.
- Merged into the three branches, which keep their newer text.
- Documentation only: the format's checker passes; nothing was built or run.

## LLMS.yaml onto the format's 0.7.0 (2026-12-10)

On `develop` since 2026-12-11.

- `manifest` links for Louhi, Lugh and Lir; `provided_by` on the three
  interfaces Louhi uses; the API as two entries, HTTP and HTTPS, since
  `transports` is now one stack of layers and not a choice.
- Documentation only: the format's checker passes; nothing was built or run.

## The OpenAPI document in the docs (2026-12-10)

On `develop` since 2026-12-11.

- `docs/openapi.json` is what `/v1/openapi.json` answers, to read without a
  node; the README and `LLMS.yaml` point at it.
- `OpenApi.TheCopyInTheDocsIsWhatANodeAnswers` compares the two byte for byte.
  When they differ it writes the right text into the build tree and names it,
  never into the source tree: a test does not change what it checks.
- **Red first:** it fails with the file absent, and passes with the file that
  run wrote.
- **Gate on node-e:** release, g++, warnings as errors, the same packages as the
  update below: **439 passed, 14 skipped** of 453 (452 and 1 new). Formatting
  clean.
- **Clang, on node-c:** the check passes; clang release, **436 passed, 14 skipped**
  of 450 (the 3 Lir publisher tests are not built in that step). Clang-tidy,
  83 files: nothing found.

## Inversion of control, checked by a test (2026-12-10)

On `develop` since 2026-12-11.

- `DockerDriver` takes its `LocalHttp` and a `TimeSource` from the root, and
  `api::Client` a `TimeSource`: one deadline now covers connecting and the
  answer. `DiskCredentialFile` is out of the command code, in
  `ctl/credential_file.{h,cpp}`.
- `test/ioc_check_test.cpp`: outside two roots and three adapters nothing names
  a clock, the environment, a thread, a process, a file write, randomness, a
  concrete sink or adapter, or a lock that is not Dannan's. It also fails for an
  exemption no longer needed.
- **Red first:** with the driver's and the client's deadlines put back on
  `steady_clock`, `TheRequestsOfOneOperationShareItsDeadline` and
  `ConnectingSpendsTheSameDeadlineAsTheAnswer` both fail; injected, both pass.
- **Gate on node-e:** release, g++, warnings as errors, the same packages as the
  update below: **438 passed, 14 skipped** of 452 (446 and 6 new); the same
  skips. Formatting clean.
- **The workflow's own steps on node-c:** `tools/ci.sh check`, `clang` and `tidy`
  all pass at `7b09832`. Clang: **435 passed, 14 skipped** of 449, the same skips;
  the 3 fewer are the Lir publisher's, which that step does not build.
  clang-tidy: 83 files, nothing found.

## The dependency update builds and passes (2026-12-10)

On `develop` since 2026-12-11.

- **Found by building it:** Dagda 0.8.2's node makes its one `Context`, so
  `louhi-node` takes it from there (`30c6b1e`); the quota code is kept to Linux
  (`fc0a0c4`); `test/events_lir_test.cpp` used a Lir header that `liblir-dev`
  does not ship, and its fake roster lacked an overload of Dannan 0.13.0.
- **Gate on node-c:** release, g++, warnings as errors, with Dannan 0.14.1,
  Dagda 0.8.2, Lugh 0.8.0 (staged) and Lir 0.2.1: **432 passed, 14 skipped** of
  446. The skips: 13 real-Docker tests, 1 XFS quota test.
- **Also in it:** the store's load reads one exact head (`list_at`), and `ready()` waits
  for Dagda's caught-up answer and for the mirror to hold what it covered; `decoded()`
  refuses a malformed escape, Dannan's default being literal now; Louhi's own Boost.JSON
  translation unit is gone. The published Lugh 0.8.0 is the staged file, by its sha256.
- **The events job's one hosted failure** (main, 2026-11-23): a test fault. The
  stepped clock was moved on as Lir's client reconnected, which ran out the new
  attempt's CONNACK timeout, and its retry waited for a clock nobody moved. With
  that order forced, the test fails 3 of 3, at the hosted run's assertion and
  after the same 10 seconds; the same wait with the clock left alone passes 50
  of 50. With the fix the three events tests passed 200 times running.

## LLMS.yaml written (2026-12-10)

- The project's map for people and agents, in the repository root, linked
  from the README. Valid against version 1 of the schema; every path exists,
  every interface and standard named has its entry, every URL answered.
- Documentation only: nothing was built or run, so there are no gate counts.
- No `distribution` section: no Louhi package can be fetched by the public
  yet. The API's OpenAPI document is served by a node and is not a file, so
  the manifest points at the route table it is made from.

## 0.3.0 released: onto Dannan 0.11.1, a task's logs, and the neptune trial (2026-11-23)

- **Pins:** Dannan 0.11.1, Dagda 0.4.0, Lugh 0.6.0; Lir develop `1223ea2`
  (its client on Dannan 0.11.1) for the events build; the package builds
  against `libdannan-dev (>= 0.11.1, << 0.12~)` and `libdagda-dev (>=
  0.4.0, << 0.4.1~)`.
- **Adopted from Dannan:** the node's own settings through
  `add_node_settings` and `node_config` under `cluster.*` (renamed for
  operators: README note); `RandomId<Tag>` for task and request ids
  (`model/ids.cpp` gone); `encoding::base64url` for the registry
  credential; `Prefix::parse`'s host-bits refusal (Louhi's own check
  gone); the fuzz targets on `dannan::fuzz` with seeds, run by
  `fuzz_smoke_test` in `louhi_tests` on every gate; `DANNAN_SANITIZE` in
  the ASan and TSan steps with the library checked for the runtime.
- **GetTaskLogs (step e):** `Driver::logs`, Docker's multiplexed log
  stream parsed and bounded (`parse_logs`, fuzzed), nanosecond times,
  text made UTF-8 by Dannan's `utf8_length`; `GET
  /v1/projects/{project}/tasks/{task}/logs` (409 `elsewhere` from another
  node, 404 once the containers are gone, 400 lines at most, `next` for
  paging); `louhi-ctl logs`.
- **Packaging:** the service keeps the `louhi` user with four
  capabilities for output volumes (the maintainer, 2026-11-23: CAP_CHOWN,
  CAP_FOWNER, CAP_SYS_ADMIN, and CAP_DAC_OVERRIDE to remove what a task
  left); an output directory is bounded before it is given away, and its
  quota limit is cleared when it is removed (found by the trial).
- **The trial on neptune** (the maintainer's yes, 2026-11-22/23): a
  `louhi-node` from the build tree, its own Dannan cluster (port 7637),
  signed in against neptune's Lugh 0.6.0 (an admin client for the project
  and quota, a service principal for the rest); Louhi's own tests ran as a
  task in `debian:trixie` (the build tree and host libraries read-only, a
  64 MiB output volume): **160 passed**, read back by `louhi-ctl logs` and
  from the output directory (owned by the remapped root, xfs project
  quota of 64 MiB confirmed with `xfs_io`). Everything removed after,
  with board notes. A slip in the teardown script compared quota ids as
  strings and cleared stale Docker project limits too; neptune had no
  container or size-bounded volume then, so nothing was unbounded; fixed.
- **Tests:** 422 to **429** (431 with Lir on).
- **Gates:** release on node-d 427 passed, 2 skipped; release on node-c
  **429 of 429** with the xfs quota test, twice (the trial's build and the
  quota-limit fix); clang 427, ASan and TSan 427 each (no report, the
  library instrumented), events 430 (2 skipped: no xfs); fuzz, four
  targets 60 s each, no crash.
- **The deb** from the tag on node-c: `louhi_0.3.0_arm64.deb` and its
  dbgsym, lintian clean. Its Depends name `libdannan0.11 (>= 0.11.1)` and
  not Dagda's (nothing of Dagda's is linked at run time yet): the README
  and `docs/packaging.md` said otherwise, corrected on `develop` after the
  tag. Lugh removed the trial's clients and the `louhi` api; Lugh keeps
  tombstones, so neptune's Lugh never takes the scope prefix `louhi` again
  (a later trial there takes another prefix, or a fresh Lugh).
- **Decided on the way:** service discovery depends on no other project's
  DNS (the maintainer, 2026-11-23; a request to Manannan withdrawn);
  Dannan's DNS client (0.13.0), process runner and node-program helper
  (0.12.0) are noted in ACTIVE.md; no preferred node (the maintainer).

## 0.2.1 released: the node's offer on a shared machine (2026-11-23)

- **Why:** on neptune Louhi's cores are one 2-core claim on the board, but
  the node reported the whole machine, so capacity admission could run 4
  cores of work under it (the coordinating session's recommendation).
- **What:** `--offer-cpu-millis` and `--offer-memory-mib`
  (`runtime.offer_*`): the node reports, and admits against, the smaller
  of the offer and the machine (`node::Facts`).
- **Tests:** 421 to **422** (one: the offer caps the total, never past the
  machine).
- **Gate** at `92cb640`: release, clang (with Docker), ASan and TSan on
  node-b and node-a, **420 passed, 2 skipped** each (no xfs), no sanitizer
  report; events (Lir on) **423 passed, 2 skipped**.
- **The deb** from the tag on node-c: `louhi_0.2.1_arm64.deb` and its
  dbgsym, lintian clean.
- **Cut:** squashed onto `main` as `2b8cf32` "Release 0.2.1", tag `0.2.1`;
  `main` merged back into `develop`, trees identical. The board's Mac guard
  is off since (the maintainer, 2026-11-23): `build/pi.sh <pi> clang` runs
  again under a claim.

## 0.2.0 released: what the build cluster needs to run on Louhi (2026-11-22)

- **Why:** the maintainer said yes in principle to moving the build
  cluster onto Louhi (2026-11-22, by the coordinating session), a trial on
  node-c first; ACTIVE.md item 1.
- **What:** (a) a task run on its own that its node reports stopped holds
  nothing of its project's quota or its node's capacity
  (`model::finished`, `holds_resources`; `Assignment` carries this node's
  stored status); (b) RunTask admits against the node's capacity (409
  `capacity`, 503 `capacity_unknown`); (c) `louhi-ctl login
  --client-secret-file`, the client credentials grant, the secret's path
  kept and never the secret, a file others may read refused; (d) a
  finished task's containers and volumes kept for
  `--retain-finished-hours` (24) after the store holds its report, then
  removed, and never launched again; (f) host mounts (the maintainer's
  four controls): `host` volumes, a path inside an operator-listed
  directory, resolved and refused outside it, always read-only; `output`
  volumes, a directory per task in the operator's output area, owned by
  the container's root (from Docker's root directory name), bounded by an
  xfs project quota, `nosuid,nodev`, removed with the task
  (`runtime/host_files.*`). Logs (e) wait for Dannan 0.10.x, the
  maintainer's call.
- **Tests:** 386 to **421** with Lir off (423 with it on): 35 new, none
  removed; two older tests changed for the new rules (a list test now sees
  this node's own capacity report; the codec's undefined volume kinds are
  0, 5 and 255, as 3 and 4 are host and output).
- **Gate** at `ce80724`: release on node-c **421 of 421**, the xfs quota
  test included (`LOUHI_TEST_XFS_OUTPUT=/var/lib/docker/louhi-test-output`,
  removed after); ASan and TSan on node-d **419 passed, 2 skipped** each
  (no xfs), no sanitizer report; events (Lir on) on node-c **423 of 423**;
  fuzz, four targets 60 s each, no crash; clang on node-d **407 passed, 14
  skipped** (the ssh line set no Docker socket: the real-Docker tests ran
  in the other steps). The clang step was first blocked by the board's
  guard, which matched "clang" among the command's arguments; the
  coordinating session found the defect and gave the sanctioned form, a
  direct ssh line under the claim (the fix is put to the maintainer).
- **The deb** on node-c from `ce80724`: built, lintian clean; and from the
  tag: `louhi_0.2.0_arm64.deb` and its dbgsym, lintian clean.
- **Cut:** squashed onto `main` as `d81c5f3` "Release 0.2.0", tag `0.2.0`
  annotated on it; `main` merged back into `develop` (`f4f70a1`), trees
  identical.
- **Decided on the way:** host mounts with four controls (the
  maintainer, after "volumes only" and a question on the risk); logs wait
  for Dannan 0.10.x; Docker stays on all four Pis (already installed); the
  trial's output area is `/var/lib/docker/louhi-output` on Docker's xfs.

## 0.1.1 released: Louhi onto Lugh's relying-party pieces (2026-11-22)

- **What moved to Lugh** (the lower project keeps what two need): the Lugh
  plugin holds `lugh::client::RelyingParty`; the node's Lir token is
  `lugh::client::TokenSource` over every issuer, failing over (it was the
  first issuer only); `louhi-ctl` reads discovery through
  `lugh::client::discover()`; `ctl_test` runs on lugh_client's
  `testing::FakeHttps`, with `test/fixtures/issuer.h` keeping the
  discovery document and the form parser. `auth/service_token.*`, its 11
  tests and Louhi's scripted fake are deleted. Six of the 11 were covered
  by lugh_client's own tests already (checked: `client_oauth_test.cpp`
  for the assertion and the Basic header, `client_relying_party_test.cpp`
  for the rest); the other five the Lugh session took into Lugh's suite
  (develop `51044cd`, 50 runs each in debug, ASan and TSan), and Lugh
  0.4.0 carries them. Kept: the API's own bearer parsing, as Louhi's core
  builds without Lugh.
- **Tests:** 397 to **386** with Lir off, 400 to **389** with it on: the
  11 above, and nothing else.
- **Gate** at `2dadbd7`: release, clang, ASan and TSan on node-b, **385
  passed, 1 skipped** each (the bounded-storage test), no sanitizer
  report; events (Lir on) on node-c **389 of 389**. The ASan and TSan
  steps ran once. A first build failed on `-Werror=shadow` in the new
  `ctl_test` helper (a local `out` beside the fixture's): fixed before the
  gate.
- **The deb** on node-c from `2dadbd7`: built, lintian clean.
- **Cut:** squashed onto `main` as `ddd285d` "Release 0.1.1", tag `0.1.1`;
  `main`, the tag pushed; `develop` had the 0.1.0 record commit `main`
  lacked, so `main` was merged back (`2683f3d`), trees identical.
  `feature/lugh-relying-party` and its worktree deleted, locally and on the
  remote.
- **Decided on the way:** Lir's rewritten broker refuses retain and wills
  until Dagda's D6 and D5, so Louhi keeps its Lir pin and events off until
  then (ACTIVE.md, item 6); node-d is used as the other Pis (the
  coordinating session confirmed the maintainer's 2026-11-20 word).
  `build/pi.sh` (untracked) takes `LOUHI_CI_JOBS`, so a 1-core claim runs
  at `-j1`.

## 0.1.0 released (2026-11-22)

- **Final gate on node-c** (Docker on xfs, so storage is bounded): the
  release step on the release branch's head `7091b9c`, **397 passed, 0
  skipped**, `DockerDriverTest.ADiskVolumesSizeIsKeptWhereStorageIsBounded`
  included; not throttled. The sanitizer, fuzz and coverage gates are
  node-b's at `8534fc9`, the same code (below).
- **The deb** on node-c from `7091b9c`: `louhi` and `louhi-dbgsym` built,
  lintian clean (errors and warnings). The first try failed before
  building: the rsync'd mirrors kept the Mac's owner and git refused the
  clone; `chown -R root:root` fixed it (ACTIVE.md, "The deb on node-c").
- **Cut:** `main` made from `develop` (`fc5315f`), the release branch
  squashed onto it as `81b9b22` "Release 0.1.0" (its tree identical to the
  branch's), tag `0.1.0` annotated on it; `main`, the tag and `develop`
  (fast-forwarded to `main`) pushed. `feature/release-0.1.0` and its
  worktree deleted, locally and on the remote.

## 0.1.0 readied; the history scrubbed; repins (2026-11-20 to 22)

- **History scrub** (the maintainer's word): hosts, addresses, user paths
  and his name outside copyright notices rewritten in every branch and
  force-pushed; checked again from a fresh clone with lines joined, so a
  name split across a line break would show: none. The backups are in
  `../backups/2026-11-20-louhi.tar.gz` (local only).
- **Repins:** Lir `6268fef` to `e40dd2e` and Lugh `dbb0573` to `53a3280`
  (the same trees, rewritten), then Lugh to its `0.2.0` tag. Lugh 0.2.0's
  relying-party pieces duplicate Louhi's: moved after 0.1.0 (ACTIVE.md).
- **Events off by default:** Lir's 0.1.0 is its rewrite and ships no
  client, so `LOUHI_BUILD_LIR` defaults off; `tools/ci.sh events` and a CI
  job build and test them on `e40dd2e`. 0.1.0 has no events.
- **Release branch** (`feature/release-0.1.0`): README on installation and
  use, `docs/architecture.md`, `docs/packaging.md`, man pages, `debian/`
  (debhelper 13; `louhi.install` dropped, as a single binary package
  installs straight into `debian/louhi`), `tools/build-deb.sh`, a release
  badge. Every link checked (200).
- **Repository:** `CODE_OF_CONDUCT.md` (the stack's Contributor Covenant),
  GitHub description and topics; CI on develop, main and pull requests
  only, markdown ignored, superseded runs cancelled, CodeQL on main and
  weekly.
- **Gates on the release branch:** on node-c with Lir on (the first run),
  then on node-b at `8534fc9` with Lir off: release, clang, ASan with
  UBSan, TSan and coverage **396 passed, 1 skipped** each (the storage
  test node-b's Docker cannot run), coverage **99.1%** of lines (4870 of
  4912), no sanitizer report, the four fuzz targets 60 s each clean.
  Every stack library in the sanitizer builds carried the sanitizer's
  symbols (`nm`), built from source. The deb built and lintian clean on
  node-c (`23d3f81`), with Dannan 0.9.2's and Dagda 0.3.2's packages
  installed there.
- **Incidents:** (1) a gate's steps reused build trees on a Pi whose CMake
  cache still held `LOUHI_BUILD_LIR=ON` after the default moved, so four
  steps tested the events build; every CI step now names the option, and
  those steps ran again. (2) The tidy step checks every source, the
  events code included, and failed once Lir was not fetched; it fetches
  Lir now. (3) Hosted CI failed on the old Lugh pin after the rewrite;
  fixed by the repin.
- **Python audit:** none in Louhi; Codecov's uploader is the one indirect
  use.

## A task's interface on its node: the command runner, the veth plan, nft (2026-11-20)

Designed first ("A task's network namespace"): a sandbox container per task
holds the network namespace its containers join; the host end of a veth pair
is named from the task id, so a restarted agent re-derives whose it is.

- `net/command.h`: `Commands`, and `ProcessCommands` on posix_spawn: a fixed
  argument list, never a shell, the program found on a fixed system PATH,
  input on stdin and output (bounded at 64 KiB, cutting said) over Unix
  socket pairs so a child that exits early raises no SIGPIPE, SIGKILL at the
  deadline, the child reaped without blocking, one posted completion.
  Interim: Louhi and Macha both need it, so it moves into Dannan (item 23),
  which starts from this one.
- `net/host.h`: `attach_plan` and `detach_plan` as argument lists (a veth
  pair, its far end moved into the sandbox's namespace as eth0 with the
  task's address and a default route, proxy ARP on the host end so the task
  needs no gateway address, the address routed to the host end in the VPC's
  routing domain); `IpHost` runs a plan step by step, undoes the pair on a
  failure and names the step; a pair not there is no error to remove.
  Names, addresses and process ids are checked first.
- `NftFirewall`: `Firewall` by `nft -f -`; a removal is add-then-delete, so
  it succeeds whether or not the table was there.
- Nothing calls them from the agent yet, and the real drivers have not
  touched a node: that needs the maintainer's go-ahead on a Pi (`CLAUDE.local.md`).
- The design's "a single node places on itself" is struck (the maintainer: no
  single-node code); the maintainer's answers to the stack's questions and his Q6
  ruling are recorded in ACTIVE.md.

Gates on node-b: release **334 passed, 1 skipped**; ASan with UBSan
and TSan **334 passed, 1 skipped** each (the skip is node-b's: Docker on
ext4 cannot bound storage). 335 tests, 318 before.

## Coverage to 99.2% of lines; two bugs it found; stale objects on a Pi (2026-11-20)

the maintainer: "You will maintain ~100% code coverage on all code." Measured on a Pi
with Lugh and Dagda built in (hosted CI cannot build Lugh's plugin on
macOS): **95.3% of lines and 95.1% of functions before, 99.2% and 97.7%
after**, 400 tests (356 before).

- New tests across the agent, the API, its HTTP server and client, the
  Docker driver's error paths (against a fake daemon, `fixtures/fake_daemon.h`,
  so they run everywhere), the Lugh plugin, the registers, the store and
  the network host. `events_lir_test.cpp` tests the Lir publisher against a
  small fake Lir on a localhost socket speaking MQTT through Lir's own
  codec: CONNECT with a fresh password and the will, QoS 1 and retain,
  refusals counted and never retried, a full queue counted.
- Left uncovered, by choice: the fallthrough returns after exhaustive enum
  switches (`-Wreturn-type` needs them), lines gcov reports for closing
  braces and initialisers, a `catch (...)` reachable only by allocation
  failure, and one accept racing the server's stop.
- **Bug: a runtime message holding a NUL** made the task's status fail
  validation and be dropped, so the task kept showing its earlier state.
  The agent's reasons now replace a NUL (test first).
- **Bug: admission skipped an undecodable definition's resources
  silently.** It now says so in the log. A damaged latest revision makes
  RunTask fail inside Louhi rather than run another revision.
- **A test race found by TSan**: the Lir test's stop callbacks set a promise
  on the waiter's stack, which `set_value` could still be using as it died.
  The callbacks now share it.
- **Stale objects on node-b.** `build/pi.sh` synced with `rsync -a`, keeping
  the Mac's file times, so switching the Pi's tree between branches could
  leave an object built from another branch's source that ninja took for
  current. `Api` was compiled from an older `api.cpp` than the test saw, and
  its destructor met a corrupted map. `pi.sh` now syncs by content, every
  Louhi object on node-b was removed, and develop was gated again from clean
  objects: release, ASan and TSan **355 passed, 1 skipped** each, 356 tests.
  So the route-table gate below counted 351 where the true count was 356:
  stale objects had left five tests out of that binary. Hosted CI, which
  builds from nothing, passed every one of those merges.

Gates on node-b: release, ASan with UBSan and TSan **399 passed, 1
skipped** each (the skip is node-b's: Docker on ext4 cannot bound storage).

## The API's route table, its OpenAPI document, and /v1/status (2026-11-20)

The dashboard's first step (`TODO/2026-11-20-dashboard.md`, "Order" 1 and
part of 2), which waits on nothing.

- `api/routes.h`: the API's routes as one table (method, path template,
  scope, operation, operation id, summary). `Api::handle` matches the path,
  checks the path's names, answers 405 for a method no route takes, checks
  the route's scope once from the table, then runs the operation: the
  handlers no longer check scopes themselves.
- `GET /v1/openapi.json` (any valid token): OpenAPI 3.1, its paths from the
  route table and its schemas written beside them, built once. A test checks
  every route against the document and every documented path against the
  routes, and that every reference resolves; Dannan's HTTP core will give
  that check to every service (`check_openapi`), and Louhi moves onto it.
- `GET /v1/status`: this node's id, version, readiness and the store's
  state; `louhi:admin` also sees its task count and its last NodeStatus.
- A few malformed paths now answer 404 "the path" rather than naming a
  part; every status code is unchanged, and every earlier test passes as
  written.

Gates on node-b: release, ASan with UBSan and TSan **350 passed, 1
skipped** each. 351 tests, 346 before. The first release run failed to
link: `build/pi.sh` kept the Mac's file times, so ninja took an object
built from another branch for current; it now syncs by content.

## louhi-ctl's settings in YAML through Dannan's config reader (2026-11-20)

the maintainer: "All service config must be in yaml, using yaml-cpp", read through
Dannan's `config::Reader` under the no-duplication rule.

- louhi-ctl's own argument and environment parsing is gone: `read_args`
  declares its settings to Dannan's Reader (a config file, then `LOUHI_*`
  variables, then flags; `--config`, `$LOUHI_CONFIG`, or
  `~/.config/louhi/config.yaml`). A config error is a usage error.
- Login writes its settings (issuer, client id, endpoints, scopes, CA) to
  `config.yaml` with yaml-cpp's emitter (nothing else in the stack writes
  YAML, so writing stays Louhi's), and the tokens to an owner-only
  `credentials.yaml`, both through `durable_replace_file`.
- An old `credentials.json` at the default path is moved once, so nobody
  logs in again; logout removes it too.
- Three gaps in Dannan's Reader are worked around here and go into Dannan's
  second minor (its item 27): a value flag given twice, a lone "-" operand,
  and an empty variable read as unset. The workarounds go when it ships.
- Louhi finds and links yaml-cpp itself (Dannan links it privately).

Gates on node-b: release, ASan with UBSan and TSan **345 passed, 1
skipped** each. 346 tests, 335 before.

## Networking groundwork: the network records, security groups as nftables (2026-11-20)

The design first ("The network records and security groups in detail"),
then the tests, then the code; on `feature/network-records`, squashed onto
develop (the maintainer's word to the stack: features on branches, squashed).

- `model/network.h`: Vpc, Subnet, RouteTable and SecurityGroup, with
  their checks. Ranges are IPv4 with no host bits, parsed by Dannan's
  `listen::Prefix` with one spelling each; a VPC or subnet is /16 to /28.
  `check_subnet` (inside its VPC, overlapping no sibling, the sibling
  named) and `check_route_table` (no route inside the VPC's range, which
  is local) need other records, so they are checks apart from
  `validate()`. `route()` is local first, then the longest prefix.
  A security rule is any, tcp, udp or icmp, ports only for tcp and udp,
  exactly one peer, a range or a group.
- Codecs for the four (kinds 8 to 11, format version unchanged), keys
  under `vpc/`, `subnet/`, `routetable/` and `securitygroup/` by project
  and VPC, and the `record` fuzz target over the new decoders.
- `net/firewall.h`: `resolve()` turns a task's groups into rules with every
  peer a range (a group peer is its members, one with none matches
  nothing); `render()` writes one nftables table of the task's own,
  replaced whole (add, delete, define), on its host-side interface:
  established and related accepted, invalid dropped, the rules accepted,
  the rest dropped, each direction alone. Interface names are checked, so
  no record writes into the rules. `Firewall` is the interface the `nft`
  driver will implement with the task namespaces (step 9).
- Found by the first run: the design's own rule refused a default route
  (`0.0.0.0/0` overlaps every VPC). The rule is AWS's: a route may not lie
  inside the VPC's range. Fixed in the design, the check and its test. A
  codec test used kind 8 as its unknown kind; it now uses 12 and 255.

Gate on node-c: **318 passed**, none skipped (302 before). Before
the merge (the maintainer: sanitizers on a feature's completion), on node-b:
ASan with UBSan **317 passed, 1 skipped**, TSan **317 passed, 1 skipped**
(`DockerDriverTest.ADiskVolumesSizeIsKeptWhereStorageIsBounded`: node-b's
Docker is on ext4, which cannot bound storage). The first TSan build
stopped in Lugh's client, whose warnings are errors by default while g++
warns inside Asio under `-fsanitize=thread`; a fetched Lugh's warnings are
now errors only where Louhi's are (develop `6971f64`).

## The stack's audits: what Louhi moved first (2026-11-20)

the maintainer's two audits (no duplicated functionality; no special node) were
negotiated among the sessions through the coordinating session,
which keeps the converged plan
(`../lir-develop-cluster/TODO/2026-11-20-cluster-stack-placement.md`,
"Louhi"). Louhi agreed it, correcting item 3. What it released to Louhi
alone, done:

- **Dannan's `RetryState`** for the agent's restart budget and backoff
  (`Policy::restarts` is a `dannan::sched::RetryPolicy`; a quiet window
  starts the backoff again; a launch backs off and is never parked) and
  for the service token's backoff. The two never-parking policies take
  the plan's interim form (no budget, a 1 ms window, no run bound) until
  Dannan names one. One new test: after a quiet window a service task's
  backoff starts again.
- **Dannan's `hex`/`unhex`** for task ids; **`percent_encode`** for the
  Docker API's query strings (it was the unreserved set, byte for byte).
- **louhi-ctl tries every endpoint it knows** (S11): `--endpoint`
  repeatable, `$LOUHI_ENDPOINT` a list, every endpoint given at login
  saved (an older single `endpoint` is still read). A call goes to the
  next endpoint past one that cannot be connected to (nothing was sent),
  and a GET past one that gave no answer too; a write that may have
  reached a node is never sent to another, and the person is told it may
  have happened; any HTTP answer is the answer. Eight new tests.
- Item 3 (`api/client.cpp` onto Lugh's `HttpsClient`) is not a straight
  duplicate: Louhi's client speaks plain `http://`, which the maintainer ruled for
  the API. Settled with the coordinator: it moves once, onto Dannan's
  HTTP client if the maintainer says yes to the HTTP question, else onto Lugh's once
  it takes `http://`. Left as it is until then.

Gate on node-c: **302 passed**, none skipped (293 after the
RetryState move, 292 before). Two runs failed to compile first (a call to
the old backoff left in; local names shadowing in `ctl.cpp`), fixed.

## Step 4 begun: Dagda fetched, the revision and admission registers (2026-11-20)

- **the maintainer's rulings written into the design** ("What the stack provides",
  "Records", "Placement", "Projects and quotas", the API): records in one
  every-node head space of Dagda 0.3.2 in a domain "louhi"; the Task merge
  (a stop absorbs, else last-writer-wins on the hybrid clock); revision
  numbers and quota admission from agreement registers, their acceptor
  state in Dagda's `AcceptorStore`. The earlier "quota enforced twice"
  is replaced by admission through a register.
- **The space's owner.** Dagda 0.3.2 has none outside its test fixtures.
  Asked, the maintainer: "Dagda only does this if other projects that use Dagda can
  use this feature." It is Dagda's ruled register map (slice 3), which
  serves Lir, Lugh, the catalogue and the leases as well, and goes into
  Dagda's next release (the maintainer's ruling in the Dagda session). Louhi writes
  no owner, so its records wait for that release.
- **Dagda fetched** at `0.3.2` (`LOUHI_BUILD_DAGDA`, default on), with
  Dannan declared `OVERRIDE_FIND_PACKAGE` so Dagda's `find_package` takes
  the fetched one, and Dagda `EXCLUDE_FROM_ALL`. Dagda is private, so
  `tools/ci.sh` builds with it only where `../dagda` or
  `LOUHI_DAGDA_REPOSITORY` is, and hosted CI and CodeQL build without it.
  Configured, built and linked on node-c; Dagda's `install(EXPORT)`
  raised nothing. Told to the Dagda session.
- **`louhi::admit`**, Louhi's registers on Dannan's agreement:
  - `admit/registers.h`: a family's revision counter (the next revision,
    and the last 256 requests with what each was given, so a request asked
    again is answered with its own number; one retried past that window
    gets a new number, leaving a gap, never a duplicate); a project's
    admitted tasks, by id with each one's CPU and memory, usage derived
    from them and never counted, admitted all or none within the quota's
    tasks, CPU and memory, a refusal naming the limit and committing the
    value unchanged (a change cannot refuse); a release by task id, so it
    gives a share back once. Every change is `repeatable`, and leaves a
    value that does not decode as it was, with an empty result its caller
    refuses rather than throwing on Dannan's strand. Codecs versioned from
    1, bounded, in order, exact.
  - `admit/agreement.h`: `Registers`, implemented on `agree::Agreement`
    (`AgreementRegisters`, the slot by `slot_of`, the replica set the
    caller's), and `take_revision`, `admit_tasks`, `release_task`, each
    answering evidence with `unknown` when it may have taken effect.
    Nothing calls them yet: in real use they wait on the `AcceptorStore`.
  - Tested on Dannan's simulation harness (`sim::Cluster`, real
    `Agreement`s on `sim::Store`, linked through `dannan_sim_checkers`;
    a fetched Dannan has no `dannan::` alias for it): five nodes, one
    message in eight lost, one in ten duplicated, delays to 30 ms, a node
    crashing now and then, clients asking again with the same request
    until answered, eight seeds. Thirty requests are given revisions 1 to
    30, each one number however often it was asked; thirty admissions
    against a quota of ten admit exactly ten, no answer ever showing more;
    each admitted task released from two nodes at once leaves nothing
    admitted, and the twenty refused then admit exactly ten.
- **`louhi-ctl login --scope openid`** is a usage error before anything
  is sent (`LoginRefusesTheOpenidScope`): louhi-ctl needs no ID token,
  and one would fail verification after the person had answered.

Gate on node-c (never throttled, Docker on xfs with user
namespaces): **292 passed**, none skipped (277 before: one ctl test, twelve
register tests, two simulation tests). `tools/ci.sh check` passes. The
first run failed to compile (an include missing from the register test,
and dangling-else warnings in the simulation test); fixed and run again.

## Docker on all four Pis again; the full gate on Dannan 0.9.2 (2026-11-20)

- the maintainer: put Docker on all the Pis. Each Pi in turn, one core claimed, a
  note on the board before and after: `docker.io` and `docker-cli`
  26.1.5, `userns-remap: default` written before the daemon's first
  start, so it never ran without user namespaces. node-c's Docker data
  is on a 16 GB xfs loop file (`/var/lib/docker-xfs.img`, `pquota`, in
  `/etc/fstab`). What each change replaced is in `/root/louhi-work/` on
  each Pi (`nft-before-docker.txt`, `cmdline.txt.before`, `fstab.before`;
  node-c's `UNDO-xfs.txt`); the script is `build/docker-install.sh`.
  No reboot; lir-node, lugh, mimir, macha and the board stayed active,
  and the board answered on node-a after.
- node-c's stale socket from before the wipe was removed first (no
  daemon behind it).

Gate on node-c (never throttled, Docker on xfs with user
namespaces): **277 passed**, none skipped. Nothing left on the node but
the busybox image, kept as a cache.

## Dannan 0.9.2, with Lugh and Lir moved with it (2026-11-20)

- Pins: Dannan `0.8.3` to `0.9.2`; Lugh `382416d` to `dbb0573` (the
  commit Lir's Lugh plugin builds at, on the same Dannan); Lir `4443c16`
  to `6268fef` (its pushed develop, on 0.9.2). One step, as decided.
- No source change was needed. Of 0.9.0's changes for a caller from 0.8,
  Louhi uses none (`CallOutcome::peer`, `InboundHandlers`, `StateLock`);
  `durable_replace_file`'s new `FileSystem&` defaults to POSIX. Lugh's
  client dropped `public_key_der`, which Louhi never called; Lir's client
  is unchanged between the two commits. Dannan's TSan suppressions are
  still at `dannan/test/tsan-suppressions.txt`.
- Found by the first run, which aborted: node-c keeps a Docker socket
  file from before the wipe with no daemon behind it, so `build/pi.sh`
  turned the real-Docker tests on, and `AgentOnDocker`'s first failed
  ASSERT returned past its io thread, still joinable: `std::terminate`,
  the rest of the binary unrun. The test now stops its io and joins on
  every way out, so a failure fails it alone. `build/pi.sh` turns the
  Docker tests on only when the daemon answers `/_ping`. The stale socket
  is left (not Louhi's machine to change).

Gate on node-c (never throttled, no Docker since the wipe): **277
run, 264 passed, 13 skipped** (every real-Docker test). The Docker tests
have not yet run on Dannan 0.9.2; they are owed when Docker is back.

## The Pis wiped; the documents brought up to date (2026-11-19)

- the maintainer had all four Pis cleaned to a bare OS on 2026-11-18. Docker and
  `/root/louhi-work` are gone from each; the build toolchain is there.
  The records of each Pi's settings before Louhi changed them were copied
  off first, to `build/pi-records/<host>/` on the Mac (untracked).
- Dannan 0.9.0 was released meanwhile (0.9.2 the latest), so the pin move
  is first in the plan.
- `ACTIVE.md` rewritten for both; the README's status brought up to what
  is built (277 tests, images by digest, storage bounds, `--retire`,
  `louhi::ctl`).

No code changed, so no gate.

## louhi-node --retire (2026-11-17)

- Found by the Lir session: the standing Lir cluster counted a fifth,
  unreachable member, the `louhi-node` run on node-c of 2026-11-16, though
  it stopped cleanly. Dannan never drops an absent member; only
  `Nodes::retire` (an operator's word) does. The plan said otherwise and is
  corrected.
- the maintainer: Louhi needs the same command as `lir-node`'s. `louhi-node --key FILE
  --state DIR --retire NODE_ID...` opens the node's state without starting
  it and retires each id (Dannan 0.8.3 has `Nodes::retire`, so no pin
  moves). Refused while the node runs (the state lock), and for this node's
  own id; one JSON line an id, `retired` false when it was not a member.
- Checked on node-b with two `louhi-node`s on loopback and a
  throwaway key: refused while running (exit 1); b retired from a's state,
  true, then false; a's own id refused (exit 1); a malformed id a usage
  error (exit 2). Nothing left on the Pi. A `louhi-node` tool has no unit
  test; the check is by hand, as `lir-node`'s.

Gate on node-b (never throttled, Docker on ext4): **277 run, 276
passed, 1 skipped** (the storage-bound test, which needs xfs quotas), the
same count.

## Tests of their own for louhi-ctl and ServiceToken (2026-11-16)

- `ServiceToken` (`auth/service_token.h`) takes the issuer's `lugh::client::Https`,
  an executor and a timer function (the agent's `Clock::after` shape), so it is
  tested against a fake issuer and stepped time; `louhi-node` hands it an
  `HttpsClient` and the io's timer. A timer still pending holds it weakly.
- `louhi-ctl` is now `louhi::ctl` (`ctl/ctl.h`), built with the Lugh plugin;
  `tools/louhi_ctl.cpp` only binds it to the real issuer, API, files, clocks
  and streams. `api::Requester` is the interface `api::Client` implements.
- Shared fixtures: `test/fixtures/fake_https.h` (an issuer that holds each
  request until answered, or answers by a script) and `test/fixtures/timers.h`
  (moved from the agent's test).
- Tests: `auth_service_token_test.cpp` (11) and `ctl_test.cpp` (28): every
  command's call, operands one segment each, usage errors before anything is
  asked, the credentials codec and file (owner-only, replaced whole,
  bounded), the token refreshed with a minute or less left and the rotated
  refresh token kept, a refused refresh changing nothing, the endpoint's
  precedence, exit codes, the device-flow login, logout.

Found and fixed, each with its test:
- `ServiceToken::make` accepted private_key_jwt without a key or kid, and
  client_secret_basic without a secret; the OAuth client would then have
  thrown inside an io handler once discovery was read. Refused at `make`,
  as is tls_client_auth (the token's HTTPS presents no certificate).
- `louhi-ctl run-task --count -1` sent 18446744073709551615 (`stoull` wraps
  a sign), and `--count abc` exited 1; `--count`, `--revision` and `--limit`
  take digits only, else exit 2. A malformed `--endpoint` exits 2.
- `louhi-ctl` wrote its credentials with a writer of its own, against rule
  3; it uses Dannan's `durable_replace_file`.
- The promise a command waited on lived on the stack: an answer after the
  wait gave up would have set a promise already gone. It is shared now.
- The first run failed one test, and the test was wrong: its failure helper
  expected the first token after a second had been taken.

Gate on node-c (never throttled, Docker on xfs with user
namespaces): **277 passed** (238 before, 39 new), none skipped.

## Storage bounds kept for real; first live publish to Lir; louhi-node's stop (2026-11-16)

- node-c's Docker data moved onto a loop-mounted xfs file with
  `pquota` (the maintainer's go; the undo in `/root/louhi-work/UNDO-xfs.txt`). The
  driver reports `limits_storage` there. The storage test takes its kept
  branch, the agent's real task runs bounded, and a new test shows a disk
  volume's size kept: a write past it fails. Checked by hand too: 4 MiB fit
  in an 8 MiB volume, and the next write stopped at 8 MiB.
- First live publish to Lir, on the standing cluster with `louhi/#` open
  (the maintainer's choice). A `louhi-node` on node-c joined at 01:34Z and published
  its retained status on `louhi/nodes/<id>`, read back through the board.
  Its clean stop cleared it (Lir saw it cleared at 01:35:29Z).
- Found: every `louhi-node` stop hung. Main ended the io threads before
  `dannan::Node` was destroyed, and Node's client's second `stop()` waits on
  its own strand. Seen with gdb, then reproduced on a solo node. The node
  is now destroyed while its io threads still run, as `dannan-node`'s is;
  a solo node stops in 5 s.

Gate on node-c (never throttled, Docker on xfs with user
namespaces): **238 passed** (237 before, 1 new), none skipped.

## Lugh pinned at 382416d (2026-11-16)

Lugh's HttpsClient on Dannan's connector, and Lugh itself on Dannan
0.8.3, which Louhi already pins; `HttpsClient`'s constructor is unchanged.
Gate on node-c (never throttled, Docker): **237 passed**, the same
count. node-d stopped answering ssh mid-session (posted on the
board).

## Step 13, first half: images by digest, ephemeral storage bounds (2026-11-16)

- The design's detail written first ("Images in detail", "Ephemeral
  storage in detail"); the maintainer's answers: resolve through the runtime, an
  operator allow-list with per-registry credentials, xfs project quotas
  with a refusal otherwise, and scratch in two kinds.
- `runtime/registries.h`: the allow-list by domain (`docker.io` for a
  reference with no domain; no list allows none) and one credential per
  allowed registry, a user name with a password or an identity token.
- `Driver::resolve`; the Docker driver asks `GET /distribution/<ref>/json`
  with `X-Registry-Auth` (base64url, by hand), refuses an unlisted registry
  before asking, and pulls with the same header. `parse_distribution` is in
  the `docker_reply` fuzz target.
- The API resolves every container's image before a revision is admitted;
  a digest the caller sends is ignored. Refusals: `image_refused` and
  `image_not_found` (400), `image_unresolved` (503); no revision is spent.
- `TaskDefinition::ephemeral_storage_mib` (64 to 1 TiB, 1024 by default in
  the API), shared equally by its containers as `StorageOpt` `size`.
  `VolumeKind` is `memory` (tmpfs; the sum must fit in the task's memory)
  or `disk` (the local driver's `size` option). Record format 2: version 1
  was never kept.
- `RuntimeInfo::limits_storage` (overlay2 on xfs); the agent and the node's
  status refuse a node without it unless `--allow-unbounded-storage`, and
  then send no bound. `louhi-node --registry`, `--registry-credential`.
- Found on the Pis: Docker answers a storage bound on ext4 with a 500
  ("--storage-opt is supported only for overlay over xfs with 'pquota'"),
  so the driver classes it `unavailable` and the agent's launch backs off
  with that reason. Only reachable where xfs lacks `pquota`.

Gate on node-d (Pi 5, g++, Release, warnings as errors, Docker with
user namespaces, ext4): **237 passed** (207 before, 30 new). Not yet run:
any storage bound kept by a real runtime, since no Pi has xfs.

## Step 8: events on Lir (2026-11-15)

- The topics written into the design's "Events" first; the maintainer's answer on
  how the node signs in to Lir: `private_key_jwt` and `client_secret_basic`,
  both.
- `louhi/events/events.h`: a task's status retained on
  `louhi/projects/<p>/tasks/<t>/nodes/<n>`; `task.started`, `task.stopped`,
  `task.parked` on a change of state, `task.run` and `task.stop_requested`
  from the API once their writes land, on `louhi/projects/<p>/events`; a
  node's status retained on `louhi/nodes/<n>`, cleared by its will or on a
  clean stop. `EventReports` passes the agent's reports to the store first.
- `louhi/events/lir.h`: the publisher over `lir::client` at Lir
  `4443c16` (its pushed develop, with discovery in Dannan's roster),
  fetched with `LIR_BUILD_SERVER=OFF`; publishes Lir does not take are
  counted. `LOUHI_BUILD_LIR` (on); Lir is public, so hosted CI builds it.
- `louhi/auth/service_token.h`: the node's own token by the
  client-credentials grant, refreshed at two thirds of its life, with
  backoff; Lir's password callback reads it without waiting.
- `louhi-node --lir [--lir-tls] [--lir-client-id ...]`. A signing key is
  read as PKCS#8 DER, Dannan's only key format, rather than Louhi parsing
  PEM itself.
- Hosted CI's first public run failed TSan on Asio's executor count (a
  release decrement then an acquire fence, which g++'s TSan cannot model),
  reached through Dannan's connector; `tools/ci.sh tsan` now uses the
  fetched Dannan's own suppressions, as Lir does, and CI is green.

Gate on node-c (Pi 5, g++, Release, warnings as errors, never
throttled, Docker with user namespaces): **207 passed** (200 before, 7
new). Not yet run: a live publish to Lir, and `ServiceToken` against a
real Lugh (`ACTIVE.md`, "Owed, end to end").

## Step 5: the API and louhi-ctl (2026-11-15)

Merged from `feature/api` (`5c1fdce`, merge `f309ecb`).

- `louhi/api/api.h`: the design's endpoints over the store, apart from
  HTTP. Projects and quotas by `louhi:admin` only; every other operation
  behind `louhi:<project>:<read|register|run>`, checked before anything
  about the project is said. Revisions from 1; RunTask on this node, epoch
  1, admitted against the quota (tasks, CPU, memory) counting this node's
  admitted-but-unwritten tasks; a client token remembered an hour; a
  stopped task stops counting. Answers posted, never inline.
- `louhi/api/json.h`: strict, bounded bodies; unknown members refused; the
  field named, never the value; what the API shows registers back as is.
- `louhi/api/auth.h`: Bearer only, audience "louhi", unbound, before exp;
  unparsable scopes skipped.
- `louhi/api/http.h`: HTTP/1.1 on Dannan's listeners, plain and HTTPS each
  optional; body and header limits, a read deadline, one request per
  connection. `louhi/api/client.h`: the client over Dannan's connector.
- `louhi/auth/lugh.h`: the Lugh plugin, `lugh::client` at `a34770f`. With
  it, Louhi's own Boost.JSON definitions are dropped (the double-definition
  question settled); without it (`LOUHI_BUILD_LUGH=OFF`, hosted CI) there
  is no API and no `louhi-ctl`.
- `louhi-node --api-http/--api-https --lugh-issuer`; it now joins its io
  threads before the Api and store go out of scope.
- `louhi-ctl`: device-flow login, refresh, the AWS-named commands.
- Fuzz target `api_body`.
- Found at the first run and fixed: a handler that threw after taking
  `done` answered through the moved-from function (`bad_function_call`);
  the refusal now goes through a copy kept by `handle()`.

Gate on node-c (Pi 5, g++, Release, warnings as errors, never
throttled, Docker with user namespaces): `tools/ci.sh release` **200
passed** (136 before, 64 new). `tools/ci.sh check`'s format and header
checks pass. Not yet run: `louhi-ctl login` against a real Lugh.

## Dannan 0.8.3; step 5's endpoints (2026-11-15)

- Dannan repinned from 0.8.1 to 0.8.3 (`CMakeLists.txt:37`): additive for
  Louhi (the stream connector, RS256, placement copying only its answer).
  Gate on node-d (Pi 5, g++, Release, warnings as errors, never
  throttled, Docker with user namespaces): `tools/ci.sh release` **136
  passed**.
- The API's endpoints written into the design's "API and sign-on". the maintainer's
  answers: scope actions `read`, `register`, `run`; plain HTTP and HTTPS
  each the operator's choice, as Lir serves.

## User namespaces enforced; the Pis prepared (2026-11-15)

- the maintainer: user namespaces are enforced. The agent launches nothing on a
  runtime without them unless the operator allows it
  (`Policy::allow_without_user_namespaces`, `louhi-node
  --allow-without-user-namespaces`), and the node's status is not ready
  without them, as for memory limits. The fake runtime now has them; the
  real-Docker agent test allows both, since not every Pi has them.
- node-d: `cgroup_enable=memory` and Docker `userns-remap: default`
  (root in a container is uid 165536 on the node), one reboot; no daemon.json
  before (`/root/louhi-work/daemon.json.before`, `cmdline.txt.before`).
- node-b: Docker installed, `cgroup_enable=memory`, rebooted with
  the coordinating session's checks passed (lir-node and the
  scheduler active, standing by for node-a, the board answering alike). Its
  userns-remap is still to do (a Docker restart).
- node-c: `cgroup_enable=memory` and `userns-remap: default`, one
  reboot, the same checks passed (lir-node, scheduler, Docker and redis
  active; standing by for node-a; the board answering alike).
- node-a is still to do (`ACTIVE.md`, "The build Pis").

Gate on node-d (Pi 5, g++, Release, warnings as errors, never
throttled, Docker 26.1.5 with user namespaces, memory controller on):
`tools/ci.sh release` **136 passed, none skipped**. The driver's real
tests, the hardened profile among them, pass under user namespaces; the
runtime reports memory, CPU and pid limits and user namespaces all on.
Nothing left on the node.

## louhi-node (2026-11-15; step 3's node)

- `tools/louhi_node.cpp`: a Dannan node that advertises "louhi" and hosts
  the agent over the Docker driver and the in-memory store; settings through
  Dannan's config reader (`LOUHI_*`, `/usr/local/etc/louhi/config.yaml`);
  JSON event lines on stdout as `lir-node` does. Stopping it leaves tasks
  running.
- `node/status.h`: the node's NodeStatus from what the runtime says and what
  is placed on it: ready when the runtime answers and can enforce memory
  limits (or the operator allows it), every degradation a condition,
  allocation of tasks wanted running, saturating, runtime text bounded so the
  record always validates. Written under the node's key when it changes.
- `store/memory_store.h`: `Whole::never`, which the node uses. A node's
  store in memory remembers nothing across a restart, so an agent over an
  always-ready one would have taken an empty store for "nothing wanted" and
  removed every task still running from before (discipline 3). Found in
  review before it was run.
- Capacity is not advertised yet: the advert matters only to placement
  across nodes (step 6), which waits on Dannan 0.9.0.

Gate on node-b (Pi 5, Debian 13, g++, Ninja, Release, warnings as
errors, never throttled, Docker 26.1.5, memory controller now on):
`tools/ci.sh release` **133 passed, none skipped**, Docker tests included;
`louhi-node --version` prints 0.1.0. A 25 s run of `louhi-node` on loopback
with its own key: listening, the runtime described with memory, CPU and pid
limits all enforced, ready, two conditions (no user namespaces; the store
not whole), one pass, stopped cleanly, nothing left on the node.

## Store interface and the agent over it (2026-11-15; step 4's first half)

What of step 4 does not wait on a Dagda ref.

- `store/store.h`: the store as Louhi needs it: local reads by key and by
  prefix, asynchronous writes with a deadline, prefix watches as prompts.
  It promises no uniqueness, transaction or linearizable write, because
  Dagda does not.
- `store/memory_store.h`: the store in memory, for tests and a single node
  until the Dagda store exists.
- `agent/store_bindings.h`: `StoreDesired` (the tasks placed on this node
  with the revisions they name; an undecodable record or a missing revision
  is left out and logged) and `StoreReports` (statuses written under each
  status's own key).
- `model/keys.h`: `task_definition_key`, and `tasks_prefix("")` lists every
  project's tasks.

Gate on node-b (Pi 5, Debian 13, g++, Ninja, Release, warnings as
errors, never throttled, no Docker): `tools/ci.sh release` 123 ran, **115
passed, 8 skipped** (the Docker tests, which skip without a daemon; they
passed on node-c at step 3 and nothing they test changed).

## Step 3: the node agent (2026-11-15)

The `louhi::agent` subsystem: what runs a node's tasks.

- `agent/specs.h`: records to the driver's specs. Names and labels tie every
  container and volume to its task; images pinned to their digest; declared
  CPU and memory are a container's own, the rest shared and never nothing.
- `agent/agent.h`: the reconciler. Each pass lists what the runtime has by
  Louhi's labels and acts on the difference with what is placed here:
  launches (pull, volumes, create, start in order), starts what was made but
  not started, removes and remakes a half-made task, stops a task run on its
  own when an essential container exits (kept for inspection, never
  relaunched), relaunches a service's task after a doubling backoff up to a
  budget within a window and then parks it until an operator unparks it
  (discipline 2), retries a failed launch after a backoff with the reason
  reported, tears down what is wanted stopped, and removes what nothing wants
  only once the desired state is whole. It keeps only pacing between passes;
  an agent started over running containers adopts them (disciplines 1 and
  3). Runtime events only prompt a pass; a lost stream is watched again.
  Statuses are reported only on change, with a rising sequence. A node whose
  runtime cannot enforce memory limits launches nothing unless the operator
  allows it.
- `test/fixtures/fake_driver.h`: a runtime in memory, for deterministic tests
  with stepped clocks and no sleep.
- `louhi-node` is not built yet: it becomes a Dannan node with the store
  (the next steps). The real-container gate is a test instead.

Gate on node-c (Pi 5, Debian 13, g++, Ninja, Release, warnings as
errors, never throttled, Docker 26.1.5): `tools/ci.sh release` **118
passed**, first run. Among them `AgentOnDocker.RunsAndStopsARealTask`: a
busybox task placed on the node was launched through Docker, reported
running, exited with 4 and was reported stopped with that reason, then
wanted stopped and removed with its volume; nothing was left on the node. It
ran with the memory override, because the Pi kernel has no memory controller
(`ACTIVE.md`, "Waiting on the maintainer", 0).

## Step 2: the runtime driver (2026-11-15)

The `louhi::runtime` subsystem: the container runtime as the agent sees it,
and the Docker Engine driver.

- `runtime/driver.h`: the `Driver` contract in Louhi's terms (describe,
  pull, volumes, create, start, stop, remove, list, watch), every operation
  with a deadline and the caller's executor, completing once, posted, never
  inline; `Result<T>` with an `Error` kind (unavailable, refused, not found,
  timed out, malformed). `RuntimeInfo` says which limits the node can
  enforce.
- `runtime/labels.h`: the labels and names Louhi gives what it makes, so a
  node re-derives what it runs from the runtime alone.
- `runtime/docker/api.h`: the Docker Engine API (v1.41) as pure functions.
  The hardened profile: Docker's network off, no privilege, all capabilities
  dropped but eight, no new privileges, Docker's seccomp left on, an init,
  private IPC, no restart policy, CPU, memory and process limits always set,
  no swap, volume mounts only, never a host path. Scratch volumes are bounded
  tmpfs. Strict, bounded parsers for every reply, the pull progress stream
  and the event stream (Louhi's containers only).
- `runtime/docker/local_http.h`: HTTP/1.1 over the daemon's local socket
  with Boost.Beast, one connection per request, a deadline on each, bounded
  replies and stream lines, cancellable streams.
- `runtime/docker/docker_driver.h`: the driver; a name or id that goes into
  a request path is checked first, so no caller can change the endpoint.
- Fuzz target `docker_reply` (every reply parser on any bytes). Not yet run
  (owed at the release gate).

Gate on node-c (Pi 5, Debian 13, g++, Ninja, Release, warnings as
errors, never throttled, Docker 26.1.5): `tools/ci.sh release` **96
passed**, the seven driver tests among them run against the real daemon
(pull with digest, the hardened profile as the daemon records it, start,
list by label, the event stream with an exit code, stop, remove, a name in
use refused, a path-changing name refused unsent). Nothing was left behind
on the node (no Louhi containers or volumes; the busybox:1.36 image is kept
as a cache). Hosted CI on the previous push passed every job.

Found on the way, each fixed with its test:
- A complete stream line over its bound slipped through when its newline
  came in the same read (a bug; the test was right).
- The chunked-stream test's data had one chunk size miscounted (the test was
  wrong).
- **The Pi kernel boots with `cgroup_disable=memory`**: Docker on the build
  Pis discards memory limits without an error (`Memory: 0` in the record,
  "WARNING: No memory limit support"). The driver now reports
  `limits_memory`, `limits_swap`, `limits_cpu` and `limits_pids`, and the
  test asserts that a node saying it cannot limit memory indeed records none.
  Fixing the node is the maintainer's (`ACTIVE.md`, "Waiting on the maintainer").
- CodeQL's upload failed on the private repository for want of
  `actions: read` (`ade032c`).

## Step 1: records and codecs (2026-11-15)

The `louhi::model` subsystem: every record of the design's "Records" as a
type with its rules, a versioned codec, and store keys. No I/O.

- `model/names.h`: the name grammar (a DNS label starting with a letter),
  environment names, absolute container paths with no "." or "..".
- `model/image.h`: image references by the Docker distribution grammar,
  strict, printing back exactly as given; sha256 digests only.
- `model/ids.h`: task ids, sixteen random bytes, thirty-two hex digits.
- `model/records.h`: Project, Quota, TaskDefinition (containers, ports,
  environment, mounts, scratch volumes, health checks, run_once), Service,
  Task (with its placement epoch), TaskStatus, NodeStatus, each with
  `validate()` that names the field at fault and never its value.
- `model/codec.h`: each record opens with its kind and format version (1);
  decoders bound every count and length before allocating, accept only
  defined enum and flag bytes, refuse trailing bytes, and validate; encoders
  refuse an invalid record. One spelling per record.
- `model/keys.h`: store keys with a prefix per project and kind; revisions
  sort in order.
- Fuzz targets `record` (every decoder on any bytes: refused, or re-encodes
  to the same bytes) and `image_reference` (refused, or prints back the same
  text). Built only with clang; not yet run (owed at the release gate).

Gate on node-a (Pi 5, Debian 13, g++, Ninja, Release, warnings as
errors): `tools/ci.sh release` **59 passed**, against Dannan 0.8.1.
`tools/ci.sh check` passes. The first run failed one test,
`ImageReference.PathSeparators`: the test was wrong, not the parser (a first
component with a '.' is a domain by the distribution grammar, and '_' is not
in a domain), and was corrected to test what it meant.

Also: hosted CI failed on every job of the first push because
`LOUHI_DANNAN_REPOSITORY` was a CMake PATH cache entry, which turned the
GitHub URL into a directory; it is a STRING now (`2be77b3`).

## Step 0: skeleton (2026-11-15)

The library target, the version header, `louhi_tests`, the hosted CI set
copied from Lir and renamed, the rules files, the plan and the design.
Gate on node-c (Pi 5, Debian 13, g++, Ninja, Release, warnings as
errors, never throttled): `tools/ci.sh release` 2 passed, against Dannan
0.8.1. The private repository `tomdionysus/louhi` was created and `develop`
pushed, at the maintainer's word.
