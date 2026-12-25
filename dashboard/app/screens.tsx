//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The dashboard's screens, one route table for the standalone page and the console's plugin: the
// library's overview and Dannan screens, the nodes, the projects, one project, a family's revisions, and
// one task. They ask the library's contexts for the API and so do not know how it is reached. A part the token may not read says so
// alone, and the rest of its screen stands.

import { createContext, type ReactNode, useContext, useState } from "react";
import { Link, Outlet, type RouteObject, useNavigate, useParams } from "react-router";
import { AdminShell, type Column, copyText, dannanRoutes, dannanSections, DataTable, DetailPanel, errorOf, Messages, Overview, type Section, StatusPill, type Tone, useAct, useApi, useConfirm, useCursorPages, useLoad } from "tir-admin-ui";

import type { Container, ContainerStatus, LouhiApi, NodeStatus, Project, Task, TaskDefinition, TaskStatus, Whoami } from "./api";

// A section that names scopes is shown to who holds any of them. Projects names none: its list is of
// those the token holds a scope in.
const sections: Section[] = [
	{ to: "/", label: "Overview" },
	{ to: "/projects", label: "Projects" },
	{ to: "/nodes", label: "Nodes", scope: ["louhi:read", "louhi:admin"] },
	...dannanSections("louhi"),
];

// What the standalone page adds, having signed the person on itself: who they are, the way out, and
// what to tell them above every screen. In the console there is none of it.
export type SignedOn = { who: Whoami; sign_out: () => void; notice?: ReactNode };
export const SignedOnContext = createContext<SignedOn | undefined>(undefined);

const task_tones: Record<string, Tone> = { pending: "warn", pulling: "warn", starting: "warn", running: "good", stopping: "warn", parked: "bad" };
const container_tones: Record<string, Tone> = { running: "good", created: "warn" };
const health_tones: Record<string, Tone> = { healthy: "good", unhealthy: "bad", unknown: "unknown" };
const ready_tones: Record<string, Tone> = { ready: "good", "not ready": "bad" };

const cpu = (millis: number) => `${millis / 1000} CPU`;
const memory = (mib: number) => `${mib} MiB`;
// Louhi writes 0 for a time that has not come.
const at = (unix_ms: number) => (unix_ms === 0 ? "" : new Date(unix_ms).toLocaleString());

const project_to = (project: string) => `/projects/${encodeURIComponent(project)}`;
const family_to = (project: string, family: string) => `${project_to(project)}/definitions/${encodeURIComponent(family)}`;
const task_to = (task: Task) => `${project_to(task.project)}/tasks/${task.id}`;

const useLouhi = () => useApi<LouhiApi>();

function Ready({ ready }: { ready: boolean }) {
	return <StatusPill state={ready ? "ready" : "not ready"} tones={ready_tones} />;
}

function Screen({ title, actions, children }: { title: string; actions?: ReactNode; children?: ReactNode }) {
	return (
		<div className="page">
			<div className="page-header">
				<h2>{title}</h2>
				<div className="actions">{actions}</div>
			</div>
			{children}
		</div>
	);
}

function Failed({ error }: { error: string | undefined }) {
	return error === undefined ? null : <Messages loadError={error} />;
}

const node_columns: Column<NodeStatus>[] = [
	{ key: "node", label: "Node", render: node => <span className="mono">{node.node}</span> },
	{ key: "ready", label: "State", render: node => <Ready ready={node.ready} /> },
	{ key: "conditions", label: "Conditions", render: node => node.conditions.join(", ") },
	{ key: "tasks", label: "Tasks", sortBy: node => node.tasks },
	{ key: "cpu", label: "CPU in use", render: node => `${cpu(node.allocated.cpu_millis)} of ${cpu(node.total.cpu_millis)}` },
	{ key: "memory", label: "Memory in use", render: node => `${memory(node.allocated.memory_mib)} of ${memory(node.total.memory_mib)}` },
	{ key: "louhi_version", label: "Louhi" },
	{ key: "runtime", label: "Runtime", render: node => `${node.runtime} ${node.runtime_version}` },
	{ key: "observed", label: "Reported", render: node => at(node.observed_unix_ms) },
];

