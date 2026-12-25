//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// Louhi's /api/v1 held in memory, for the screens' tests and `npm run dev`: the routes the dashboard
// asks for, answering as louhi/api's admin routes and Dannan's admin kit do, scopes and refusals
// included, with the plugin's manifest and signing on with a password. standin.test.ts holds its
// records to docs/openapi.json. A write the dashboard does not make is answered 405.

import type { DescribedTask, NodeStatus, Project, Quota, TaskDefinition, TaskLogs } from "../app/api";

export const admin_scope = "louhi:admin";
export const read_scope = "louhi:read";
export const session_path = "/session";
export const manifest_path = "/.well-known/tir-admin.json";
export const body_max_bytes = 1 << 20;

export type Asked = { method: string; url: string; headers: Record<string, string | undefined>; body: string };
export type Answered = { status: number; headers: Record<string, string>; body: string };

// By token, its scopes; and by username, who may sign on. With no users the manifest offers no password.
export type User = { password: string; name: string | null; scopes: string[] };
export type Settings = { tokens?: Record<string, string[]>; users?: Record<string, User> };
type Who = { subject: string; name: string | null; scopes: string[] };

const json = (status: number, value: unknown, headers: Record<string, string> = {}): Answered => ({ status, headers: { "content-type": "application/json", ...headers }, body: JSON.stringify(value) });
const refused = (status: number, code: string, message: string, headers?: Record<string, string>) => json(status, { error: { code, message } }, headers);
const not_found = (what: string) => refused(404, "not_found", `${what} does not exist`);
const unstored = { "cache-control": "no-store" };
const page_ceiling = 100;

const made = 1_766_000_000_000;
export const this_node = "a1".repeat(16);
export const other_node = "b2".repeat(16);
export const web_task = "01".repeat(16);
export const far_task = "02".repeat(16);
export const parked_task = "03".repeat(16);

const node = (id: string, change: Partial<NodeStatus> = {}) => ({
	node: id,
	sequence: 7,
	louhi_version: "0.3.0",
	runtime: "docker",
	runtime_version: "26.1.5",
	total: { cpu_millis: 4000, memory_mib: 8192 },
	allocated: { cpu_millis: 500, memory_mib: 256 },
	tasks: 2,
	ready: true,
	conditions: [] as string[],
	observed_unix_ms: made + 60_000,
	...change,
});

const container = (name: string) => ({ name, image: `registry.test/${name}:1`, image_digest: `sha256:${"ab".repeat(32)}`, essential: true });

const definition = (family: string, revision: number, containers: string[]) => ({
	project: "shop",
	family,
	revision,
	cpu_millis: 250,
	memory_mib: 128,
	ephemeral_storage_mib: 1024,
	containers: containers.map(container),
	run_once: false,
	registered_unix_ms: made,
});

const task = (id: string, on: string, family: string, state: string, names: string[], reason?: string) => ({
	id,
	project: "shop",
	family,
	revision: 1,
	desired: "running" as const,
	node: on,
	placement_epoch: 1,
	started_by: "operator",
	created_unix_ms: made,
	statuses: [
		{
			task: id,
			node: on,
			sequence: 3,
			state,
			...(reason && { reason }),
			containers: names.map(name => ({ name, state: state === "running" ? "running" : "exited", ...(state !== "running" && { exit_code: 1 }), restarts: 0, health: "unknown" })),
			started_unix_ms: made,
			stopped_unix_ms: 0,
			observed_unix_ms: made + 1000,
		},
	],
});

// What a project with no quota is answered: it may run nothing.
const no_quota: Quota = { max_tasks: 0, max_cpu_millis: 0, max_memory_mib: 0, max_addresses: 0, max_volumes: 0, max_load_balancers: 0 };

// What Dannan's own routes answer: two members, the other heard from through gossip alone.
const members = [
	{ id: this_node, failure_domain: null, capabilities: ["inbound"], incarnation: "1", path_class: "public", vote: "voting", reachable: true, state: "present", absent_for_ms: null },
	{ id: other_node, failure_domain: null, capabilities: null, incarnation: null, path_class: null, vote: "voting", reachable: true, state: "present", absent_for_ms: null },
];
const peers = [{ id: other_node, direct: false, inbound_capable: true, lanes: { control: "ordinary", data: null }, rtt_ms: null }];
const partition = { reading: "whole", majority: true, members: 2, voting: 2, reachable: 2, unreachable: [], departed: [], draining: [], read_unix_ms: made };
const clock = { issuing: true, out_of_bounds: false, why: null, wall_unix_ms: made, offset_bound_ms: 2000, max_ahead_ms: 5000, offsets: [{ id: other_node, offset_ms: -3 }], not_merged: 0, overflows: 0, raises_off_loop: 0 };

