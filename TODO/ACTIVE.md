# Louhi - Active Work

Last updated: 2026-12-11. `COMPLETED.md` is the record; git has the history
of this file.

## Resume here

The focus is the cryptography work: the latest Dannan and Dagda Louhi can take. On
cores, the release gates of Dannan, Dagda, Ilmarinen and Lugh go first. In order:
1. **Coverage, the last step of the hosted workflow's trial**: running on node-a since
   03:30Z on 2026-12-11 (below).
2. **The squashes onto `develop`**, when it passes: `feature/dagda-store`,
   `feature/ioc-check`, `feature/openapi-file`, then `feature/scope-every-route`. Each is
   pushed to origin and forge; the first one's hosted run is watched and reported to the
   coordinating session. Each branch is checked against its squash, recorded and deleted
   on both servers.
3. **The scope fix's gate** (Next, item 9): clang is running on node-c, then tidy.
4. **`tools/ci.sh` refuses to pass with nothing to check** (Next, item 12).
5. Dannan 0.15.0 and Dagda's post-quantum releases as each lands (Next, item 3).

Nothing waits on the maintainer but the signing of Louhi's staged debs.

**State.** 0.3.0 is released (tag `0.3.0` on `main`, Dannan 0.11.1, Dagda
0.4.0, Lugh 0.6.0, all fetched by FetchContent). `develop` is at the store
design and `LLMS.yaml` (`908f88e`). `feature/dagda-store` (pushed to origin and forge) holds
item 3: the absorbing stop in its own key, `DagdaStore` over a
`RegisterSpace` seam, `DagdaSpace` on Dagda's `Context`, and `louhi-node`
with the records in Dagda by default (`--store-memory` for tests and
trials; key custody required; a Dagda node with no DATA backend). It was
built against Dagda develop `00e0a9f` first (441 passed), and now as below.

