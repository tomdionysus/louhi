//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The standalone root: the same screens on the dashboard's own page, served beside the
// API on its origin. No token is held here: signing in to it waits for the session Louhi does not
// serve yet, so until then it is for the stand-in (npm run dev).

import "@fontsource-variable/roboto";
import "tir-admin-ui/styles/all.css";

import { createRoot } from "react-dom/client";
import { createBrowserRouter, RouterProvider } from "react-router";
import { ApiContext, browserFetch, browserTimer, cookieEvents, EventsContext, TimerContext } from "tir-admin-ui";

import { LouhiApi } from "./api";
import { screens } from "./screens";

createRoot(document.getElementById("root")!).render(
	<ApiContext value={new LouhiApi(browserFetch, browserTimer)}>
		<EventsContext value={cookieEvents}>
			<TimerContext value={browserTimer}>
				<RouterProvider router={createBrowserRouter(screens(false))} />
			</TimerContext>
		</EventsContext>
	</ApiContext>,
);
