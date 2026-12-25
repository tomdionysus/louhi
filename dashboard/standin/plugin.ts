//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The stand-in under `npm run dev`: Node's requests handed to a StandIn, held in memory and lost when
// Vite stops, and never built into the dashboard. Its one user signs on as "dev" with the password "dev".

import type { IncomingMessage } from "node:http";
import type { Plugin } from "vite";

import { admin_scope, body_max_bytes, manifest_path, session_path, StandIn } from "./standin";

const routed = (url: string) => url.startsWith("/api/") || url === session_path || url === manifest_path;

// The body, read no further than one byte past what the stand-in takes, so that it refuses it.
async function body_of(request: IncomingMessage) {
	const chunks: Buffer[] = [];
	let held = 0;
	for await (const chunk of request as AsyncIterable<Buffer>) {
		chunks.push(chunk);
		held += chunk.length;
		if (held > body_max_bytes) break;
	}
	return Buffer.concat(chunks).subarray(0, body_max_bytes + 1).toString("utf8");
}

export function standin(): Plugin {
	return {
		name: "louhi-standin",
		apply: "serve",
		configureServer(server) {
			const answering = new StandIn({ users: { dev: { password: "dev", name: "Developer", scopes: [admin_scope] } } });
			server.middlewares.use((request, response, next) => {
				const url = request.url ?? "/";
				if (!routed(url.split("?")[0]!)) return next();
				const headers: Record<string, string | undefined> = {};
				for (const [name, value] of Object.entries(request.headers)) headers[name] = Array.isArray(value) ? value.join(", ") : value;
				body_of(request)
					.then(body => {
						const answer = answering.answer({ method: request.method ?? "GET", url, headers, body });
						response.statusCode = answer.status;
						for (const [name, value] of Object.entries(answer.headers)) response.setHeader(name, value);
						response.end(answer.body);
					})
					.catch(next);
			});
		},
	};
}