**The dependency update** (the coordinating session's step D), on
`feature/dagda-store` (the maintainer, 2026-12-07):
- The stack from its apt `-dev` packages by `find_package` (Dannan 0.14.1,
  Dagda 0.8.2 or a later 0.8, Lugh 0.8.0, Lir 0.2.1, Boost 1.92.0), each version a
  cache variable; nothing fetched but by `tools/ci.sh asan`, `tsan` and
  `fuzz` (`LOUHI_INSTRUMENTED_DEPENDENCIES`). `debian/` repinned;
  Louhi's own Boost.JSON translation unit removed; the hosted workflows
  rewritten (below).
- The store: the load reads one exact head (`list_at`), and `ready()` waits
  for Dagda's caught-up answer and for the mirror to hold what it covered.
- `decoded()` refuses a malformed escape (Dannan's default became literal).
- `louhi-ctl login` asks for `offline_access` in the device flow: since Lugh
  0.7.0 a refresh token is given only for it, and the operator lists it for
  the client (README). Not for a service principal.

**The run** (node-c, 2026-12-10, release, g++, warnings as errors): Dannan
0.14.1, Dagda 0.8.2, Lir 0.2.1 and the staged Lugh 0.8.0; **446 tests, 432
passed, 14 skipped** (13 want a Docker socket, 1 an XFS path), no warning. The
Lugh session has been told. The staged Lugh was unpacked beside the build tree
and not installed; the published file's sha256 is the same
(`cddbaac1a40cbabce1eb54b59c644e670c8408a6e4229d0d670c0955adc601c2`, read from the
index on 2026-12-11), so the suite is not run again for it. Signing in to a running Lugh is not covered.

**The trial so far** (2026-12-11, `debian:trixie` containers on node-b and node-c):
check passes; release, events and clang each build and fail one test of theirs,
`HostFilesTest.AnOutputDirectoryIsMadeItsOwnersAloneAndRemovedFollowingNoLink`
(release 428 passed, events 431, clang 428; 14 skipped each). The test gave a directory to user
100000, which a container with remapped users does not have; it uses 1000 now
(`637e6e6`). tidy passes (81 files, nothing found, node-c). Coverage is
left: it runs the suite again with the corrected test and so stands for the other
three (`build/ci-trial/trial.sh coverage`, in the background; it gives its cores up
when the board asks and queues itself again). Scripts read the whole `claim-board
claims`: the form with a host leaves out a request to yield, until claim-board 0.6.1.

No release unless the repin needs one, and then ask the coordinating session first.

**Dagda 0.8.4 is not used** (on apt for amd64 only, by mistake): 0.8.2 until
0.8.5. **Dagda before 0.8.5 can collect live DATA** in a store 0.5.0 first wrote, where a
register space shares its author with another space (told by the coordinating
session, 2026-12-11). Louhi has no such store: nothing is deployed, and it has one
space and no provider. Objects in Dagda (images, volumes) are not built on
anything below 0.8.5.

**`LLMS.yaml` is on `develop`** since 2026-12-10 (`908f88e`, `COMPLETED.md`),
true of 0.3.0. The branches have the newer text, for the next release, and keep
it at the squash. It points to detail and does not hold it (the maintainer,
2026-12-10: the format has a maximum size, 1 MB). Before the next tag it is read
whole against the code again, `checked_against` is set to that release,
`project.version` is added (the format's 0.8.0; not pushed for that alone), and
Dannan and Dagda are linked once they have files. It has no `distribution`
section, because no Louhi package is published: add one in the commit that
follows the first. That is the next release and not 0.3.0, which still accepts
RSA (the coordinating session's advice); its debs are staged for the maintainer
to sign, with their sha256s sent to the coordinating session.

**GitHub CI.** The maintainer, 2026-12-10: "There absolutely should be Github
CI. But it should work properly" (relayed by the coordinating session, whose
order is `../lir-develop-cluster/build/github-ci-order.md`); and, asked here
about the failing workflow, "Find out why failing, fix if here, and tell
coordinator about the rest". So the squash replaces both workflows with ones
that pass; it does not remove them.

Written on this branch, **not yet run**:
- `ci.yml`: push to develop and main only; six of `tools/ci.sh`'s steps
  (check, release, events, clang, tidy, coverage) in a trixie container on the
  arm64 runner, the stack linked from its published packages. No macOS job, no
  x86-64, no sanitizers, no sibling fetched, so the 403s met fetching Dannan
  cannot recur. `codeql.yml`: main and weekly, the same way. CodeQL's support for
  arm64 Linux is a beta, and it cannot be tried before its first hosted run.
- `tools/ci-packages.sh` installs the packages, at the versions read from
  `CMakeLists.txt`. Both workflows run it, and so does the trial on a Pi.

- The actions are at the majors current on 2026-12-10: `actions/checkout` v7,
  `codecov/codecov-action` v7, `github/codeql-action` v4 (the coordinating
  session asked; Lugh's v4 checkout is warned about for Node 20). By their notes
  nothing in between touches how they are used here; only a hosted run proves
  it. Otherwise `ci.yml` has the shape of Lugh's, which passes: its gcc and
  clang jobs took 5 to 8 minutes, coverage 33.

Two causes of the old failures, both Louhi's:
- macOS, every run since 2026-11-22: the quota code is now under a Linux guard
  (`fc0a0c4`). Louhi is built on Linux only, so nothing proves the guard and no
  more is done on it.
- The events job, once (main, 2026-11-23): `LirPublisherTest` moved the stepped
  clock on as the client reconnected, which ran out the new attempt's timeout.
  Fixed and proved (`COMPLETED.md`).

The workflow's own commands are run in a
`debian:trixie` container on the claimed Pi (a board note first, the container
removed after). Then the squash, whose first hosted run is watched, and the
result sent to the coordinating session; done when develop and main both pass.
Until then no push to develop or main but that squash. The push of `LLMS.yaml`
(`908f88e`) was the one exception, by the maintainer's order; the old workflow
ran on it and failed in the macOS job alone (the quota header, above); its other
ten jobs passed.

**`feature/ioc-check`**, off `feature/dagda-store` in the worktree
`build/worktrees/ioc` with that branch merged in (both are pushed, so it is
merged and not rebased). **Built and passing**, clang and
clang-tidy too (`COMPLETED.md`, 2026-12-10). It
is squashed onto `develop` on its own, after `feature/dagda-store`. Until Dannan's
testing library has the check's mechanism (put to Dannan for 0.16.0; Lugh needs
the same, stack rule 3), Louhi keeps its own; at the repin after that it moves
onto Dannan's and keeps only its rules and exemptions.

**`feature/openapi-file`**, off `feature/ioc-check` (its test needs that branch's
`LOUHI_SOURCE_DIR`) in the worktree `build/worktrees/openapi`. **Built and
passing with g++** (`COMPLETED.md`, 2026-12-10); its check, clang and clang-tidy
steps pass too. It is squashed onto `develop`
after `feature/ioc-check`. **Each release copies `docs/openapi.json` anew**, since
it carries the version: raise the version, run the suite, and copy the file the
failing test names.

**Owed after the update:** the two-node run of the Dagda
store; the moves onto
Dannan's own pieces that now exist (below); P0 with Dannan 0.15.0.

## Next, in order

1. **Item 3 finished:** the Dagda store run on two louhi-nodes with
   custody, their own cluster, on two Pis with the coordinating session.
   Custody is made there by the steps in `docs/packaging.md`, which were
   written from Dannan's tool and have not been run. **Before the next tag**
   they are run exactly as written, from the built package on a clean machine;
   this run counts only if it does that.
2. **Onto Dannan's pieces that replace Louhi's own** (each its own step,
   tests first): `supervise::ProcessCommands` for `net/command.cpp`'s real
   runner (the fakes stay); `supervise::run_node_program` for
   `louhi_node.cpp`'s scaffolding (it has the default configuration path,
   a `before_start` hook for `--retire`, `node.seconds`, `on_status`);
   readiness and health (`status/readiness.h`); `agree::Registers` (0.13.0)
   for `admit::AgreementRegisters`, `take_revision`, `admit_tasks` and
   `release_task` staying Louhi's; `http::Server`, Router and Client for
   `api/http.cpp` and `api/client.cpp`.
3. **P0, with Dannan 0.15.0 and Dagda's v20 (Dagda 0.10.0):** the
   `crypto::openssl::StandardSuite` built once in the root and passed to
   `Node` and `run_node_program`; custody v2 (`dannan-custody upgrade`);
   `ClusterKey::master()` and `derive`; the root builds `SteadyTimeSource`
   and `SystemWallClock` and hands them in (`steady_time_source()`,
   `system_wall_clock()` and their defaults are gone, Dannan `b4f9240`; a
   clock left null in an options struct throws); a cleanly stopped peer
   reads whole, not minority (`237b3f2`). The API's HTTPS listener names its
   key exchange groups (`TlsTuning::groups`; unset today, so OpenSSL's
   defaults), with a test of the group a handshake agrees. The storage key: Dagda's migration re-seals
   everything Louhi holds, and Louhi re-encrypts nothing (Dagda,
   2026-12-07): offline at the cut, `dagda-migrate --to-v20` on
   `<cluster.state>/dagda` with `--storage-label-from louhi/storage/v1
   --storage-label-to louhi/storage/2`; then the root derives the key from
   the v2 master under "louhi/storage/2" (HKDF-SHA384, 32 bytes) and loads
   the v1 key no more. `Head.hash` widens to 48 bytes (contract 9).
4. **Networking** (item 4 before): a task's network namespace on one node,
   the `nft` driver behind `net::Firewall`. On a Pi it creates namespaces
   and loads nftables rules: the maintainer's go-ahead first, a board note,
   everything removed after. Service discovery depends on no other
   project's DNS (the maintainer, 2026-11-23).
5. **Placement, services, address allocation** on `agree::Registers` with
   Dagda's durable `AcceptorStore` (`dagda::agree::DurableStore`, Dagda
   0.11.0). Nothing that places across nodes, allocates addresses or keeps
   a service's count is built before it.
   A node that lost its state is recovered with `Agreement::recover()` from
   Dannan 0.15.0 only: in 0.14.x it can miss a register or let a forgotten
   promise be counted. It waits 11 s before it reads, so its deadline is
   longer than that (Dannan, `975ce49`, 2026-12-10). Louhi does not call it yet.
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
   coordinating session: "Every API needs to do CORS"). First, Louhi's own scope on
   every route: `GET /v1/projects`, `/v1/status` and `/v1/openapi.json` take any
   signed-in token today, and one with no `louhi:` scope is to be refused (403),
   since a token's audience alone does not say it was meant for Louhi. Being written
   on `feature/scope-every-route` (worktree `build/worktrees/scope`, off
   `feature/openapi-file`), and it goes onto `develop` after the three squashes: `Scope::any`
   comes to mean any scope of Louhi's (admin, or one in any project), checked where
   every route's scope is. Release gate on node-c: 4 tests red without it, then 451 passed,
   1 skipped; check passes (in a git tree); clang and tidy are left. With it `docs/openapi.json`, the README's
   table, the design's and the dashboard's. Then CORS from Dannan's HTTP core (0.16.0), never written here: the
   origins configured, none by default.