export class StandIn {
	nodes: NodeStatus[] = [node(this_node), node(other_node, { ready: false, conditions: ["runtime_unreachable"] })];
	projects: Project[] = [
		{ name: "lab", description: "", created_unix_ms: made },
		{ name: "shop", description: "The shop's own tasks", created_unix_ms: made },
	];
	quotas: Record<string, Quota> = { shop: { max_tasks: 10, max_cpu_millis: 2000, max_memory_mib: 1024, max_addresses: 0, max_volumes: 0, max_load_balancers: 0 } };
	definitions: (TaskDefinition & { project: string })[] = [definition("batch", 1, ["job"]), definition("web", 1, ["proxy", "site"]), definition("web", 2, ["site"])];
	tasks: DescribedTask[] = [
		task(web_task, this_node, "web", "running", ["proxy", "site"]),
		task(far_task, other_node, "web", "running", ["proxy", "site"]),
		task(parked_task, this_node, "batch", "parked", ["job"], "the container job exited five times"),
	];
	logs: Record<string, TaskLogs["lines"]> = {
		site: [
			{ stream: "stdout", time_ns: made * 1e6, text: "listening on 8080" },
			{ stream: "stderr", time_ns: made * 1e6, text: "no favicon", truncated: true },
		],
	};
	// Who has signed on, by token: a node holds its sessions in memory, so a test clears this for one
	// that has restarted.
	sessions = new Map<string, Who>();
	// A step-up asked for of every request that follows (RFC 9470), as a scope may be set to need.
	step_up: string | undefined;
	private _signed_on = 0;

	constructor(private readonly _settings: Settings) {}

	answer({ method, url, headers, body }: Asked): Answered {
		const { pathname, searchParams } = new URL(url, "http://louhi.test");
		if (body.length > body_max_bytes) return refused(413, "too_large", "the body is too large");
		const token = headers.authorization?.replace(/^Bearer /, "");

		if (pathname === manifest_path) return json(200, { contract: 1, version: "0.3.0", entry: "/assets/plugin.js", ...(this._settings.users && { password: session_path }) }, { "cache-control": "no-cache" });
		if (pathname === session_path && this._settings.users) {
			if (method === "POST") return this._sign_on(headers["content-type"], body);
			if (method !== "DELETE") return refused(405, "method_not_allowed", "not that method");
			if (token !== undefined) this.sessions.delete(token);
			return { status: 204, headers: unstored, body: "" };
		}
		const [api, version, ...path] = pathname.split("/").slice(1).map(decodeURIComponent);
		if (api !== "api" || version !== "v1") return not_found("the path");

		const who = this._who(token);
		if (!who) return refused(401, "unauthorized", "no valid credential", { "www-authenticate": 'Bearer realm="louhi"' });
		if (this.step_up !== undefined) return refused(401, "step_up_required", "this needs a stronger sign-on", { "www-authenticate": `Bearer realm="louhi", error="insufficient_user_authentication", ${this.step_up}` });
		return this._route(who, method, path, searchParams);
	}

	private _who(token: string | undefined): Who | undefined {
		if (token === undefined) return undefined;
		const scopes = this._settings.tokens?.[token];
		return scopes ? { subject: token, name: null, scopes } : this.sessions.get(token);
	}

	private _sign_on(type: string | undefined, body: string): Answered {
		if (type !== "application/json") return refused(400, "invalid", "the body must be application/json");
		const { username, password } = JSON.parse(body) as { username: string; password: string };
		const user = this._settings.users![username];
		if (!user || user.password !== password) return refused(401, "unauthorized", "the username or the password is not right", { "www-authenticate": 'Bearer realm="louhi"', ...unstored });
		const who = { subject: username, name: user.name, scopes: user.scopes };
		const token = `dss_${++this._signed_on}`;
		this.sessions.set(token, who);
		return json(200, { token, token_type: "Bearer", expires_unix_ms: made + 43_200_000, ...who }, unstored);
	}

	private _route({ subject, name, scopes }: Who, method: string, path: string[], query: URLSearchParams): Answered {
		const admin = scopes.includes(admin_scope);
		const may = (project: string, action: string) => admin || scopes.includes(`louhi:${project}:*`) || scopes.includes(`louhi:${project}:${action}`);
		const holds = (project: string) => admin || scopes.some(scope => scope.startsWith(`louhi:${project}:`));
		const lacks = (scope: string) => refused(403, "forbidden", `the credential lacks the scope ${scope}`);

		const [area, project, kind, one, last, ...more] = path;
		if (area === undefined || more.length > 0) return not_found("the path");
		const stopping = method === "POST" && kind === "tasks" && last === "stop";
		if (method !== "GET" && !stopping) return refused(405, "method_not_allowed", "not that method");

		if (area === "projects") {
			if (project === undefined)
				return listed(
					query,
					this.projects.filter(each => holds(each.name)),
				);
			return this._in_project(project, kind, one, last, stopping, query, action => (may(project, action) ? undefined : lacks(`louhi:${project}:${action}`)));
		}
		if (!admin && !scopes.includes(read_scope)) return lacks(read_scope);
		switch (path.join("/")) {
			case "whoami":
				return json(200, { subject, name, scopes });
			case "node":
				return json(200, { id: this_node, version: "0.3.0", uptime_s: 3600, checks: [{ name: "store", ok: true, detail: null }] });
			case "cluster":
				return listed(
					query,
					this.nodes.map((each, at) => ({ id: each.node, address: `node-${at + 1}.test:7440`, state: "up", version: each.louhi_version })),
					{ id: "c3".repeat(16) },
				);
			case "nodes":
				return listed(query, this.nodes);
			case "dannan/members":
				return listed(query, members);
			case "dannan/peers":
				return listed(query, peers, { path_class: "public" });
			case "dannan/partition":
				return json(200, partition);
			case "dannan/clock":
				return json(200, clock);
		}
		return not_found("the path");
	}

