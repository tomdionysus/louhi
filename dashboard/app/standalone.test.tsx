//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The dashboard's own page in a real browser against a fresh stand-in each: signing on with a password,
// what a refusal and an ended session do, a step-up it can answer and one it cannot, signing out, and a
// Louhi that has no users.

import { cleanup, fireEvent, render, screen, waitFor } from "@testing-library/react";
import { createMemoryRouter } from "react-router";
import { afterEach, expect, it } from "vitest";

import { admin_scope, StandIn, standin_fetch } from "../standin/standin";
import { screens } from "./screens";
import { Standalone } from "./standalone";

afterEach(cleanup);

// No test steps time, so no request is given up.
const never = { after: () => () => {} };

function page(at = "/projects", users: ConstructorParameters<typeof StandIn>[0]["users"] | null = { ann: { password: "right", name: "Ann", scopes: [admin_scope] }, ben: { password: "right", name: null, scopes: ["louhi:shop:read"] } }) {
	const standin = new StandIn(users ? { users } : {});
	const router = createMemoryRouter(screens(false), { initialEntries: [at] });
	const asked: string[] = [];
	const answering = standin_fetch(standin);
	const request: typeof fetch = (input, init) => {
		asked.push(`${init?.method} ${String(input)} ${new Headers(init?.headers).get("authorization")}`);
		return answering(input, init);
	};
	render(<Standalone request={request} timer={never} router={router} />);
	return { standin, router, asked };
}

async function sign_on(name: string, password: string) {
	fireEvent.change(await screen.findByLabelText("Name"), { target: { value: name } });
	fireEvent.change(screen.getByLabelText("Password"), { target: { value: password } });
	fireEvent.click(screen.getByRole("button", { name: "Sign in" }));
}

const form = () => screen.findByRole("heading", { name: "Sign in to Louhi" });

it("asks for a password first, reads nothing until it is right, and keeps no token in the browser", async () => {
	const { asked } = page();
	await sign_on("ann", "wrong");
	expect((await screen.findByRole("alert")).textContent).toContain("the username or the password is not right");
	expect(asked.filter(each => each.includes("/api/"))).toEqual([]);
	await sign_on("ann", "right");
	expect(await screen.findByText("The shop's own tasks")).toBeTruthy();
	expect(screen.getByText("Ann")).toBeTruthy();
	expect(asked.filter(each => each.includes("/api/")).every(each => each.endsWith(" Bearer dss_1"))).toBe(true);
	expect([localStorage.length, sessionStorage.length, document.cookie]).toEqual([0, 0, ""]);
});

it("shows someone of one project their name and no section they may not read", async () => {
	page();
	await sign_on("ben", "right");
	expect(await screen.findByText("ben")).toBeTruthy();
	expect(screen.queryByRole("link", { name: "Nodes" })).toBeNull();
});

it("asks again when the session has ended, and goes back to the same screen", async () => {
	const { standin, router } = page("/projects/shop");
	await sign_on("ann", "right");
	expect(await screen.findByText("The shop's own tasks")).toBeTruthy();
	standin.sessions.clear();
	fireEvent.click(screen.getByRole("link", { name: "Projects" }));
	expect(await form()).toBeTruthy();
	expect(screen.getByText(/session has ended/)).toBeTruthy();
	expect(router.state.location.pathname).toBe("/projects");
	await sign_on("ann", "right");
	expect(await screen.findByRole("table", { name: "Projects" })).toBeTruthy();
});

it("asks again for a password when a fresh sign-on by one is what is needed", async () => {
	const { standin } = page();
	await sign_on("ann", "right");
	expect(await screen.findByText("The shop's own tasks")).toBeTruthy();
	standin.step_up = 'acr_values="urn:dannan:acr:password", max_age="300"';
	fireEvent.click(screen.getByRole("link", { name: "Nodes" }));
	expect(await form()).toBeTruthy();
	expect(screen.getByText(/needs you to sign in again/)).toBeTruthy();
});

it("stays signed on when more than a password is needed, and says so", async () => {
	const { standin } = page();
	await sign_on("ann", "right");
	expect(await screen.findByText("The shop's own tasks")).toBeTruthy();
	standin.step_up = 'acr_values="urn:test:acr:passkey"';
	fireEvent.click(screen.getByRole("link", { name: "Nodes" }));
	expect(await screen.findByText(/a stronger sign-on than a password/)).toBeTruthy();
	expect(screen.queryByRole("heading", { name: "Sign in to Louhi" })).toBeNull();
	expect(standin.sessions.size).toBe(1);
});

it("ends the session at Louhi on signing out", async () => {
	const { standin } = page();
	await sign_on("ann", "right");
	fireEvent.click(await screen.findByRole("button", { name: "Sign out" }));
	expect(await form()).toBeTruthy();
	await waitFor(() => expect(standin.sessions.size).toBe(0));
});

it("sends someone to Tir Admin where Louhi has no users", async () => {
	page("/", null);
	expect(await screen.findByText(/Open it in Tir Admin/)).toBeTruthy();
	expect(screen.queryByLabelText("Password")).toBeNull();
});
