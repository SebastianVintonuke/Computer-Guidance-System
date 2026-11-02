import assert from "node:assert/strict";
import { describe, test } from "node:test";

import { crc8 } from "../src/crc8.ts";

describe("crc8", () => {
	test("matches the check value in the spec", () => {
		assert.equal(crc8(new TextEncoder().encode("123456789")), 0xf4);
	});

	test("is the initial value for no bytes", () => {
		assert.equal(crc8(new Uint8Array(0)), 0);
	});
});
