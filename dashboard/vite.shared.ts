//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

import { fileURLToPath } from "node:url";

import type { AliasOptions } from "vite";

// React Router's package exports name only its development build, which its framework mode swaps for
// production; this dashboard does not use that mode, so a build names the production module itself.
// The exact match leaves every react-router/* subpath alone.
export const production_router: AliasOptions = [
	{
		find: /^react-router$/,
		replacement: fileURLToPath(new URL("./node_modules/react-router/dist/production/index.mjs", import.meta.url)),
	},
];
