//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

import { defineConfig } from "vite";

import { standin } from "./standin/plugin";
import { production_router } from "./vite.shared";

// The dashboard's own page. Under `npm run dev` the stand-in answers the API, or, with
// LOUHI_URL set, Vite forwards the API's paths to that node (its certificate unchecked, in
// development only), so the page calls its own origin as it does in production.
const node = process.env.LOUHI_URL;

export default defineConfig(({ command }) => ({
	plugins: node ? [] : [standin()],
	resolve: command === "build" ? { alias: production_router } : {},
	build: { outDir: "build/client", emptyOutDir: true },
	server: node ? { proxy: Object.fromEntries(["/api", "/session", "/.well-known"].map(path => [path, { target: node, secure: false, changeOrigin: false }])) } : {},
}));
