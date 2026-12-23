//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// Louhi's API held in memory, for the screens' tests and `npm run dev`: the routes the dashboard
// asks for, answering as louhi/api/api.cpp does, scopes and refusals included. standin.test.ts holds
// its answers to docs/openapi.json. A write the dashboard does not make is answered 405.

import type { DescribedTask, NodeStatus, Project, Quota, TaskDefinition, TaskLogs } from "../app/api";

export const admin_scope = "louhi:admin";
export const body_max_bytes = 1 << 20;

export type Asked = { method: string; url: string; headers: Record<string, string | undefined>; body: string };
export type Answered = { status: number; headers: Record<string, string>; body: string };

// By token, its scopes; and those of a request with no token, or none for it to be refused.
export type Settings = { tokens: Record<string, string[]>; session?: string[]; document: object };

const json = (status: number, value: unknown): Answered => ({ status, headers: { "content-type": "application/json" }, body: JSON.stringify(value) });
const refused = (status: number, error: string, message: string) => json(status, { error, message });
const not_found = (what: string) => refused(404, "not_found", `${what} does not exist`);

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

	constructor(private readonly _settings: Settings) {}

	answer({ method, url, headers, body }: Asked): Answered {
		const { pathname, searchParams } = new URL(url, "http://louhi.test");
		const bearer = headers.authorization?.replace(/^Bearer /, "");
		const scopes = bearer === undefined ? this._settings.session : this._settings.tokens[bearer];
		if (!scopes) return refused(401, "unauthenticated", "no valid access token");
		if (body.length > body_max_bytes) return refused(413, "too_large", "the body is too large");

		const admin = scopes.includes(admin_scope);
		const may = (project: string, action: string) => admin || scopes.includes(`louhi:${project}:*`) || scopes.includes(`louhi:${project}:${action}`);
		const holds = (project: string) => admin || scopes.some(scope => scope.startsWith(`louhi:${project}:`));
		const needs = (scope: string) => refused(403, "forbidden", `this needs the scope ${scope}`);

		// Paged as Louhi pages: a full page names its last key, whether or not more follow.
		const listed = <T>(name: string, all: T[], key: (one: T) => string, after = (one: T, next: string) => key(one) > next) => {
			const limit = Number(searchParams.get("limit") ?? 100);
			if (!Number.isInteger(limit) || limit < 1 || limit > 100) return refused(400, "invalid", "limit is not 1 to 100");
			const next = searchParams.get("next") ?? "";
			const page = all.filter(one => next === "" || after(one, next)).slice(0, limit);
			return json(200, { [name]: page, ...(page.length === limit && { next: key(page[page.length - 1]!) }) });
		};

		const [version, area, project, kind, one, last, ...more] = pathname.split("/").slice(1).map(decodeURIComponent);
		if (version !== "v1" || more.length > 0) return not_found("the path");
		const stopping = method === "POST" && kind === "tasks" && last === "stop";
		if (method !== "GET" && !stopping) return refused(405, "method_not_allowed", "not that method");

		if (project === undefined) {
			if (area === "openapi.json") return json(200, this._settings.document);
			if (area === "projects") return listed("projects", this.projects.filter(each => holds(each.name)), each => each.name);
			if (area === "nodes") return admin ? listed("nodes", this.nodes, each => each.node) : needs(admin_scope);
			if (area === "status") {
				const report = this.nodes[0]!;
				return json(200, { node: report.node, version: report.louhi_version, ready: report.ready, store: { ready: true }, ...(admin && { tasks: report.tasks, report }) });
			}
			return not_found("the path");
		}
		if (area !== "projects") return not_found("the path");
		const action = stopping ? "run" : "read";
		if (!may(project, action)) return needs(`louhi:${project}:${action}`);

		if (kind === undefined) {
			const found = this.projects.find(each => each.name === project);
			return found ? json(200, found) : not_found("the project");
		}
		if (kind === "quota" && one === undefined) {
			const quota = this.quotas[project];
			return quota ? json(200, { project, ...quota, updated_unix_ms: made }) : not_found("the project's quota");
		}
		if (kind === "task-definitions") {
			const mine = this.definitions.filter(each => each.project === project);
			if (one === undefined) return listed("families", [...new Set(mine.map(each => each.family))], family => family);
			const family = mine.filter(each => each.family === one);
			if (last === undefined) return listed("task_definitions", family, each => String(each.revision), (each, next) => each.revision > Number(next));
			const found = family.find(each => String(each.revision) === last);
			return found ? json(200, found) : not_found("the revision");
		}
		if (kind === "tasks") {
			const mine = this.tasks.filter(each => each.project === project);
			const bare = ({ statuses: _, ...rest }: DescribedTask) => rest;
			if (one === undefined) return listed("tasks", mine.map(bare), each => each.id);
			const found = mine.find(each => each.id === one);
			if (!found) return not_found("the task");
			if (last === undefined) return json(200, found);
			if (stopping) {
				if (found.desired === "running") Object.assign(found, { desired: "stopped", stop_reason: "stopped by operator" });
				return json(200, bare(found));
			}
			if (last === "logs") return this._log(found, searchParams.get("container"));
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

// The stand-in as the browser's fetch, for a test with no server.
export function standin_fetch(standin: StandIn): typeof fetch {
	return async (input, init) => {
		const headers = Object.fromEntries(new Headers(init?.headers));
		const answer = standin.answer({ method: init?.method ?? "GET", url: String(input), headers, body: typeof init?.body === "string" ? init.body : "" });
		return new Response(answer.body, { status: answer.status, headers: answer.headers });
	};
}