10. **The dashboard** (`2026-11-20-dashboard.md`), from the start a Tir Admin plugin
   that also runs standalone, on `tir-admin-ui` and Dannan's HTTP core. After 9.
11. **The IoC check onto Dannan's mechanism**, at the repin that has it
   (0.16.0 is asked for), with the one IoC finding left (below).
12. **`tools/ci.sh check` and `tidy` fail when they find no source.** They list the
   sources with `git ls-files`, and in a copy with no `.git` the list was empty and
   `check` passed (found 2026-12-11). `build/pi.sh` made such copies; it makes them git
   trees now. `check` was run again in all four branches' own worktrees the same day and
   passes; the tidy runs on record name 81 and 83 files, so they were real. On
   `feature/ci-no-empty-check`, after the scope fix.

## Waiting on others

| Owner | What | Release | Confirmed |
|---|---|---|---|
| Dagda | the collector's fix (Resume here) | 0.8.5 | in work |
| Dagda | staged hold for objects named by a register | Dagda's Next 2 | planned, shape to come |
| Dagda | durable `AcceptorStore` | 0.11.0 | planned, no date |
| Dagda | the form of a lease's epoch: its lease fix will probably make epochs large numbers that jump, and `test/api_test.cpp:295` expects a first epoch of 1. Nothing changes here until Dagda says the form is settled | not settled | no (the coordinating session, 2026-12-10) |
| Dannan | Suite, custody v2, ClusterKey v2 (P0) | 0.15.0 | in progress |
| Lir | broker with retained messages and wills | 0.3.0 | no |
| Dannan | CORS in the HTTP core | 0.16.0 | planned (the coordinating session, 2026-12-11) |
| Lugh | B3 principal events | none | no |

