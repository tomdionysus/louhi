//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The standalone root: the same screens on the dashboard's own page, served beside the API on its
// origin, behind a sign-on of the page's own (standalone.tsx).

import "@fontsource-variable/roboto";
import "tir-admin-ui/styles/all.css";

import { createRoot } from "react-dom/client";
import { createBrowserRouter } from "react-router";
import { browserFetch, browserTimer } from "tir-admin-ui";

import { screens } from "./screens";
import { Standalone } from "./standalone";

createRoot(document.getElementById("root")!).render(<Standalone request={browserFetch} timer={browserTimer} router={createBrowserRouter(screens(false))} />);