function Nodes() {
	const api = useLouhi();
	const nodes = useCursorPages((cursor, _, signal) => api.nodes(cursor, signal), [api]);
	return (
		<Screen
			title="Nodes"
			actions={
				<button type="button" className="btn" disabled={nodes.busy} onClick={() => void nodes.reload()}>
					Read again
				</button>
			}
		>
			<Failed error={nodes.error} />
			{(nodes.items || !nodes.error) && <DataTable label="Nodes" columns={node_columns} rows={nodes.items} rowKey={node => node.node} paging={nodes} busy={nodes.busy} />}
		</Screen>
	);
}

const project_columns: Column<Project>[] = [
	{ key: "name", label: "Name", sortBy: project => project.name },
	{ key: "description", label: "Description" },
	{ key: "created", label: "Created", render: project => at(project.created_unix_ms), sortBy: project => project.created_unix_ms },
];

function Projects() {
	const api = useLouhi();
	const go = useNavigate();
	const pages = useCursorPages((cursor, _, signal) => api.projects(cursor, signal), [api]);
	return (
		<Screen title="Projects">
			<Failed error={pages.error} />
			<DataTable label="Projects" columns={project_columns} rows={pages.items} rowKey={project => project.name} onRowClick={project => go(project_to(project.name))} paging={pages} busy={pages.busy} />
		</Screen>
	);
}

function QuotaPanel({ project }: { project: string }) {
	const api = useLouhi();
	const { value, error } = useLoad(() => api.quota(project), [api, project]);
	if (error !== undefined) return <Failed error={error} />;
	if (value === undefined) return null;
	if (value.max_tasks === 0) return <p className="notice warn">This project has no quota, so it may run nothing.</p>;
	return (
		<DetailPanel
			title="Quota"
			details={[
				{ label: "Tasks", value: value.max_tasks },
				{ label: "CPU", value: cpu(value.max_cpu_millis) },
				{ label: "Memory", value: memory(value.max_memory_mib) },
				{ label: "Addresses", value: value.max_addresses },
				{ label: "Volumes", value: value.max_volumes },
				{ label: "Load balancers", value: value.max_load_balancers },
			]}
		/>
	);
}

// What a task was asked to be. What it is comes from its node, on its own screen.
const task_columns: Column<Task>[] = [
	{ key: "id", label: "Task", render: task => <span className="mono">{task.id}</span> },
	{ key: "family", label: "Definition", render: task => `${task.family}:${task.revision}`, sortBy: task => task.family },
	{ key: "desired", label: "Asked to be", sortBy: task => task.desired },
	{ key: "node", label: "Node", render: task => <span className="mono">{task.node ?? "none yet"}</span> },
	{ key: "created", label: "Created", render: task => at(task.created_unix_ms), sortBy: task => task.created_unix_ms },
];

const name_of = (definition: TaskDefinition) => `${definition.family}:${definition.revision}`;

function OneProject({ project }: { project: string }) {
	const api = useLouhi();
	const go = useNavigate();
	const about = useLoad(() => api.project(project), [api, project]);
	const definitions = useCursorPages((cursor, _, signal) => api.definitions(project, undefined, cursor, signal), [api, project]);
	const tasks = useCursorPages((cursor, _, signal) => api.tasks(project, cursor, signal), [api, project]);
	if (about.error !== undefined && !about.value)
		return (
			<Screen title={project}>
				<Failed error={about.error} />
			</Screen>
		);
	return (
		<Screen title={project}>
			{about.value?.description && <p>{about.value.description}</p>}
			<QuotaPanel project={project} />
			<h3>Tasks</h3>
			<Failed error={tasks.error} />
			<DataTable label="Tasks" columns={task_columns} rows={tasks.items} rowKey={task => task.id} onRowClick={task => go(task_to(task))} paging={tasks} busy={tasks.busy} />
			<h3>Task definitions</h3>
			<Failed error={definitions.error} />
			<DataTable
				label="Task definitions"
				columns={[{ key: "family", label: "Definition", render: name_of, sortBy: definition => definition.family }, ...definition_columns.slice(1)]}
				rows={definitions.items}
				rowKey={name_of}
				onRowClick={({ family }) => go(family_to(project, family))}
				paging={definitions}
				busy={definitions.busy}
			/>
		</Screen>
	);
}

