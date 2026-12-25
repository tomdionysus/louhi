//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The stand-in held to the records of docs/openapi.json. The document's paths are /v1's; /api/v1 gives
// the same records in the stack's common pages and refusals, which are written here as the kit has them.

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

const answering = () => new StandIn({ tokens: { admin: [admin_scope], reader: ["louhi:shop:read"] }, users: { ann: { password: "right", name: "Ann", scopes: [admin_scope] } } });

const answer = (method: string, url: string, token = "admin") => {
	const { status, body } = answering().answer({ method, url, headers: { authorization: `Bearer ${token}` }, body: "{}" });
	return { status, value: JSON.parse(body) as unknown };
};

const record = (name: string): Schema => ({ $ref: `#/components/schemas/${name}` });
const page = (name: string): Schema => ({ type: "object", required: ["items", "next"], additionalProperties: false, properties: { items: { type: "array", items: record(name) }, next: { oneOf: [{ type: "string" }, { type: "null" }] } } });
const refusal: Schema = {
	type: "object",
	required: ["error"],
	additionalProperties: false,
	properties: { error: { type: "object", required: ["code", "message"], additionalProperties: false, properties: { code: { type: "string" }, message: { type: "string" } } } },
};

describe("The stand-in", () => {
	it.each([
		["GET", "/api/v1/nodes", page("NodeStatus")],
		["GET", "/api/v1/projects", page("Project")],
		["GET", "/api/v1/projects/shop", record("Project")],
		["GET", "/api/v1/projects/shop/quota", record("Quota")],
		["GET", "/api/v1/projects/lab/quota", record("Quota")],
		["GET", "/api/v1/projects/shop/task-definitions", page("TaskDefinition")],
		["GET", "/api/v1/projects/shop/task-definitions/web/1", record("TaskDefinition")],
		["GET", "/api/v1/projects/shop/tasks", page("Task")],
		["GET", `/api/v1/projects/shop/tasks/${web_task}`, record("DescribedTask")],
		["GET", `/api/v1/projects/shop/tasks/${web_task}/logs?container=site`, record("TaskLogs")],
		["POST", `/api/v1/projects/shop/tasks/${web_task}/stop`, record("Task")],
	])("answers %s %s with the document's own records", (method, url, schema) => {
		const { status, value } = answer(method, url);
		expect(status).toBe(200);
		expect(faults(schema, value)).toEqual([]);
	});

	it.each([
		["/api/v1/nodes", "reader", 403, "forbidden"],
		["/api/v1/whoami", "reader", 403, "forbidden"],
		["/api/v1/projects/lab", "reader", 403, "forbidden"],
		["/api/v1/projects/none", "admin", 404, "not_found"],
		["/api/v1/nodes", "stranger", 401, "unauthorized"],
		["/v1/nodes", "admin", 404, "not_found"],
	])("refuses %s to %s in the common shape", (url, token, status, code) => {
		const refused = answer("GET", url, token);
		expect(refused.status).toBe(status);
		expect(faults(refusal, refused.value)).toEqual([]);
		expect(refused.value).toMatchObject({ error: { code } });
	});

	it("pages by a cursor, cuts a limit over its ceiling, and keeps one family by a filter", () => {
		const first = answer("GET", "/api/v1/projects/shop/task-definitions?limit=2").value as { items: { family: string }[]; next: string };
		expect(first.items).toHaveLength(2);
		expect(answer("GET", `/api/v1/projects/shop/task-definitions?limit=2&cursor=${first.next}`).value).toMatchObject({ items: [{ family: "web", revision: 2 }], next: null });
		expect(answer("GET", "/api/v1/projects/shop/task-definitions?limit=1000").status).toBe(200);
		expect(answer("GET", "/api/v1/projects/shop/task-definitions?filter%5Bfamily%5D=batch").value).toMatchObject({ items: [{ family: "batch" }], next: null });
	});

	it("signs a user on for a token that reads until it is signed out", () => {
		const standin = answering();
		const json = { "content-type": "application/json" };
		const signing = (password: string) => standin.answer({ method: "POST", url: "/session", headers: json, body: JSON.stringify({ username: "ann", password }) });
		expect(signing("wrong").status).toBe(401);
		const signed = JSON.parse(signing("right").body) as { token: string };
		expect(signed).toMatchObject({ token_type: "Bearer", subject: "ann", name: "Ann", scopes: [admin_scope] });
		const headers = { authorization: `Bearer ${signed.token}` };
		const reading = () => standin.answer({ method: "GET", url: "/api/v1/whoami", headers, body: "" }).status;
		expect(reading()).toBe(200);
		expect(standin.answer({ method: "DELETE", url: "/session", headers, body: "" }).status).toBe(204);
		expect(reading()).toBe(401);
	});
});
