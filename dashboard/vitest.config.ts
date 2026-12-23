//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

import { playwright } from "@vitest/browser-playwright";
import { defineConfig } from "vitest/config";

// The stand-in is held to the contract in Node; the screens run in a real browser, as they will,
// against a fresh stand-in each.
export default defineConfig({
	test: {
		attachmentsDir: "build/attachments",
		projects: [
			{ test: { name: "contract", include: ["standin/**/*.test.ts"] } },
			{
				test: {
					name: "screens",
					include: ["app/**/*.test.tsx"],
					browser: { enabled: true, provider: playwright(), headless: true, instances: [{ browser: "chromium" }], screenshotFailures: false },
				},
			},
		],
	},
});
