//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The stand-in held to docs/openapi.json, which a C++ test holds to Louhi's own routes: every GET the
// document names is answered, in the shape it gives, and so is a stop and a refusal.

import { describe, expect, it } from "vitest";

import document from "../../docs/openapi.json";
import { admin_scope, StandIn, web_task } from "./standin";

type Schema = {
	$ref?: string;
	type?: string;
	enum?: unknown[];
	required?: string[];
	properties?: Record<string, Schema>;
	additionalProperties?: boolean;
	items?: Schema;
	allOf?: Schema[];
	oneOf?: Schema[];
};
const schemas = document.components.schemas as unknown as Record<string, Schema>;

const type_of = (value: unknown) => (value === null ? "null" : Array.isArray(value) ? "array" : Number.isInteger(value) ? "integer" : typeof value);

// What is wrong with a value, by the parts of JSON Schema the document uses.
function faults(schema: Schema, value: unknown, where = "$"): string[] {
	if (schema.$ref) return faults(schemas[schema.$ref.split("/").pop()!]!, value, where);
	if (schema.allOf) return schema.allOf.flatMap(each => faults(each, value, where));
	if (schema.oneOf) return schema.oneOf.filter(each => faults(each, value, where).length === 0).length === 1 ? [] : [`${where} is not one of its forms`];
	if (schema.enum && !schema.enum.includes(value)) return [`${where} is ${JSON.stringify(value)}`];
	if (schema.type && type_of(value) !== schema.type) return [`${where} is ${type_of(value)}, not ${schema.type}`];
	if (Array.isArray(value)) return value.flatMap((each, at) => faults(schema.items ?? {}, each, `${where}[${at}]`));
	if (type_of(value) !== "object") return [];
	const fields = value as Record<string, unknown>;
	const known = schema.properties ?? {};
	return [
		...(schema.required ?? []).filter(name => !(name in fields)).map(name => `${where}.${name} is missing`),
		...Object.entries(fields).flatMap(([name, each]) => (known[name] ? faults(known[name], each, `${where}.${name}`) : schema.additionalProperties === false ? [`${where}.${name} is not known`] : [])),
	];
}

const answer = (method: string, url: string, token = "admin") => {
	const { status, body } = new StandIn({ tokens: { admin: [admin_scope], reader: ["louhi:shop:read"] }, document }).answer({ method, url, headers: { authorization: `Bearer ${token}` }, body: "{}" });
	return { status, value: JSON.parse(body) as unknown };
};

const filled = (path: string) => path.replace("{project}", "shop").replace("{family}", "web").replace("{revision}", "1").replace("{task}", web_task) + (path.endsWith("/logs") ? "?container=site" : "");

type Operation = { responses: { "200": { content: { "application/json": { schema: Schema } } } } };
const operations = Object.entries(document.paths as unknown as Record<string, Record<string, Operation>>).flatMap(([path, methods]) => Object.entries(methods).map(([method, operation]) => ({ path, method, operation })));

describe("The stand-in", () => {
	const answered = operations.filter(({ path, method }) => method === "get" || path.endsWith("/stop"));
	it.each(answered)("answers $method $path as the document says", ({ path, method, operation }) => {
		const { status, value } = answer(method.toUpperCase(), filled(path));
		expect(status).toBe(200);
		expect(faults(operation.responses["200"].content["application/json"].schema, value)).toEqual([]);
	});

	it.each([
		["/v1/nodes", "reader", 403, "forbidden"],
		["/v1/projects/lab", "reader", 403, "forbidden"],
		["/v1/projects/none", "admin", 404, "not_found"],
		["/v1/status", "stranger", 401, "unauthenticated"],
	])("refuses %s to %s as the document says", (url, token, status, code) => {
		const refusal = answer("GET", url, token);
		expect(refusal.status).toBe(status);
		expect(faults(schemas.Error!, refusal.value)).toEqual([]);
		expect(refusal.value).toMatchObject({ error: code });
	});
});
