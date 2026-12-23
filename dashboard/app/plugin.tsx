//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The plugin's entry, as ../tir-admin/docs/plugins.md gives it: the screens in the console's shadow
// root, each request signed with the console's token, and a refusal for a weak sign-on sent back to
// the console to step up. Louhi's API is on another origin, so it answers CORS for this.

import { createRoot } from "react-dom/client";
import { createBrowserRouter, RouterProvider } from "react-router";
import { ApiContext, BearerEvents, browserFetch, browserTimer, EventsContext, TimerContext } from "tir-admin-ui";
import type { Plugin } from "tir-admin-ui/contract";
import library from "tir-admin-ui/styles/all.css?inline";

import { LouhiApi } from "./api";
import { screens } from "./screens";

const plugin: Plugin = {
	contract: 1,
	mount(root, host) {
		const sheet = new CSSStyleSheet();
		sheet.replaceSync(library);
		root.adoptedStyleSheets = [sheet];

		const token = () => host.accessToken();
		const api = new LouhiApi(browserFetch, browserTimer, host.apiBase, token);
		api.onUnauthorised = (acr, maxAge) => host.reauthenticate(acr, maxAge);
		const events = new BearerEvents(token, (acr, maxAge) => host.reauthenticate(acr, maxAge));

		const router = createBrowserRouter(screens(true), { basename: host.basePath });
		const react = createRoot(root);
		react.render(
			<ApiContext value={api}>
				<EventsContext value={events}>
					<TimerContext value={browserTimer}>
						<RouterProvider router={router} />
					</TimerContext>
				</EventsContext>
			</ApiContext>,
		);
		return () => {
			react.unmount();
			router.dispose();
		};
	},
};

export default plugin;