## Audits (2026-12-07, read only)

**Cryptography.** Louhi implements no algorithm; everything is Dannan's.
- Domain id: `identity::sha256("louhi/domain/v1")`, `store/dagda_space.cpp:53`.
- Storage key: `identity::hkdf_sha256_secret(cluster.master, "louhi/storage/v1")`, `store/dagda_space.cpp:62`.
- API server TLS: `listen::Certificates`, operator's certificate, `api/http.cpp:256`; from Dannan 0.12.3 an RSA chain is refused at load.
- API client TLS: Dannan's connector with `ClientTls`, `api/client.cpp:154`; RSA refused from 0.12.3.
- Lir client TLS settings passed through, `events/lir.cpp:17`.
- Token verification: `lugh_client` (Lugh 0.6.0 still calls Dannan's `verify_rs256`; gone from 0.7.0 and Dannan 0.13.0).
- Cluster transport, custody, ledgers: Dannan and Dagda.
- Image digests: `sha256:` strings parsed and compared, never computed (OCI content addresses).
- Tests: an ES256 key and a certificate signed with SHA-256 through raw OpenSSL, `test/api_http_test.cpp:155-180`.
- On 0.3.0 as released (Dannan 0.11.1, Lugh 0.6.0) an RSA certificate or RS256 token is still accepted; the repin ends that.

**IoC.**
- The audit's other findings are closed on `feature/ioc-check` (`COMPLETED.md`,
  2026-12-10), and `test/ioc_check_test.cpp` keeps them closed.
- Left: `DagdaSpace::open` (`store/dagda_space.cpp`), a static named constructor.
- `tools/louhi_node.cpp` and `tools/louhi_ctl.cpp` call `steady_time_source()` and `system_wall_clock()`: allowed in the root, but the default goes in Dannan 0.15.0.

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
- A caller describes a task, never a machine. No single-node special case.
- Declared state in Dagda; nodes converge towards it; nothing is
  remembered that cannot be re-derived. Desired and observed state are
  separate records with separate writers.
- No guarantee the stack does not give: no exactly-once, no uniqueness
  without a claim, no lock.

## Decisions

All the maintainer's, 2026-11-15 unless dated; superseded ones folded in.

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
  last-writer-wins on the hybrid clock; a lone node is whole once loaded;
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
    unrelated to it pauses; Louhi's update is Dannan 0.14.1 and Dagda
    0.8.2, then Dannan 0.15.0 and Dagda's post-quantum releases as each
    lands, each when the coordinating session says (2026-12-07).
- Deferred: workload identity; what persistent volumes are made of.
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
