# Louhi - The Distributed Compute Layer

Louhi is container compute for a cluster of machines you own, in the style of ECS and
Fargate. Describe a task (its containers, images, CPU and memory) and how many should run,
never which machine, and Louhi places it, runs it in a hardened container, restarts it by
its policy, and reports what it sees. Each node runs `louhi-node`; people and scripts use
the HTTP API or `louhi-ctl`.

It runs on the rest of the Tir stack: [Dannan](https://github.com/tomdionysus/dannan) is its
network (membership, node identity, agreement), [Dagda](https://github.com/tomdionysus/dagda)
keeps its records, [Lugh](https://github.com/tomdionysus/lugh) signs callers in, and
[Lir](https://github.com/tomdionysus/lir) carries its events.

[![Release](https://img.shields.io/github/v/tag/tomdionysus/louhi?sort=semver&label=release)](https://github.com/tomdionysus/louhi/tags)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://en.cppreference.com/w/cpp/20)
[![Platform: Linux](https://img.shields.io/badge/platform-Linux-lightgrey.svg)](#)
[![Last commit](https://img.shields.io/github/last-commit/tomdionysus/louhi/develop.svg)](https://github.com/tomdionysus/louhi/commits/develop)

## Installing

### From the Debian package

On Debian 13 (arm64), with Dannan's and Dagda's packages where apt can find them, as the
stack's apt repository has them:

```
sudo apt install ./louhi_0.3.0_arm64.deb
```

The package installs `louhi-node` and `louhi-ctl` in `/usr/bin`, the node's example
configuration as `/etc/louhi/config.yaml`, an empty `/etc/louhi/secrets.yaml` readable by
the node alone, and `louhi.service`, which runs the node as the `louhi` system user with
its state in `/var/lib/louhi`. The `louhi` user is in the `docker` group, since the node
drives Docker through its socket. The service is installed disabled. To start a node:

```
sudo sh -c 'umask 077; head -c 64 /dev/urandom > /etc/louhi/cluster.key'   # once; copy it to every node
sudo chown louhi:louhi /etc/louhi/cluster.key
sudoedit /etc/louhi/config.yaml        # see "Running louhi-node" below
sudo systemctl enable --now louhi
```

The package publishes no events: Louhi is built without Lir by default (see "Events on
Lir").
[docs/packaging.md](docs/packaging.md) says what it installs where, its dependencies, and
how to build it.

### From source

On Debian 13, the nodes' platform, with the stack's apt repository configured:

```
sudo apt-get install g++ cmake ninja-build dannan-boost1.92-dev libdannan-dev \
  libdagda-dev lugh-dev libssl-dev libyaml-cpp-dev libgtest-dev
```

That is a C++20 compiler, CMake 3.24 or later, the stack's Boost 1.92.0, OpenSSL 3.5,
yaml-cpp, and the rest of the stack: Dannan 0.16.0 and Dagda 0.9.0 (or a later
patch of 0.16 and of 0.9) and Lugh's client 0.8.0. GoogleTest is only for the tests, and `liblir-dev` 0.2.1
only for the events. All are found by `find_package`; nothing is fetched. Packages unpacked
under a directory rather than installed are found by naming its `usr` in
`CMAKE_PREFIX_PATH`.

```
git clone https://github.com/tomdionysus/louhi.git
cd louhi
tools/ci.sh release
# build-ci/release/louhi-node, build-ci/release/louhi-ctl, and the tests run
```

`LOUHI_CI_JOBS` sets the parallelism and `LOUHI_CI_OUT` the output directory. With plain
CMake:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/louhi-node --version
```

| Option | Default | Meaning |
|---|---|---|
| `LOUHI_BUILD_LUGH` | `ON` | The Lugh plugin, the API's sign-in and `louhi-ctl`; off, the node serves no API |
| `LOUHI_BUILD_LIR` | `OFF` | The events publisher on Lir's client (see "Events on Lir") |
| `LOUHI_BUILD_DAGDA` | `ON` | The store on Dagda; off, records are kept in memory only |
| `LOUHI_BUILD_TESTING` | `OFF` | Build `louhi_tests` |
| `LOUHI_BUILD_FUZZING` | `OFF` | Build the libFuzzer targets (clang) |
| `LOUHI_WARNINGS_AS_ERRORS` | `OFF` | Treat compiler warnings as errors |
| `LOUHI_DANNAN_VERSION`, `LOUHI_DAGDA_VERSION`, `LOUHI_LUGH_VERSION`, `LOUHI_LIR_VERSION` | as above | The version of each to build against |
| `LOUHI_INSTRUMENTED_DEPENDENCIES` | `OFF` | Build the stack's libraries from source, for sanitizer and fuzz builds; `tools/ci.sh asan`, `tsan` and `fuzz` set it |
| `LOUHI_DANNAN_REPOSITORY` and the same for `DAGDA`, `LUGH`, `LIR` | `../dannan` and so on | Where an instrumented build takes each from |

Nodes are Linux only. `cmake --install build` installs the binaries, the manual pages, the example configuration (never over an existing one) and the
systemd unit under the prefix, `/usr/local` by default. It creates no user, so the package
is the simpler way onto a node.

## Preparing a node

A Linux machine with Docker. Louhi checks three things at start and reports each one that
is missing in the node's status; a node missing any of them launches no task:

- **User namespaces**, so root in a container is not root on the node:
  `"userns-remap": "default"` in `/etc/docker/daemon.json`, then restart Docker.
- **The memory controller**, so memory limits are enforced. On a Raspberry Pi,
  `cgroup_enable=memory` in `/boot/firmware/cmdline.txt` and a reboot.
- **Storage bounds**, so a task cannot fill the node's disk: Docker's data
  (`/var/lib/docker`) on xfs mounted with `pquota`, with the overlay2 storage driver.

Where one cannot be had, the operator may let the node launch tasks anyway, and the node
says so in its status: `--allow-without-user-namespaces`,
`--allow-unenforced-memory`, `--allow-unbounded-storage`.

Every node also needs a time daemon synchronising to the same sources as the others (chrony,
say), running before the node first starts, and its wait service enabled
(`chrony-wait.service`) so that `time-sync.target`, which the packaged service starts
after, waits for it. Louhi does not check this. A node whose clock is set ahead writes
records stamped ahead, and Dagda then refuses that store's writes until real time catches
up. Dagda reports that refusal as a commit that did not finish, so the API answers such a
write 503 `not_confirmed`, as it does any write it cannot confirm.

## Running louhi-node

`louhi-node` is one node: a Dannan node that advertises `louhi` and runs the tasks placed
on it. It needs the cluster key (a file holding a long shared secret, the same on every
node) and a state directory of its own.

Every setting is a flag, a key in `config.yaml`, and a `LOUHI_*` variable (the key in
capitals, dots as underscores: `api.http` is `--api-http` and `LOUHI_API_HTTP`). The layers
are read in order, each overriding the one before: the file (`--config PATH`,
`$LOUHI_CONFIG`, or `/etc/louhi/config.yaml` when it exists; `/usr/local/etc/louhi` for a
source install), `secrets.yaml` beside it, the environment, then the flags. A key no
setting reads is warned about.

A first node, serving the API over plain HTTP (the package's example configuration):

```yaml
# /etc/louhi/config.yaml
cluster:
  key: /etc/louhi/cluster.key
  state: /var/lib/louhi
  listen:
    advertise: 10.0.0.10      # the address other nodes reach this one at
    port: 7437                # Dannan's port
registries:
  allow: [docker.io]          # where images may come from; none listed allows none
api:
  http: 0.0.0.0:7480
lugh:
  issuer: [https://lugh.example]
```

```yaml
# /etc/louhi/secrets.yaml, readable by the node's user alone
registries:
  credentials:
    - ghcr.io=someone:a-personal-access-token   # DOMAIN=USER:PASSWORD, or DOMAIN=:IDENTITY_TOKEN
```

```
louhi-node                             # or: sudo systemctl start louhi
#   {"event":"listening","id":"...","port":7437}
#   {"event":"api","http":7480,"https":0}
#   {"event":"node.status","id":"...","health":"ready","peers":2,"ready":true,"tasks":0,"passes":1,"conditions":0}
```

It reports what it does as one JSON object per line on stdout, with a `node.status` line
every `--node-status-ms` when that is given (none otherwise), and logs through
`--log-level` and `--log-format text|json`. Its status record, which the API and placement
read, is kept up to date every 10 seconds whatever is printed. The same facts are two checks in
the node's `health`, which its peers also see: `louhi.runtime`, `not_ready` when no task can
be launched here and `degraded` when tasks run without a limit the runtime should enforce,
and `louhi.store`, `degraded` while the store may lack records that the cluster holds: until
a node has caught up with its peers, and always with `--store-memory`. A node that cannot catch
up logs the ids of the members it has not heard, each time its question of up to 30 seconds ends.
A check not renewed for 30 seconds reads as `not_ready`. It runs until SIGTERM or
SIGINT (or for `--node-seconds`), then lets the pass in hand finish for up to
`--node-drain-ms`; a second signal stops it at once. Stopping it leaves the tasks running;
started again, it adopts them.

The settings, by key and flag (`louhi-node --help` lists every one):

| Key | Flag | Meaning |
|---|---|---|
| `cluster.key` | `--cluster-key` | The cluster key file (required) |
| `cluster.state` | `--cluster-state` | The state directory (required) |
| `cluster.bootstrap` | `--cluster-bootstrap` | `HOST:PORT` of a node to join by; a list |
| `cluster.listen.address`, `.port`, `.advertise` | `--cluster-listen-address`, `-port`, `-advertise` | Dannan's listener and the host others reach |
| `cluster.name`, `cluster.domain` | `--cluster-name`, `--cluster-domain` | A name, and a failure domain |
| `cluster.heartbeat_ms` and the rest of `cluster.*` | `--cluster-...` | Dannan's node settings, shared by every node binary in the stack: Dannan's `docs/config.md` lists them all |
| `node.status_ms`, `node.seconds` | `--node-status-ms`, `--node-seconds` | Milliseconds between `node.status` lines (0, none), seconds to run (0, until stopped) |
| `node.drain_ms`, `node.io_threads` | `--node-drain-ms`, `--node-io-threads` | How long a stop waits for the work in hand (30000), Dannan's io threads (the cores, at least 2) |
| `log.level`, `log.format` | `--log-level`, `--log-format` | Logging |
| `runtime.docker_socket` | `--docker-socket` | Docker's socket (default `/var/run/docker.sock`) |
| `runtime.allow_*` | `--allow-*` | The three overrides above |
| `runtime.retain_finished_hours` | `--retain-finished-hours` | Hours a finished task's containers and volumes are kept after it stopped (24) |
| `runtime.offer_cpu_millis`, `runtime.offer_memory_mib` | `--offer-cpu-millis`, `--offer-memory-mib` | On a shared machine, the CPU (thousandths of a core) and memory (MiB) this node offers tasks; capacity admission counts against the smaller of these and the machine |
| `runtime.host_directories` | `--host-directory` | `NAME=PATH`: a host directory tasks may mount read-only by `NAME`; a list |
| `runtime.output_directory` | `--output-directory` | Where each output volume is made, a directory of its own (xfs with project quotas to bound them) |
| `registries.allow` | `--registry` | A registry images may come from, by domain (`docker.io` for Docker Hub) |
| `registries.credentials` | `--registry-credential` | `DOMAIN=USER:PASSWORD` or `DOMAIN=:IDENTITY_TOKEN`; keep in `secrets.yaml` |
| `api.http`, `api.https` | `--api-http`, `--api-https` | `HOST:PORT` for the API over HTTP and over HTTPS |
| `api.tls_chain`, `api.tls_key` | `--api-tls-chain`, `--api-tls-key` | The HTTPS certificate chain (PEM, leaf first) and key |
| `lugh.issuer` | `--lugh-issuer` | A trusted Lugh, as its tokens name it; a list |
| `lugh.ca` | `--lugh-ca` | The roots the issuers' HTTPS chains to; the system's when absent |
| `admin.cors_origins` | `--admin-cors-origin` | An origin whose pages may call `/api/v1`, as a browser names it (`https://admin.example`); a list, none by default |
| `admin.users` | none | Who signs on to `/api/v1` with a password, below; keep in `secrets.yaml` |
| `dashboard.enabled` | `--dashboard` | Serve the dashboard on the API's listeners: its page at `/`, and the console plugin's manifest and module (off) |
| `dashboard.root` | `--dashboard-root` | The built dashboard's directory (default `<prefix>/share/louhi/dashboard`): `tir-admin.json` and `assets/`. A node asked to serve one it cannot read does not start |
| `dashboard.spa` | `--dashboard-spa` | Answer the page's own addresses with the page, so that one can be opened directly (on) |
| `lir.enabled` | `--lir` | Publish events to Lir (a build with `LOUHI_BUILD_LIR` only) |
| `lir.tls`, `lir.tls_trust` | `--lir-tls`, `--lir-tls-trust` | Reach Lir over TLS, and the roots its certificate chains to |
| `lir.client_id` | `--lir-client-id` | This node's Lugh client, for its token to Lir |
| `lir.client_key`, `lir.client_kid` | `--lir-client-key`, `--lir-client-kid` | Its signing key (PKCS#8 DER, `private_key_jwt`) and the key's kid |
| `lir.client_secret` | `--lir-client-secret` | Or its secret (`client_secret_basic`); keep in `secrets.yaml` |
| `store.memory` | `--store-memory` | Keep the records in memory (tests and trials) instead of Dagda |

**Renamed since 0.3.0.** `timing.status_ms` is `node.status_ms`, and prints nothing unless
it is given; `timing.seconds` is `node.seconds`; the flags follow (`--status-ms` is
`--node-status-ms`, `--seconds` is `--node-seconds`). The `status` line on stdout is
`node.status`, and `--version` also names Dannan's version.

**Renamed in 0.3.0.** The node's own settings are Dannan's shared ones now. A
configuration from 0.2 renames `node.state` to `cluster.state`, `node.name` and
`node.domain` to `cluster.name` and `cluster.domain`, `node.listen` and `node.port` to
`cluster.listen.address` and `cluster.listen.port`, `node.advertise` to
`cluster.listen.advertise`, and `timing.heartbeat_ms` to `cluster.heartbeat_ms`; the flags
follow (`--key` is `--cluster-key`, `--state` is `--cluster-state`). An old key in a file
is warned about and ignored; an old flag is refused.

### Where the records live

By default the records (projects, quotas, task definitions, tasks and their statuses) are kept
in Dagda's register map, in a domain of Louhi's own: every node of the cluster holds them, and
they outlast a restart. louhi-node runs a Dagda node for this, its state under
`<cluster.state>/dagda`. Dagda seals its ledgers under a key from Dannan's key custody, so a
node needs `cluster.custody.*` set (Dannan's `docs/config.md`: a passphrase in a variable, or a
systemd credential), and refuses to start without it, saying so. The node opens custody and
never makes it: `dannan-custody init`, from `dannan-tools`, makes it once for each node
([docs/packaging.md](docs/packaging.md) has the steps). `--store-memory` keeps the
records in memory instead, held only since the node started and shared with no other node: for
tests and trials.

### Joining a cluster

Every node shares the cluster key. A new node joins by naming one or more running nodes:

```yaml
cluster:
  key: /etc/louhi/cluster.key
  bootstrap: [10.0.0.10:7437]
```

Any node may serve the API; give each its own listeners and the same issuers. A task
runs on the node whose API took it (see Status).

### The API's listeners and Lugh issuers

The API is served when a listener is given and someone may sign in: at least one Lugh issuer, or
at least one user in `admin.users`. There is no anonymous sign-in, so a listener with neither is
refused. For HTTPS, set
`api.https` with `api.tls_chain` and `api.tls_key`; HTTP and HTTPS may both be served. The
chain must be ECDSA or Ed25519 throughout: one with an RSA certificate in it is refused. Keys
are agreed by the post-quantum hybrid X25519MLKEM768 with every caller that has it, and by
X25519 or P-256 with one that has not.

Classical TLS is accepted, and each use is warned of in the log: a caller without the hybrid,
the listener's own ECDSA or Ed25519 certificate, and the same two of an issuer the node calls.
Each can be refused:

```yaml
tls:
  relaxations:
    api:
      groups: {refuse: true}        # a caller without the hybrid
      certificate: {refuse: true}   # a classical certificate on the listener, which then does not start
    outbound:
      groups: {refuse: true}        # an issuer without the hybrid
      peer: {refuse: true}          # an issuer's classical certificate
```

A token is accepted from any issuer listed in `lugh.issuer`, when `louhi` is among its
audiences.

A configured user signs on to `/api/v1`, and to the dashboard's page, with a password and no
Lugh. `dannan-admin user NAME --scope louhi:admin`, from `dannan-tools`, asks for the password
and prints the entry to put in `secrets.yaml`, which holds the password's Argon2id form and is a
secret:

```yaml
admin:
  users:
    - {username: ada, argon2id: "$argon2id$...", scopes: [louhi:admin]}
```

`POST /session` answers a user name and password with a token, sent as any other is; `DELETE
/session` ends it. A session lasts 12 hours, or 30 minutes unused, and is held in the memory of
the node that gave it: another node, or that one restarted, asks for the password again. `/v1`
takes an issuer's tokens only, so with no issuer it answers 401 to everything. A password sent to
`api.http` is sent in clear, which the node warns of: use `api.https`.

### Events on Lir

Not yet in a release. The publisher is written and tested, and
[Lir](https://github.com/tomdionysus/lir) ships its client, but Lir's broker does
not yet take the retained messages and wills Louhi's events depend on; they come to a
Louhi release after it does.
Until then they build only on request (`-DLOUHI_BUILD_LIR=ON`, or `tools/ci.sh events`),
against `liblir-dev` 0.2.1. In such a build, with `lir.enabled` the
node publishes to the Lir nodes it finds in its Dannan cluster.
It signs in with a token of its own from the Lugh issuers, trying each in turn, as a Lugh
service principal: `lir.client_id` with either `lir.client_key` and `lir.client_kid`, or
`lir.client_secret`. Without a client it connects with no password, for a Lir that allows
anonymous clients.

| Topic | What |
|---|---|
| `louhi/projects/<project>/tasks/<task>/nodes/<node>` | A task's status as that node observes it, retained |
| `louhi/projects/<project>/events` | `task.run`, `task.started`, `task.stopped`, `task.parked`, `task.stop_requested` |
| `louhi/nodes/<node>` | The node's status, retained, cleared when it stops |

A Lugh scope `lir:sub:louhi/projects/<project>/#` is one project's events. They are
notifications; the API's records are the truth.

### How many nodes

A node is ready once it holds the records as a majority of the cluster's members agree them.
A node on its own, as the only member, is ready at once. In a cluster of two, one node down
leaves the other not ready until it returns: it runs the tasks it knows, but reports itself
not ready, removes no container it does not recognise, and confirms no write. Run three
nodes, so that one can be down and the others stay ready.

A write is answered as done only once a majority of the cluster's members hold it, so it
outlives the node that took it. The majority is of all the members, those down or cut off
included. A node that reaches too few of them keeps the write, answers 503 `not_confirmed`,
and passes it on when they are back; what it kept is in force on that node meanwhile. It needs
no second write: read before writing again.

Every member counts, whether or not it runs louhi-node: in a cluster shared with other
systems, the nodes running louhi-node with its records in Dagda must be more than half of the
members, or no write is ever confirmed.

The records are first written once every member running Dagda has said that it reads their
form, and none is yet to be heard from. Until then louhi-node starts and warns with the ids of
those that have not, and a write answers 503 `not_written` with the same ids: upgrade and start
each, or retire it, and write again.

### Retiring a node

Dannan never drops a member for being absent, so a node that has left for good counts
against the majority until it is retired. On each remaining node in turn, with that node
stopped (the command opens its state and is refused while it runs):

```
louhi-node --cluster-key cluster.key --cluster-state /var/lib/louhi --retire <node id>
#   {"event":"retire","id":"...","retired":true}
```

`retired` is false when the node was not a member. A retired node that is still running
becomes a member again when it is next seen.

## Using louhi-ctl

`louhi-ctl` is the API from a terminal. Sign in once, by Lugh's device flow:

```
louhi-ctl login --issuer https://lugh.example --client-id louhi-ctl \
  --endpoint http://10.0.0.10:7480 --endpoint http://10.0.0.11:7480 --scope louhi:admin
# To sign in, visit https://lugh.example/... and enter the code ...
```

The client (`louhi-ctl` here) is an application the operator registers in Lugh, with the
device code and refresh token grants, and with `offline_access` among its scopes beside
Louhi's own: login always asks for it, since Lugh gives a refresh token only for it, and is
refused where the client does not list it.

Login writes the issuer, client id, endpoints and scopes (and `--ca`, when given, and any
TLS refusal in force) to
`~/.config/louhi/config.yaml`, replacing it, and the tokens to
`~/.config/louhi/credentials.yaml`, readable only by you. The access token is refreshed
when less than a minute of it is left. `louhi-ctl logout` removes the tokens.

A program, rather than a person, signs in as a Lugh service principal: a client with a
secret, granted scopes such as `louhi:web:run` and `louhi:web:read`. Put the secret in a
file only you can read (`chmod 600`) and log in with it; there is no device flow:

```
louhi-ctl login --issuer https://lugh.example --client-id web-builds \
  --client-secret-file ~/.config/louhi/web-builds.secret \
  --endpoint http://10.0.0.10:7480 --scope 'louhi:web:run louhi:web:read'
```

The configuration keeps the secret file's path, never the secret, and a new token is asked
for with it whenever the one held has less than a minute left.

The configuration's keys are `issuer`, `client_id`, `client_secret_file`, `endpoints` and `scopes` (lists), `ca`
(the roots an https endpoint and the issuer chain to) and `credentials` (the credentials
file). It is read from `--config PATH`, `$LOUHI_CONFIG`, or `~/.config/louhi/config.yaml`;
then `$LOUHI_ENDPOINT` (a list, separated by commas or spaces) and `$LOUHI_CREDENTIALS`;
then the flags `--endpoint`, `--ca` and `--credentials`, which any command takes.

An issuer or endpoint without the post-quantum hybrid, or with a classical (ECDSA or
Ed25519) certificate, is accepted, and each is warned of on stderr whenever it is used. To
refuse one, set it in the configuration:

```yaml
tls:
  relaxations:
    outbound:
      groups: {refuse: true}   # key exchange without the hybrid
      peer: {refuse: true}     # a classical certificate
```

Credentials kept by an older `louhi-ctl` in `~/.config/louhi/credentials.json` are moved to
the YAML files at the first call.

Each command prints the answer's JSON and exits 0 for a 2xx answer, 1 for any other answer
or failure, 2 for a usage error.

| Command | Example |
|---|---|
| `list-projects` | `louhi-ctl list-projects` |
| `put-project` | `louhi-ctl put-project web --description 'The public site'` |
| `describe-project` | `louhi-ctl describe-project web` |
| `put-quota` | `louhi-ctl put-quota web quota.json` (`-` reads stdin) |
| `describe-quota` | `louhi-ctl describe-quota web` |
| `register-task-definition` | `louhi-ctl register-task-definition web frontend.json` |
| `list-task-definition-families` | `louhi-ctl list-task-definition-families web` |
| `list-task-definitions` | `louhi-ctl list-task-definitions web frontend` |
| `describe-task-definition` | `louhi-ctl describe-task-definition web frontend 3` |
| `run-task` | `louhi-ctl run-task web frontend --revision 3 --count 2 --client-token deploy-17` |
| `list-tasks` | `louhi-ctl list-tasks web --limit 50 --next <task id>` |
| `describe-task` | `louhi-ctl describe-task web <task id>` |
| `stop-task` | `louhi-ctl stop-task web <task id> --reason 'done with it'` |
| `logs` | `louhi-ctl logs web <task id> --container app --tail 200 --after <a reply's next>` |
| `list-nodes` | `louhi-ctl list-nodes` |

A quota, and a task definition:

```
echo '{"max_tasks":10,"max_cpu_millis":4000,"max_memory_mib":4096}' | louhi-ctl put-quota web -
```

```json
{
  "family": "frontend",
  "cpu_millis": 500,
  "memory_mib": 256,
  "containers": [
    {"name": "app", "image": "alpine:3.20", "command": ["sleep", "3600"],
     "environment": [{"name": "MODE", "value": "production"}]}
  ]
}
```

**Host directories and output.** A task sees no host path of its own choosing. The node's
operator lists host directories by name (`--host-directory work=/srv/louhi/work`) and an
output area (`--output-directory /srv/louhi/output`); a definition mounts them as volumes:

```json
"volumes": [
  {"name": "src", "kind": "host", "host_directory": "work", "host_path": "web/src"},
  {"name": "out", "kind": "output", "size_mib": 512}
]
```

A `host` volume is a path inside a listed directory, resolved on the node and refused if it
leads out (through `..` or a link); it is always mounted read-only. An `output` volume is a
directory made for the task in the output area, named as the volume is on the node
(`louhi-<task>-<volume>`), owned by the container's root, bounded by an xfs project quota
to its `size_mib`, and mounted `nosuid,nodev`. It is kept with the task's containers and
removed with them. Whatever reads it reads a workload's files: follow no link in it and run
nothing from it. Making, bounding and removing these directories takes four capabilities,
which the packaged service has as the `louhi` user: `CAP_CHOWN`, `CAP_FOWNER`,
`CAP_DAC_OVERRIDE` and `CAP_SYS_ADMIN` (the quota). A node run another way needs them too,
or root.

**Endpoint failover.** Any node serves the API, so each call goes to the endpoints in
turn until one answers: past one that cannot be connected to, and for a read past one that
gives no answer as well. A write that may have reached a node is never sent to another;
`louhi-ctl` says it may have happened. Any HTTP answer, an error included, is the answer.
The nodes share their records, so any of them answers for the cluster; a node run with
`--store-memory` answers only from what was declared to it.

## The API in brief

JSON over HTTP/1.1. Every request carries `Authorization: Bearer <Lugh access token>`, with
`louhi` among the token's audiences. A token's scopes are `louhi:admin` (everything) and
`louhi:<project>:<action>`, the action `read`, `register`, `run`, or `*` for all three. A
token with none of them is refused on every route (403).

| Method and path | Operation | Scope |
|---|---|---|
| `GET /v1/status` | GetStatus | any `louhi:` scope; the detail for `louhi:admin` |
| `GET /v1/openapi.json` | GetOpenApi | any `louhi:` scope |
| `GET /v1/nodes` | ListNodes | `louhi:admin` |
| `GET /v1/projects` | ListProjects | any `louhi:` scope; the projects the token holds a scope in, all for admin |
| `PUT /v1/projects/{project}` | PutProject | `louhi:admin` |
| `GET /v1/projects/{project}` | GetProject | `louhi:{project}:read` |
| `PUT /v1/projects/{project}/quota` | PutQuota | `louhi:admin` |
| `GET /v1/projects/{project}/quota` | GetQuota | `louhi:{project}:read` |
| `POST /v1/projects/{project}/task-definitions` | RegisterTaskDefinition | `louhi:{project}:register` |
| `GET /v1/projects/{project}/task-definitions` | ListTaskDefinitionFamilies | `louhi:{project}:read` |
| `GET /v1/projects/{project}/task-definitions/{family}` | ListTaskDefinitions | `louhi:{project}:read` |
| `GET /v1/projects/{project}/task-definitions/{family}/{revision}` | DescribeTaskDefinition | `louhi:{project}:read` |
| `POST /v1/projects/{project}/tasks` | RunTask | `louhi:{project}:run` |
| `GET /v1/projects/{project}/tasks` | ListTasks | `louhi:{project}:read` |
| `GET /v1/projects/{project}/tasks/{task}` | DescribeTasks | `louhi:{project}:read` |
| `POST /v1/projects/{project}/tasks/{task}/stop` | StopTask | `louhi:{project}:run` |
| `GET /v1/projects/{project}/tasks/{task}/logs` | GetTaskLogs | `louhi:{project}:read` |

The API is also served under `/api/v1`, in the form Tir Admin reads, and `/v1` stays for a
release beside it.

| Method and path | Does | Scope |
|---|---|---|
| `GET /api/v1/projects` | the projects the token holds a scope in, all for admin | any `louhi:{project}:` scope |
| `POST /api/v1/projects` | makes a project; 409 `duplicate` where the name is taken | `louhi:admin` |
| `GET /api/v1/projects/{project}` | the project | `louhi:{project}:read` |
| `PUT /api/v1/projects/{project}` | changes it; makes none | `louhi:admin` |
| `GET /api/v1/projects/{project}/quota` | what it may use at once: zeros where none is set | `louhi:{project}:read` |
| `PUT /api/v1/projects/{project}/quota` | sets that | `louhi:admin` |
| `GET /api/v1/unsettled` | the records changed in two places at once and not settled yet | `louhi:admin` |
| `GET /api/v1/projects/{project}/task-definitions` | every revision of every family, one list | `louhi:{project}:read` |
| `POST /api/v1/projects/{project}/task-definitions` | registers a family's next revision | `louhi:{project}:register` |
| `GET /api/v1/projects/{project}/task-definitions/{family}/{revision}` | one revision | `louhi:{project}:read` |
| `GET /api/v1/projects/{project}/tasks` | the project's tasks | `louhi:{project}:read` |
| `POST /api/v1/projects/{project}/tasks` | runs tasks | `louhi:{project}:run` |
| `GET /api/v1/projects/{project}/tasks/{task}` | the task, and its status as each node reported it | `louhi:{project}:read` |
| `POST /api/v1/projects/{project}/tasks/{task}/stop` | stops it | `louhi:{project}:run` |
| `GET /api/v1/projects/{project}/tasks/{task}/logs` | what one of its containers wrote | `louhi:{project}:read` |
| `GET /api/v1/projects/{project}/tasks/{task}/events` | its run, the stop asked for it, and each node's last start and end of it, with times; no fuller history is kept | `louhi:{project}:read` |
| `GET /api/v1/nodes` | the cluster's nodes, as each last reported itself | `louhi:read` |
| `GET /api/v1/nodes/{node}` | one node, and as `placed` the tasks on it that it has not reported stopped, in the projects the caller may read | `louhi:read` |
| `GET /health` | that the node answers | none |
| `GET /ready` | whether it takes work: 503 while it does not, naming the checks and not their reasons | none |
| `GET /.well-known/tir-admin.json` | the console plugin's manifest; 404 with no dashboard | none |
| `GET /assets/{file}` | the plugin's module and the page's files | none |
| `GET /` | the dashboard's page; 404 with no dashboard | none |
| `POST /session`, `DELETE /session` | signs a configured user on and out; 404 with no `admin.users` | none |
| `GET /api/v1/whoami` | who the token is, and its scopes | `louhi:read` |
| `GET /api/v1/cluster` | the agreed roster: each node's address, state and version | `louhi:read` |
| `GET /api/v1/node` | this node, and its checks with their reasons | `louhi:read` |
| `GET /api/v1/dannan/...` | Dannan's own: `members`, `peers`, the partition and the clock | `louhi:read` |

There, a list is `{"items": [...], "next": cursor or null}`, taking `limit`, `cursor`, `sort`,
`q` and `filter[field]`. A `PUT` carries the `ETag` it was read with in `If-Match`: without
one it is 428, and 412 where the record has changed since. Errors are
`{"error": {"code": ..., "message": ...}}`.

A project or quota changed on two nodes at once keeps both versions until somebody settles
it. Until then it is shown with a `conflict` member: `versions`, each with its `value`, null
where that version removed the record, or `unreadable` where it cannot be read, and a
`token` naming exactly those versions. A `PUT` settles it by carrying that token as
`settles` beside the values to keep. One without it, or with a token gone stale, is 409
`louhi.conflicted`, with the versions as they now stand in the error's `evidence`.

`/v1/openapi.json` is the OpenAPI document, written from the same route table the API
dispatches from; [docs/openapi.json](docs/openapi.json) is the same document, to read
without a node. `/v1/status` is the node as it sees itself: its id, version, readiness
and its store's, and for `louhi:admin` its task count and full report. Errors are
`{"error": code, "message": text}`.

A write is answered by its deadline. 503 `not_written` means the records refused it and
nothing was made. 503 `not_confirmed` means it was not confirmed in time: it may be in the
records already or may still land after the answer, so read before writing again.

A RunTask with a `client_token` may be sent again, with the same token to the same node
within an hour of the first: it makes the tasks the first call did not and answers the
same set, never a second one. The token is kept in that node's memory, so a restart or
another node does not know it. A task not confirmed counts against the quota and the
node's capacity until it is read back, or for an hour if it never lands.

A revision that two nodes registered without seeing each other is kept in both its versions, and
RunTask refuses it (409, `conflict`): run another revision, or register a new one. Tasks already
made keep the version they were made from.

RunTask admits tasks against the project's quota (409, `quota`) and against the node's
capacity, its CPU and memory less what the tasks placed on it hold, of every project (409,
`capacity`; 503, `capacity_unknown`, until the node has reported what it has). A refusal
is final: nothing waits in a queue. A task run on its own holds nothing once its node
reports it stopped; its containers are kept for `runtime.retain_finished_hours`, then
removed.

## Status

What works today, on one node: the records, kept in Dagda's register map; the Docker driver with the
hardened profile, limits and storage bounds; images by digest from allowed registries;
read-only host directories and bounded output directories; the agent, with restart,
backoff, the parked state and the retention of finished tasks; `louhi-node`; the API with
Lugh sign-in, project scopes, quota and node-capacity admission, and a task's logs; and
`louhi-ctl`, for a person or a service principal. Events on Lir are written and tested but
wait for Lir's broker to take retained messages and wills (see "Events on Lir").

A task's logs are read from the node it runs on (another node answers 409, `elsewhere`,
naming it), while its containers are kept: for a finished task, `runtime.retain_finished_hours`.
Each call answers at most 400 lines and a `next`, the last line's time, to pass as `after`.

What it does not do yet:

- **Placement across nodes.** A task runs on the node that took the request, and quota is
  admitted on that node's view, until Dannan's agreement registers have a durable store
  (Dagda's acceptor store).
- **Task networking.** The groundwork (network records, security groups as nftables, a
  task's interface on its node) is built and tested but not wired into `louhi-node`; tasks
  have no Docker networking.
- **Services**, persistent volumes and images kept in Dagda.

The plan, in order, is [`TODO/ACTIVE.md`](TODO/ACTIVE.md).

## More

- [docs/architecture.md](docs/architecture.md): why Louhi is built as it is, its parts,
  the stack and the repository's layout.
- [docs/packaging.md](docs/packaging.md): the Debian package, what it installs, and how
  to build it.
- [docs/principles-and-laws.md](docs/principles-and-laws.md): the laws and disciplines
  every change follows.
- [CONTRIBUTING.md](CONTRIBUTING.md): conventions, branches, tests.
- [TODO/2026-11-15-louhi-design.md](TODO/2026-11-15-louhi-design.md): the design.

## Project map

[`LLMS.yaml`](LLMS.yaml) describes this project for people and for AI agents:
what it is, how to integrate with it, the standards it follows and where the
documentation is.

## Code of conduct

Everyone taking part follows the [code of conduct](CODE_OF_CONDUCT.md).

## Licence

Copyright (C) 2026 Tom Cully. Licensed under the GNU GPLv3; see `LICENSE`.