const container_columns: Column<Container>[] = [
	{ key: "name", label: "Container" },
	{ key: "image", label: "Image", render: container => <span className="mono">{container.image}</span> },
	{ key: "image_digest", label: "Digest", render: container => <span className="mono">{container.image_digest ?? ""}</span> },
	{ key: "essential", label: "Essential", render: container => (container.essential === false ? "no" : "yes") },
];

const Containers = ({ definition }: { definition: TaskDefinition }) => (
	<DataTable label={`Containers of ${name_of(definition)}`} columns={container_columns} rows={definition.containers} rowKey={container => container.name} />
);

const definition_columns: Column<TaskDefinition>[] = [
	{ key: "revision", label: "Revision", sortBy: definition => definition.revision },
	{ key: "cpu", label: "CPU", render: definition => cpu(definition.cpu_millis) },
	{ key: "memory", label: "Memory", render: definition => memory(definition.memory_mib) },
	{ key: "run_once", label: "Runs", render: definition => (definition.run_once ? "once" : "until stopped") },
	{ key: "registered", label: "Registered", render: definition => at(definition.registered_unix_ms) },
];

function Family({ project, family }: { project: string; family: string }) {
	const api = useLouhi();
	const [open, set_open] = useState<number>();
	const pages = useCursorPages((cursor, _, signal) => api.definitions(project, family, cursor, signal), [api, project, family]);
	return (
		<Screen title={family} actions={<Link to={project_to(project)}>{project}</Link>}>
			<Failed error={pages.error} />
			<DataTable
				label="Revisions"
				columns={definition_columns}
				rows={pages.items}
				rowKey={definition => String(definition.revision)}
				onRowClick={({ revision }) => set_open(open === revision ? undefined : revision)}
				expanded={definition => definition.revision === open && <Containers definition={definition} />}
				paging={pages}
				busy={pages.busy}
			/>
		</Screen>
	);
}

const status_columns: Column<ContainerStatus>[] = [
	{ key: "name", label: "Container" },
	{ key: "state", label: "State", render: container => <StatusPill state={container.state} tones={container_tones} /> },
	{ key: "health", label: "Health", render: container => <StatusPill state={container.health} tones={health_tones} /> },
	{ key: "exit_code", label: "Exit code", render: container => container.exit_code ?? "" },
	{ key: "restarts", label: "Restarts" },
];

function Report({ status }: { status: TaskStatus }) {
	return (
		<section className="panel" aria-label={`Report of ${status.node}`}>
			<h4>
				<span className="mono">{status.node}</span> <StatusPill state={status.state} tones={task_tones} />
			</h4>
			{status.reason && <p>{status.reason}</p>}
			<p className="muted">
				{status.started_unix_ms !== 0 && `Started ${at(status.started_unix_ms)}. `}
				{status.stopped_unix_ms !== 0 && `Stopped ${at(status.stopped_unix_ms)}. `}
				Reported {at(status.observed_unix_ms)}.
			</p>
			<DataTable label={`Containers on ${status.node}`} columns={status_columns} rows={status.containers} rowKey={container => container.name} />
		</section>
	);
}

// The last lines of one container, read when asked for: only the task's own node has them.
function Logs({ project, task, containers }: { project: string; task: string; containers: string[] }) {
	const api = useLouhi();
	const [shown, set_shown] = useState<{ container: string; text: string }>();
	const { act, error, busy } = useAct();
	const read = (container: string) =>
		act(async () => {
			set_shown(undefined);
			const { lines } = await api.logs(project, task, container);
			set_shown({ container, text: lines.map(line => `${line.stream === "stderr" ? "err " : "out "}${line.text}${line.truncated ? " [cut]" : ""}`).join("\n") });
		});
	return (
		<>
			<h3>Logs</h3>
			<div className="form-actions">
				{containers.map(container => (
					<button type="button" className="btn" key={container} disabled={busy} onClick={() => void read(container)}>
						Read the log of {container}
					</button>
				))}
			</div>
			<Messages error={error} />
			{shown && (
				<pre className="panel mono" aria-label={`Log of ${shown.container}`}>
					{shown.text || "Nothing written"}
				</pre>
			)}
		</>
	);
}

