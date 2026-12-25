//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The dashboard's own page, for a Louhi reached without Tir Admin: a sign-on with a password where the
// manifest offers one, and the screens once it is made. The token is held here and nowhere else, never
// in the browser's storage, so loading the page again asks again.

import { type ReactNode, useState } from "react";
import { RouterProvider, type RouterProviderProps } from "react-router";
import { ApiClient, ApiContext, Messages, SignIn, type Timer, TimerContext, useLoad } from "tir-admin-ui";

import { LouhiApi, type Whoami } from "./api";
import { SignedOnContext } from "./screens";

const manifest_path = "/.well-known/tir-admin.json";
// What a sign-on with a password reaches, as Dannan's admin kit names it.
const password_acr = "urn:dannan:acr:password";

// Where a sign-on is made and ended. Without a bearer its 401 is of the password, not of a session.
class Sessions extends ApiClient {
	manifest = () => this.read<{ password?: string }>(manifest_path);
	sign_on = (path: string, username: string, password: string) => this.change<{ token: string } & Whoami>("POST", path, { username, password });
	sign_out = (path: string) => this.change("DELETE", path);
}

type Session = { api: LouhiApi; who: Whoami; sign_out: () => void };

export function Standalone({ request, timer, router }: { request: typeof fetch; timer: Timer; router: RouterProviderProps["router"] }) {
	const [sessions] = useState(() => new Sessions(request, timer));
	const [session, set_session] = useState<Session>();
	const [notice, set_notice] = useState<ReactNode>();
	const { value: manifest, error } = useLoad(() => sessions.manifest(), [sessions]);

	const sign_on = async (path: string, username: string, password: string) => {
		const { token, subject, name, scopes } = await sessions.sign_on(path, username, password);
		const bearer = async () => token;
		const api = new LouhiApi(request, timer, "", bearer);
		// The token is dropped here whatever Louhi answers: it ends there by its own time at the latest.
		const end = () => void new Sessions(request, timer, "", bearer).sign_out(path).catch(() => {});
		// A late answer to a session already over says nothing of the one after it.
		let over = false;
		const leave = (why?: string) => {
			over = true;
			set_session(undefined);
			set_notice(why);
		};
		api.onUnauthorised = (acr, max_age) => {
			if (over) return;
			if (acr !== undefined && !acr.split(" ").includes(password_acr))
				return set_notice(<p className="notice warn">This needs a stronger sign-on than a password, which this page cannot make: open Louhi in Tir Admin.</p>);
			const step_up = acr !== undefined || max_age !== undefined;
			if (step_up) end();
			leave(step_up ? "Louhi needs you to sign in again for this." : "Your session has ended.");
		};
		const sign_out = () => {
			end();
			leave();
		};
		set_notice(undefined);
		set_session({ api, who: { subject, name, scopes }, sign_out });
	};

	if (session)
		return (
			<ApiContext value={session.api}>
				<TimerContext value={timer}>
					<SignedOnContext value={{ who: session.who, sign_out: session.sign_out, notice }}>
						<RouterProvider router={router} />
					</SignedOnContext>
				</TimerContext>
			</ApiContext>
		);
	if (error !== undefined) return <Messages loadError={error} />;
	if (!manifest) return null;
	const { password: path } = manifest;
	if (path === undefined) return <p className="notice">This Louhi has no users of its own. Open it in Tir Admin, which signs you on with Lugh.</p>;
	return (
		<>
			{notice && <p className="notice warn">{notice}</p>}
			<SignIn service="Louhi" onPassword={(name, password) => sign_on(path, name, password)} />
		</>
	);
}
