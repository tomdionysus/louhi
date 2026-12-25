//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The screens in a real browser against a fresh stand-in each: the overview and the nodes, and what a token of
// one project sees of them; the projects and one of them, its quota or the lack of one; a list read on
// past its first page; a family's revisions; a task, what its nodes report, its log, and stopping
// it; Louhi's own words for a refusal; and the plugin mounted in a shadow root and taken away.

import { cleanup, fireEvent, render, screen, waitFor, within } from "@testing-library/react";
import { createMemoryRouter, RouterProvider } from "react-router";
import { ApiContext } from "tir-admin-ui";
import { afterEach, describe, expect, it, vi } from "vitest";

import { admin_scope, far_task, other_node, parked_task, StandIn, standin_fetch, this_node, web_task } from "../standin/standin";
import { LouhiApi } from "./api";
import plugin from "./plugin";
import { screens } from "./screens";

afterEach(() => {
	cleanup();
	vi.unstubAllGlobals();
});

// No test steps time, so no request is given up.
const never = { after: () => () => {} };

const fresh = () => new StandIn({ tokens: { admin: [admin_scope], reader: ["louhi:shop:read"] } });

function dashboard(standin: StandIn, at: string, token = "admin") {
	const router = createMemoryRouter(screens(false), { initialEntries: [at] });
	render(
		<ApiContext value={new LouhiApi(standin_fetch(standin), never, "", async () => token)}>
			<RouterProvider router={router} />
		</ApiContext>,
	);
	return router;
}

const table = (name: string) => screen.findByRole("table", { name });
const row = async (name: string, text: string) => (await within(await table(name)).findByText(text)).closest("tr")!;

describe("The overview", () => {
	it("shows who asks, this node, the cluster and Dannan's reading of it", async () => {
		dashboard(fresh(), "/");
		expect((await screen.findByRole("region", { name: "You" })).textContent).toContain("You");
		expect(await screen.findByText("store")).toBeTruthy();
		expect((await row("Members", other_node)).textContent).toContain("node-2.test:7440");
		expect(await screen.findByText("Issues timestamps")).toBeTruthy();
	});

	it("opens Dannan's members from the bar", async () => {
		const router = dashboard(fresh(), "/projects");
		fireEvent.click(await screen.findByRole("link", { name: "Members" }));
		await waitFor(() => expect(router.state.location.pathname).toBe("/dannan/members"));
		expect(await row("Members", other_node)).toBeTruthy();
	});

	it("offers a token of one project the projects alone, and says what the overview needs", async () => {
		dashboard(fresh(), "/", "reader");
		expect(await screen.findByText(/include neither louhi:read nor louhi:admin, one of which reading this node needs/)).toBeTruthy();
		expect(screen.getByRole("link", { name: "Projects" })).toBeTruthy();
		expect(screen.queryByRole("link", { name: "Nodes" })).toBeNull();
		expect(screen.queryByRole("link", { name: "Members" })).toBeNull();
	});
});

describe("The nodes", () => {
	it("shows every node with its room and its conditions", async () => {
		dashboard(fresh(), "/nodes");
		const mine = await row("Nodes", this_node);
		expect(mine.textContent).toContain("0.5 CPU of 4 CPU");
		expect(mine.textContent).toContain("256 MiB of 8192 MiB");
		const other = await row("Nodes", other_node);
		expect(other.textContent).toContain("not ready");
		expect(other.textContent).toContain("runtime_unreachable");
	});

	it("are refused to a token of one project, saying what they need", async () => {
		dashboard(fresh(), "/nodes", "reader");
		expect(await screen.findByText(/lacks the scope louhi:read/)).toBeTruthy();
		expect(screen.queryByRole("table", { name: "Nodes" })).toBeNull();
	});
});

