//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The stand-in under `npm run dev`: Node's requests handed to a StandIn, held in memory and lost when
// Vite stops, and never built into the dashboard. The page sends no credential, so such a request is
// taken as its session, with louhi:admin; a bearer token is refused, there being none to resolve.

import type { IncomingMessage } from "node:http";
import type { Plugin } from "vite";

import document from "../../docs/openapi.json";
import { admin_scope, body_max_bytes, StandIn } from "./standin";

const routed = (url: string) => url.startsWith("/v1/");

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
			const answering = new StandIn({ tokens: {}, session: [admin_scope], document });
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
						response.end(answer.body ?? undefined);
					})
					.catch(next);
			});
		},
	};
}