	private _in_project(project: string, kind: string | undefined, one: string | undefined, last: string | undefined, stopping: boolean, query: URLSearchParams, refusal: (action: string) => Answered | undefined): Answered {
		const no = refusal(stopping ? "run" : "read");
		if (no) return no;
		const found = this.projects.find(each => each.name === project);
		if (!found) return not_found("the project");
		if (kind === undefined) return json(200, found);
		if (kind === "quota" && one === undefined) return json(200, { project, ...(this.quotas[project] ?? no_quota), updated_unix_ms: this.quotas[project] ? made : 0 });
		if (kind === "task-definitions") {
			const mine = this.definitions.filter(each => each.project === project);
			if (one === undefined) return listed(query, mine);
			const revision = mine.find(each => each.family === one && String(each.revision) === last);
			return revision ? json(200, revision) : not_found("the revision");
		}
		if (kind === "tasks") {
			const mine = this.tasks.filter(each => each.project === project);
			const bare = ({ statuses: _, ...rest }: DescribedTask) => rest;
			if (one === undefined) return listed(query, mine.map(bare));
			const task = mine.find(each => each.id === one);
			if (!task) return not_found("the task");
			if (last === undefined) return json(200, task);
			if (stopping) {
				if (task.desired === "running") Object.assign(task, { desired: "stopped", stop_reason: "stopped by operator" });
				return json(200, bare(task));
			}
			if (last === "logs") return this._log(task, query.get("container"));
		}
		return not_found("the path");
	}

	private _log(of: DescribedTask, asked: string | null): Answered {
		if (of.node !== this.nodes[0]!.node) return refused(409, "elsewhere", `the task's containers are on node ${of.node}: ask its API`);
		const names = this.definitions.find(each => each.family === of.family && each.revision === of.revision)!.containers.map(each => each.name);
		if (asked === null && names.length > 1) return refused(400, "invalid", "the task has more than one container: name one with container");
		const container = asked ?? names[0]!;
		if (!names.includes(container)) return not_found(`the container ${container} on this node`);
		const lines = this.logs[container] ?? [];
		return json(200, { container, lines, ...(lines.length > 0 && { next: String(lines[lines.length - 1]!.time_ns) }) });
	}
}

// A list as the kit pages it: filtered by field, sorted, cut to the ceiling, and the next page's cursor
// (here only where it starts) or null.
function listed(query: URLSearchParams, all: object[], more: object = {}): Answered {
	const asked = Number(query.get("limit") ?? page_ceiling);
	if (!Number.isInteger(asked) || asked < 1) return refused(400, "invalid", "limit is not a number from 1");
	let rows = all as Record<string, unknown>[];
	for (const [name, value] of query) {
		const field = /^filter\[(\w+)\]$/.exec(name)?.[1];
		if (field) rows = rows.filter(row => String(row[field]) === value);
	}
	const sort = query.get("sort");
	if (sort) rows = [...rows].sort((a, b) => sort.split(",").reduce((order, key) => order || compared(a, b, key), 0));
	const from = Number(query.get("cursor") ?? 0);
	const to = from + Math.min(asked, page_ceiling);
	return json(200, { ...more, items: rows.slice(from, to), next: to < rows.length ? String(to) : null });
}

function compared(a: Record<string, unknown>, b: Record<string, unknown>, key: string): number {
	const field = key.replace(/^-/, "");
	const order = String(a[field]).localeCompare(String(b[field]), "en", { numeric: true });
	return key.startsWith("-") ? -order : order;
}

// The stand-in as the browser's fetch, for a test with no server.
export function standin_fetch(standin: StandIn): typeof fetch {
	return async (input, init) => {
		const headers = Object.fromEntries(new Headers(init?.headers));
		const answer = standin.answer({ method: init?.method ?? "GET", url: String(input), headers, body: typeof init?.body === "string" ? init.body : "" });
		// An answer of 204 may have no body, not even an empty one.
		return new Response(answer.body || null, { status: answer.status, headers: answer.headers });
	};
}
