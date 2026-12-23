//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The dashboard's client: one method for each thing the screens ask of Louhi's API, as
// docs/openapi.json gives it. What today's /v1 does unlike the stack's common admin API is dealt
// with here and nowhere else, so the screens stay as they are when it moves: a refusal is flat
// ({error, message}), and a list is named for what it holds ({projects, next}).

import { ApiClient, type Page, type Timer } from "tir-admin-ui";

export type Project = { name: string; description: string; created_unix_ms: number };

export type Quota = {
	max_tasks: number;
	max_cpu_millis: number;
	max_memory_mib: number;
	max_addresses: number;
	max_volumes: number;
	max_load_balancers: number;
};

export type Container = { name: string; image: string; image_digest?: string; cpu_millis?: number; memory_mib?: number; essential?: boolean };
export type TaskDefinition = { family: string; revision: number; cpu_millis: number; memory_mib: number; containers: Container[]; run_once?: boolean; registered_unix_ms: number };

export type Task = {
	id: string;
	project: string;
	family: string;
	revision: number;
	desired: "running" | "stopped";
	stop_reason?: string;
	node?: string;
	started_by: string;
	created_unix_ms: number;
};

export type ContainerStatus = { name: string; state: string; exit_code?: number; restarts: number; health: string };
export type TaskStatus = { node: string; state: string; reason?: string; containers: ContainerStatus[]; started_unix_ms: number; stopped_unix_ms: number; observed_unix_ms: number };
export type DescribedTask = Task & { statuses: TaskStatus[] };

export type Capacity = { cpu_millis: number; memory_mib: number };
export type NodeStatus = { node: string; louhi_version: string; runtime: string; runtime_version: string; total: Capacity; allocated: Capacity; tasks: number; ready: boolean; conditions: string[]; observed_unix_ms: number };
export type Status = { node: string; version: string; ready: boolean; store: { ready: boolean } };

// time_ns is past what a number holds exactly: good for showing a time, never for asking again.
export type LogLine = { stream: "stdout" | "stderr"; time_ns: number; text: string; truncated?: boolean };
export type TaskLogs = { container: string; lines: LogLine[] };

// A page of a list; the API answers at most 100.
export const page_limit = 100;

const segment = encodeURIComponent;
const project_path = (project: string) => `/v1/projects/${segment(project)}`;
const task_path = (project: string, task: string) => `${project_path(project)}/tasks/${segment(task)}`;

// A refusal in the library's shape. One already nested, and all else, is passed as it came.
function nesting(request: typeof fetch): typeof fetch {
	return async (input, init) => {
		const response = await request(input, init);
		if (response.ok || !(response.headers.get("content-type") ?? "").startsWith("application/json")) return response;
		const body = await response.clone().json().catch(() => undefined);
		if (typeof body?.error !== "string") return response;
		const { status, statusText, headers } = response;
		return new Response(JSON.stringify({ error: { code: body.error, message: body.message } }), { status, statusText, headers: { ...Object.fromEntries(headers), "content-type": "application/json" } });
	};
}

export class LouhiApi extends ApiClient {
	constructor(request: typeof fetch, timer: Timer, base: string = "", bearer?: () => Promise<string>) {
		super(nesting(request), timer, base, bearer);
	}

	status = () => this.read<Status>("/v1/status");
	nodes = (next?: string, signal?: AbortSignal) => this._list<NodeStatus>("/v1/nodes", "nodes", next, signal);
	projects = (next?: string, signal?: AbortSignal) => this._list<Project>("/v1/projects", "projects", next, signal);
	project = (project: string) => this.read<Project>(project_path(project));
	quota = (project: string) => this.read<Quota>(`${project_path(project)}/quota`);
	families = (project: string, next?: string, signal?: AbortSignal) => this._list<string>(`${project_path(project)}/task-definitions`, "families", next, signal);
	definitions = (project: string, family: string, next?: string, signal?: AbortSignal) =>
		this._list<TaskDefinition>(`${project_path(project)}/task-definitions/${segment(family)}`, "task_definitions", next, signal);
	definition = (project: string, family: string, revision: number) => this.read<TaskDefinition>(`${project_path(project)}/task-definitions/${segment(family)}/${revision}`);
	tasks = (project: string, next?: string, signal?: AbortSignal) => this._list<Task>(`${project_path(project)}/tasks`, "tasks", next, signal);
	task = (project: string, task: string) => this.read<DescribedTask>(task_path(project, task));
	// With no reason given, Louhi records who stopped it.
	stop = (project: string, task: string) => this.change<Task>("POST", `${task_path(project, task)}/stop`, {});
	logs = (project: string, task: string, container: string) => this.read<TaskLogs>(`${task_path(project, task)}/logs?${new URLSearchParams({ container })}`);

	private async _list<T>(path: string, name: string, next: string | undefined, signal: AbortSignal | undefined): Promise<Page<T>> {
		const query = new URLSearchParams({ limit: String(page_limit) });
		if (next !== undefined) query.set("next", next);
		const answer = await this.read<Record<string, unknown>>(`${path}?${query}`, signal);
		return { items: answer[name] as T[], next: (answer.next as string | undefined) ?? null };
	}
}
