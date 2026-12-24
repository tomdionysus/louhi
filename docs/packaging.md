# Packaging

Louhi is packaged for Debian trixie as `louhi` (the node, `louhi-ctl`, the
example configuration, the systemd unit and the manual pages) and
`louhi-dbgsym`. There is no `-dev` package: Louhi ships no headers. The
package is built with debhelper from `debian/`, driving the CMake build; the
CMake install rules decide where every file goes.

## What it installs

| Path | What |
|---|---|
| `/usr/bin/louhi-node` | One node of the cluster |
| `/usr/bin/louhi-ctl` | The API from a terminal |
| `/etc/louhi/config.yaml` | The node's configuration, an example to edit; a conffile |
| `/etc/louhi/secrets.yaml` | Registry credentials; made empty by the postinst if absent, mode 0600, owned by `louhi`, never part of the package |
| `/etc/louhi/cluster.key` | The cluster key; the operator's to write (below) |
| `/var/lib/louhi` | The node's state, made by systemd (`StateDirectory=`) owned by `louhi`, mode 0700 |
| `/usr/lib/systemd/system/louhi.service` | The service |
| `/usr/lib/sysusers.d/louhi.conf` | The `louhi` system user, a member of the `docker` group |
| `/usr/share/man/man1/louhi-node.1`, `louhi-ctl.1` | The manual pages |

## Dependencies

- Dannan's and Dagda's shared libraries, through `${shlibs:Depends}`; not
  bundled. Building needs `libdannan-dev` 0.15.0 or a later patch of 0.15,
  `libdagda-dev` 0.9.0 or a later patch of 0.9, OpenSSL 3.5 or later (Debian
  trixie's) and `dannan-boost1.92-dev`, the Boost the stack is built with. Both
  libraries keep their ABI across a minor's patches, so the package depends on
  `libdannan0.15` and `libdagda0.9`, at the patch it was built with or later.
- Lugh's client, from `lugh-dev` 0.8, is a static library, linked into both
  binaries.
- Louhi's own library is static too, as Manannan's core is: nothing but the
  two binaries links it, so it is never installed.
- Docker is recommended (`docker.io` or `docker-ce`) rather than required, so
  either Debian's or Docker's own package serves; the node runs every task
  through it. Preparing it is the README's "Preparing a node".

## What the package does

- The service runs `louhi-node --config /etc/louhi/config.yaml` as the `louhi`
  system user. The user is in the `docker` group, because the node drives the
  Docker Engine through its socket. Access to that socket is as good as root
  on the machine, so the `louhi` user is in effect root there; the node is
  trusted, the tasks are not.
- The configuration is a conffile, so an upgrade keeps local changes and asks
  before replacing a changed file.
- The service starts after `time-sync.target`, and does not pull it in: a node
  whose clock is not yet synchronised still starts. The target means
  something only where a time daemon's wait service is enabled
  (`chrony-wait.service` with chrony, `systemd-time-wait-sync.service` with
  systemd-timesyncd); without one it is reached at once. Every node needs a
  time daemon synchronised to the same sources before its store starts: Dagda
  refuses writes to a space whose stamps are ahead of the clock, and a node
  whose clock is far off its peers' (Dagda's guide, "The problem is Time").
- The service is installed disabled and not started, since the packaged
  configuration is an example. An upgrade restarts it if it is enabled or
  running. Stopping it leaves the tasks running; started again, the node
  adopts them.
- `apt remove` keeps `/etc/louhi`; `apt purge` deletes it. Neither deletes
  `/var/lib/louhi`, which holds the node's identity in the cluster: deleting
  it makes the machine a new node, and the old one counts against the
  majority until it is retired.

To bring a node up after installing:

```sh
# The cluster key, the same file on every node: made once, then copied.
sudo sh -c 'umask 077; head -c 64 /dev/urandom > /etc/louhi/cluster.key'
sudo chown louhi:louhi /etc/louhi/cluster.key

# The node's key custody, its own on every node, made once. The credential's
# root is printed once, straight into systemd-creds.
# The tool is of the Dannan the package is built on: one of another minor may write
# a custody this node cannot read.
sudo apt install 'dannan-tools=0.15.*'
sudo install -d -o louhi -g louhi -m 0700 /var/lib/louhi
sudo install -d -m 0700 /etc/credstore.encrypted
sudo -u louhi dannan-custody init --state /var/lib/louhi --credential louhi-root \
  | sudo systemd-creds encrypt --name=louhi-root - /etc/credstore.encrypted/louhi-root
sudo systemctl edit louhi              # add the two lines below
#   [Service]
#   LoadCredentialEncrypted=louhi-root:/etc/credstore.encrypted/louhi-root

sudoedit /etc/louhi/config.yaml        # advertise, bootstrap, registries, api, lugh
sudo systemctl enable --now louhi
journalctl -u louhi -f
```

The node keeps its records in Dagda, sealed under a key from its custody, and
refuses to start without custody. If `systemd-creds` fails above, the root it was
given is lost: delete `/var/lib/louhi/identity/custody`, which nothing can open,
and run the step again. Do that only before the node has first started, since
records already sealed under a custody are lost with it.

`louhi-node --retire` runs as the service's user, with the service stopped:
`sudo -u louhi louhi-node --retire <node id>`.

## Upgrading from Louhi 0.3 or earlier

This move is one way, and the whole cluster stops for it. Louhi 0.3 and earlier
are on Dannan 0.14 and Dagda 0.8; a node of one side refuses a node of the other,
and a node that has started on the new version does not go back except from a copy
of its state, and then every node together. Dannan's `docs/upgrading.md` and
Dagda's guide ("Upgrading a cluster") have the whole of it, with what to check
before the outage: every node's clock, and its clock ceiling. These steps come
from those two documents and have not been rehearsed on a Louhi cluster: try them
on a copy first.

Every step is done on every node before the next one is begun:

```sh
# 1. Stop, and stay stopped: an upgrade starts an enabled service again.
#    The tasks go on running.
sudo systemctl disable --now louhi

# 2. Copy the state: the only way back. The copy holds the node's sealed keys and
#    records, so it is kept as closely as the original.
sudo cp -a /var/lib/louhi /var/lib/louhi.before-0.15

# 3. The new version, and the key tool of the same Dannan.
sudo apt update
sudo apt install louhi 'dannan-tools=0.15.*'

# 4. The node's custody, once, with the credential it already has. It keeps the
#    node's id and seal root, so the records stay readable.
sudo systemd-run --wait --pipe --uid=louhi --gid=louhi \
  -p LoadCredentialEncrypted=louhi-root:/etc/credstore.encrypted/louhi-root \
  dannan-custody upgrade --state /var/lib/louhi --credential louhi-root

# 5. Start.
sudo systemctl enable --now louhi
```

The cluster key file stays as it is. A cluster of certificates needs a new CA and
new node certificates between steps 4 and 5 (Dannan's document). A node whose custody
was not upgraded refuses to start and says what to run.

## The package's limits

- **No events.** The package is built without Lir, as every default build is
  (`LOUHI_BUILD_LIR=OFF`), and publishes nothing to it, until Lir's broker
  takes the retained messages and wills Louhi's events depend on.
- A task runs on the node whose API took it.
- No dashboard.

## Building

On Debian trixie, natively for the machine's architecture, from a git
checkout, with the stack's apt repository configured:

```sh
sudo apt install dpkg-dev
sudo apt build-dep ./
tools/build-deb.sh
lintian --fail-on error,warning build-deb/*.changes
```

The packages are written to `build-deb/`. CMake finds the installed packages
and fetches nothing. `debian/rules` configures with `LOUHI_BUILD_LIR=OFF` and
`LOUHI_BUILD_TESTING=OFF`: the tests are the gate's (`tools/ci.sh release`), on
the same sources.

## Versions

The version comes from `git describe`. The tag `0.1.0` gives `0.1.0`; a build
three commits later gives `0.1.0+git3.gabc1234`, which sorts after `0.1.0`
and before `0.1.1`. Release tags sit on `main`, so a build on `develop`, where
none is reachable, gives the tree's version and the commit,
`0.1.0+git.gabc1234`. Uncommitted changes add `.dirty`. A build of a tag must
match `project(louhi VERSION ...)` in `CMakeLists.txt`, or the script refuses
it. Only builds of a tag are released.