describe("The projects", () => {
	it("lists those the token holds a scope in, and opens one", async () => {
		const router = dashboard(fresh(), "/projects", "reader");
		const shop = await row("Projects", "shop");
		expect(screen.queryByText("lab")).toBeNull();
		fireEvent.click(shop);
		await waitFor(() => expect(router.state.location.pathname).toBe("/projects/shop"));
		expect(await screen.findByText("The shop's own tasks")).toBeTruthy();
		expect(await screen.findByText("1024 MiB")).toBeTruthy();
	});

	it("says that a project without a quota may run nothing", async () => {
		dashboard(fresh(), "/projects/lab");
		expect(await screen.findByText(/has no quota, so it may run nothing/)).toBeTruthy();
	});

	it("says in Louhi's own words that there is no such project", async () => {
		dashboard(fresh(), "/projects/none");
		expect(await screen.findByText(/the project does not exist/)).toBeTruthy();
	});

	it("reads on past the first hundred tasks", async () => {
		const standin = fresh();
		const first = standin.tasks[0]!;
		standin.tasks = Array.from({ length: 101 }, (_, at) => ({ ...first, id: at.toString(16).padStart(32, "0") }));
		dashboard(standin, "/projects/shop");
		await row("Tasks", "0".repeat(32));
		const last = (100).toString(16).padStart(32, "0");
		expect(screen.queryByText(last)).toBeNull();
		fireEvent.click(within((await table("Tasks")).parentElement!).getByRole("button", { name: "Next" }));
		expect(await row("Tasks", last)).toBeTruthy();
	});

	it("opens a family's revision on its containers", async () => {
		const router = dashboard(fresh(), "/projects/shop");
		fireEvent.click(await row("Task definitions", "web:1"));
		await waitFor(() => expect(router.state.location.pathname).toBe("/projects/shop/definitions/web"));
		const first = await row("Revisions", "1");
		expect(within(await table("Revisions")).getAllByRole("row")).toHaveLength(3);
		fireEvent.click(first);
		expect((await table("Containers of web:1")).textContent).toContain("registry.test/proxy:1");
	});
});

describe("A task", () => {
	it("shows what its node reports, and why it is parked", async () => {
		dashboard(fresh(), `/projects/shop/tasks/${parked_task}`);
		const report = await screen.findByRole("region", { name: `Report of ${this_node}` });
		expect(report.textContent).toContain("parked");
		expect(report.textContent).toContain("exited five times");
	});

	it("is stopped only once that is confirmed, and is then read again", async () => {
		const standin = fresh();
		dashboard(standin, `/projects/shop/tasks/${web_task}`);
		fireEvent.click(await screen.findByRole("button", { name: "Stop" }));
		const dialog = await screen.findByRole("dialog");
		expect(standin.tasks[0]!.desired).toBe("running");
		fireEvent.click(within(dialog).getByRole("button", { name: "Stop" }));
		expect(await screen.findByText("stopped by operator")).toBeTruthy();
		expect(standin.tasks[0]!.desired).toBe("stopped");
		expect(screen.queryByRole("button", { name: "Stop" })).toBeNull();
	});

	it("is not stopped by a token that may only read, and says what that needs", async () => {
		const standin = fresh();
		dashboard(standin, `/projects/shop/tasks/${web_task}`, "reader");
		fireEvent.click(await screen.findByRole("button", { name: "Stop" }));
		fireEvent.click(within(await screen.findByRole("dialog")).getByRole("button", { name: "Stop" }));
		expect(await screen.findByText(/lacks the scope louhi:shop:run/)).toBeTruthy();
		expect(standin.tasks[0]!.desired).toBe("running");
	});

	it("shows one container's log, each line by its stream", async () => {
		dashboard(fresh(), `/projects/shop/tasks/${web_task}`);
		fireEvent.click(await screen.findByRole("button", { name: "Read the log of site" }));
		expect((await screen.findByLabelText("Log of site")).textContent).toBe("out listening on 8080\nerr no favicon [cut]");
	});

	it("says which node has the log when this one does not", async () => {
		dashboard(fresh(), `/projects/shop/tasks/${far_task}`);
		fireEvent.click(await screen.findByRole("button", { name: "Read the log of site" }));
		expect(await screen.findByText(new RegExp(`on node ${other_node}: ask its API`))).toBeTruthy();
	});
});

describe("The plugin", () => {
	it("draws in the root it is given, asks the service it is given with the console's token, and leaves nothing", async () => {
		const asked: string[] = [];
		const answering = standin_fetch(fresh());
		vi.stubGlobal("fetch", (input: RequestInfo | URL, init?: RequestInit) => {
			asked.push(`${String(input)} ${new Headers(init?.headers).get("authorization")}`);
			return answering(input, init);
		});
		const holder = document.body.appendChild(document.createElement("div"));
		const root = holder.attachShadow({ mode: "open" });
		const here = location.pathname;
		const undo = plugin.mount(root, { apiBase: "https://louhi.test", basePath: here.replace(/\/$/, ""), accessToken: async () => "admin", reauthenticate: () => {} } as unknown as Parameters<typeof plugin.mount>[1]);
		await waitFor(() => expect(root.textContent).toContain(other_node));
		expect(asked).toContain("https://louhi.test/api/v1/whoami Bearer admin");
		undo();
		expect(root.childElementCount).toBe(0);
		holder.remove();
	});
});