function OneTask({ project, id }: { project: string; id: string }) {
	const api = useLouhi();
	const { value, error, reload } = useLoad(async () => {
		const task = await api.task(project, id);
		// The task stands without its definition, which is told of on its own.
		const definition = await api.definition(project, task.family, task.revision).catch(errorOf);
		return { task, definition };
	}, [api, project, id]);
	const change = useAct(reload);
	const { ask, dialog } = useConfirm();
	const title = `Task ${id}`;
	if (!value)
		return (
			<Screen title={title}>
				<Failed error={error} />
			</Screen>
		);
	const { task, definition } = value;
	const stop = () => ask("Stop the task", <p>Its containers are stopped, and it is not started again.</p>, "Stop", () => void change.act(() => api.stop(project, id), "Asked to stop"));
	return (
		<Screen
			title={title}
			actions={
				<>
					<button type="button" className="btn" onClick={() => void reload()}>
						Read again
					</button>
					{task.desired === "running" && (
						<button type="button" className="btn danger" disabled={change.busy} onClick={stop}>
							Stop
						</button>
					)}
				</>
			}
		>
			<Messages {...(error !== undefined && { loadError: error })} error={change.error} message={change.message} />
			<DetailPanel
				details={[
					{ label: "Project", value: <Link to={project_to(project)}>{project}</Link> },
					{ label: "Definition", value: <Link to={family_to(project, task.family)}>{`${task.family}:${task.revision}`}</Link> },
					{ label: "Asked to be", value: task.desired },
					...(task.stop_reason ? [{ label: "Stop reason", value: task.stop_reason }] : []),
					{ label: "Node", value: task.node ?? "none yet", mono: true },
					{ label: "Started by", value: task.started_by },
					{ label: "Created", value: at(task.created_unix_ms) },
				]}
			/>
			<h3>What its nodes report</h3>
			{task.statuses.length === 0 && <p className="muted">No node has reported on it yet.</p>}
			{task.statuses.map(status => (
				<Report key={status.node} status={status} />
			))}
			<h3>Definition</h3>
			{typeof definition === "string" ? <Failed error={definition} /> : <Containers definition={definition} />}
			{typeof definition !== "string" && <Logs project={project} task={id} containers={definition.containers.map(container => container.name)} />}
			{dialog}
		</Screen>
	);
}

// Each is made anew for another record, so that none shows the last one's while it reads.
function ProjectRoute() {
	const { project = "" } = useParams();
	return <OneProject key={project} project={project} />;
}

function FamilyRoute() {
	const { project = "", family = "" } = useParams();
	return <Family key={`${project}/${family}`} project={project} family={family} />;
}

function TaskRoute() {
	const { project = "", task = "" } = useParams();
	return <OneTask key={`${project}/${task}`} project={project} id={task} />;
}

// Who is asking is known from the sign-on, or else asked of Louhi, which refuses it to a token of
// projects alone: such a one holds no scope that any section names.
function Layout({ embedded }: { embedded: boolean }) {
	const api = useLouhi();
	const signed_on = useContext(SignedOnContext);
	const { value } = useLoad(async () => signed_on?.who ?? (await api.whoami()), [api, signed_on?.who]);
	const account = value ? { name: value.name ?? value.subject, title: value.subject } : { name: "Signed in" };
	return (
		<AdminShell embedded={embedded} brand="Louhi" sections={sections} scopes={value?.scopes ?? []} account={account} {...(signed_on && { signOut: { onSignOut: signed_on.sign_out }, notice: signed_on.notice })}>
			<Outlet />
		</AdminShell>
	);
}

export function screens(embedded: boolean): RouteObject[] {
	return [
		{
			element: <Layout embedded={embedded} />,
			children: [
				{ index: true, element: <Overview service="louhi" copy={copyText} dannan /> },
				{ path: "nodes", element: <Nodes /> },
				...dannanRoutes("louhi", { copy: copyText }),
				{ path: "projects", element: <Projects /> },
				{ path: "projects/:project", element: <ProjectRoute /> },
				{ path: "projects/:project/definitions/:family", element: <FamilyRoute /> },
				{ path: "projects/:project/tasks/:task", element: <TaskRoute /> },
				{ path: "*", element: <Screen title="No such screen" /> },
			],
		},
	];
}
