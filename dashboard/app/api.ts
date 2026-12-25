//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The dashboard's client: one method for each thing the screens ask of Louhi's API, as
// /api/v1 answers it: the records of docs/openapi.json, in the stack's common pages and refusals.

import { ApiClient, type Page } from "tir-admin-ui";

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
export type Whoami = { subject: string; name: string | null; scopes: string[] };

// time_ns is past what a number holds exactly: good for showing a time, never for asking again.
export type LogLine = { stream: "stdout" | "stderr"; time_ns: number; text: string; truncated?: boolean };
export type TaskLogs = { container: string; lines: LogLine[] };

// A page of a list; the API answers at most 100.
export const page_limit = 100;

const segment = encodeURIComponent;
const project_path = (project: string) => `/api/v1/projects/${segment(project)}`;
const task_path = (project: string, task: string) => `${project_path(project)}/tasks/${segment(task)}`;

export class LouhiApi extends ApiClient {
	whoami = () => this.read<Whoami>("/api/v1/whoami");
	nodes = (cursor?: string, signal?: AbortSignal) => this._list<NodeStatus>("/api/v1/nodes", cursor, signal);
	projects = (cursor?: string, signal?: AbortSignal) => this._list<Project>("/api/v1/projects", cursor, signal);
	project = (project: string) => this.read<Project>(project_path(project));
	// A project never given one is answered with zeros: it may run nothing.
	quota = (project: string) => this.read<Quota>(`${project_path(project)}/quota`);
	// Every revision of the project's families, or of the one named.
	definitions = (project: string, family?: string, cursor?: string, signal?: AbortSignal) =>
		this._list<TaskDefinition>(`${project_path(project)}/task-definitions`, cursor, signal, family === undefined ? {} : { "filter[family]": family });
	definition = (project: string, family: string, revision: number) => this.read<TaskDefinition>(`${project_path(project)}/task-definitions/${segment(family)}/${revision}`);
	tasks = (project: string, cursor?: string, signal?: AbortSignal) => this._list<Task>(`${project_path(project)}/tasks`, cursor, signal);
	task = (project: string, task: string) => this.read<DescribedTask>(task_path(project, task));
	// With no reason given, Louhi records who stopped it.
	stop = (project: string, task: string) => this.change<Task>("POST", `${task_path(project, task)}/stop`, {});
	logs = (project: string, task: string, container: string) => this.read<TaskLogs>(`${task_path(project, task)}/logs?${new URLSearchParams({ container })}`);

	private _list<T>(path: string, cursor: string | undefined, signal: AbortSignal | undefined, more: Record<string, string> = {}): Promise<Page<T>> {
		const query = new URLSearchParams({ limit: String(page_limit), ...more });
		if (cursor !== undefined) query.set("cursor", cursor);
		return this.read<Page<T>>(`${path}?${query}`, signal);
	}
}
