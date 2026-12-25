# Louhi's status and admin dashboard: the design

the maintainer, 2026-11-20, to Lir, Louhi, Mimir and Kvasir: "You will expose an optional
(configurable) Status/Admin dashboard, served via an API over http, written in
React. The base directory of this react build must be configurable, and default
to your own install. the http server must be SPA capable (routes first, then all
routes serve the SPA), this must also be configurable. You will expose OpenAPI
for the API. Styling and structure should be taken from Lugh's admin interface.
You will allow both a username/password and Lugh for authentication for this."

Where each part lives (the stack's rule, through the coordinating
session): the static files and the SPA fallback are Dannan's HTTP core (the maintainer's
Q1); the password sign-on is Dannan's admin kit's (0.16.0); Lugh
sign-in is lugh_client's relying-party class; the React shell and its styling,
taken from Lugh's admin, live once where the group settles (open). Louhi's own
part is its screens, its API and its OpenAPI document, below.

**Since 2026-12-11 it is a plugin too.** The maintainer, through the coordinating
session: "All agents with suitable projects need to add plugin split and
refactoring to their plan." One route table of screens has two entries, the
standalone page and a Tir Admin plugin (an ES module whose default export is a
`Plugin`, contract 1). The shared React shell is settled by it: `tir-admin-ui`,
taken at a tag. What that asks of Louhi:
- The screens take their API client and event source from the library's contexts,
  and draw only inside the root they are given, under the base path they are given.
- `/.well-known/tir-admin.json` names the contract, the version and the module.
- The manifest, the module and the API answer CORS for the console's origin, on
  errors and event streams too, with the preflight answered without a token and
  `ETag` and `WWW-Authenticate` exposed. It comes from Dannan's HTTP core.
- Every route wants a `louhi:` scope (done).
- In the plugin the token is the console's. Standalone, the page holds a bearer token
  in memory, from the kit's `POST /session` (settled 2026-12-25: that is what the kit
  answers, and no cookie means no CSRF token). Reloading the page asks for the password again,
  until the shared host, which keeps the sign-on for the tab alone (`sessionStorage`, the
  maintainer's: "Survive reload, tab only").

**Since 2026-12-25 the standalone page is only the plugin's host.** The maintainer: "the individual
admin interfaces should really be just containers for the admin plugin for that system". The
coordinating session settled the rest, and the maintainer may overrule it: `tir-admin-ui` gets one
standalone host for every project, which signs on and then calls the plugin's own `mount`. Louhi's
page moves to it when it exists; until then `dashboard/app/standalone.tsx` stays as it is, and
Louhi writes no shell of its own.

Its routes are real paths under a base the shell hands it, never hash or query routes; a refresh and a
hard link to any screen work, and nothing names a fixed path. It is dark and light (both the
maintainer's, 2026-12-25). How the shell gets its base is Tir Admin's design,
`../tir-admin/build/designs/admin-base.md`; what Louhi then changes is in `ACTIVE.md`, Next, item 15.

## Configuration

In `config.yaml`, through Dannan's config reader:
- `dashboard.enabled` (default off) and `dashboard.root`, the built React
  files (default `<prefix>/share/louhi/dashboard`, beside the install);
- `dashboard.spa` (default on): routes first, then every other GET path is
  answered with `index.html`;
- served on the API's listeners, under `/`; the API is under `/api/v1/`, with `/v1/` kept for one
  release beside it.

## Signing in

Two ways, either one enough, both off unless configured:
- **Lugh**, as the API already signs in: a bearer token from a trusted issuer,
  audience "louhi", scopes as today (`louhi:admin`, `louhi:<project>:read`...).
  In the console the token is the console's. On the standalone page, signing in
  through Lugh is the shared host's part, where issuers are configured, and may
  follow the first release.
- **A username and password. Not written here**: it is built once, in Dannan's admin kit, in
  0.16.0, and Louhi takes it from there (the maintainer, by way of the coordinating session,
  2026-12-23). The rest of this item is what Louhi had designed, kept to compare with the kit's:
  operator accounts in `secrets.yaml`
  (`dashboard.users: [{name, password_hash, scopes}]`), the hash Dannan's
  credential helper's PHC string, made by `louhi-node --hash-password`. A
  sign-in (`POST /v1/session`) answers a short-lived signed session token
  (HMAC under a key derived from the cluster key, so any node verifies it; no
  session store, no node special), carrying the account's scopes. Sign-in is
  rate-limited per name and address through Dannan's keyed limits.
- Every API route checks the same scopes whichever way the caller signed in.

## The API the dashboard reads

What exists (design, "The endpoints") plus, each behind its scope:
- `GET /v1/status`: this node and the cluster as it sees them (members,
  readiness, the store's state, Lir's connection, the runtime's limits);
- `GET /v1/nodes/{node}`: one node's status, its tasks;
- `GET /v1/projects/{project}/tasks/{task}/events`: a task's recent
  lifecycle, from its statuses;
- `POST /v1/projects/{project}/tasks/{task}/unpark` (`louhi:{project}:run`):
  the operator's action on a parked task (discipline 2), routed to the node
  that runs it;
- `GET /v1/openapi.json`: the OpenAPI 3.1 document for all of `/v1/`, written
  by hand beside the routes and checked by a test against the router's own
  route table, so it cannot drift.

## The screens

Built 2026-12-23 but for what `/api/v1` does not answer yet: a quota's use, a task's
events, unpark. The task list shows what each task was asked to be; its state is on
its own screen.

- **Overview**: the library's: who asks, this node, the cluster, Dannan's partition and clock; with
  Dannan's own screens beside it.
- **Nodes**: their readiness, capacity and tasks.
- **Projects**: quota against use, task definitions, tasks by state.
- **Task**: its definition, every node's status, its events, and stop or
  unpark.
- **Networks** (once step 10 lands): VPCs, subnets, route tables, security
  groups.

## Order

1. Done (2026-11-20): the OpenAPI document and its drift test, for the API
   as it stands. The routes are one table (`louhi/api/routes.h`: method,
   path template, scope, operation, summary) that the Api dispatches from
   and checks scopes from, and the document is written from it with
   hand-written schemas (`louhi/api/openapi.cpp`), built once and answered
   from memory. `GET /v1/openapi.json` needs a token like every route (the
   design's rule, "none is answered without one"), with any `louhi:`
   scope. A dashboard fetches it after signing in.
2. `/v1/status` done (2026-11-20): this node's id, version, readiness (its
   last report's; false before its first) and the store's `ready()` to any
   `louhi:` scope, and for `louhi:admin` also its task count and the report itself,
   all from what the Api already reads (this node's `node/<id>` record);
   the members, Lir's connection and the runtime's limits wait for an
   interface the Api is given. Still to do: `/v1/nodes/{node}`, task
   events, unpark (no dependency).
3. Password sign-in, taken with Dannan 0.16.0's admin kit; none of it is written here. In hand
   from 2026-12-25, built ahead on Dannan's `develop`, merged after the tag.
4. Done (2026-12-23), ahead of 3 and the rest of 2: the screens, on `tir-admin-ui`,
   with both entries, moved from `/v1` to `/api/v1` with 3,
   and tested against a stand-in of it (`dashboard/`).
5. Static serving and the SPA fallback, on Dannan's HTTP core (Q1). In hand with 3.
