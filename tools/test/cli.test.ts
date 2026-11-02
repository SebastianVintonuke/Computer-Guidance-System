import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { after, describe, test } from "node:test";

const CLI = join(import.meta.dirname, "../src/cli.ts");
const FIXTURES = join(import.meta.dirname, "../../log-format/fixtures");
const MINIMAL = join(FIXTURES, "minimal.BIN");

function run(args: string[], input?: Uint8Array) {
	return spawnSync(process.execPath, ["--disable-warning=ExperimentalWarning", CLI, ...args], {
		input,
		encoding: "utf8",
	});
}

describe("cgs decode", () => {
	const outDir = mkdtempSync(join(tmpdir(), "cgs-cli-"));
	after(() => rmSync(outDir, { recursive: true, force: true }));

	test("reads a file and prints one line per record", () => {
		const { status, stdout } = run(["decode", MINIMAL]);
		assert.equal(status, 0);
		const lines = stdout.trimEnd().split("\n");
		assert.equal(lines.length, 5);
		assert.equal(lines[2], "1.020000 state from=POWERED_ON to=ARMED reason=ARM_SWITCH_ON");
	});

	test("reads the same from a pipe", () => {
		const fromFile = run(["decode", MINIMAL]);
		const bytes = readFileSync(MINIMAL);
		assert.equal(run(["decode"], bytes).stdout, fromFile.stdout);
		assert.equal(run(["decode", "-"], bytes).stdout, fromFile.stdout);
	});

	test("keeps stdout for records and reports the summary on stderr", () => {
		const { stdout, stderr } = run(["decode", join(FIXTURES, "corrupt.BIN")]);
		assert.equal(stdout.trimEnd().split("\n").length, 4);
		assert.match(stderr, /discarded bytes: 18, incomplete tail bytes: 0/);
		assert.match(stderr, /imu0: 1 records/);
	});

	test("reports the tail of a truncated log", () => {
		const { status, stderr } = run(["decode", join(FIXTURES, "truncated.BIN")]);
		assert.equal(status, 0);
		assert.match(stderr, /incomplete tail bytes: 9/);
	});

	test("writes one CSV file per stream, even for streams without records", () => {
		const { status, stdout } = run(["decode", join(FIXTURES, "truncated.BIN"), "--out", outDir]);
		assert.equal(status, 0);
		assert.equal(stdout, "");
		assert.equal(
			readFileSync(join(outDir, "state.csv"), "utf8"),
			"t_us,from,from_label,to,to_label,reason,reason_label\n1020000,0,POWERED_ON,1,ARMED,1,ARM_SWITCH_ON\n",
		);
		assert.equal(readFileSync(join(outDir, "calib.csv"), "utf8"), "t_us,gx_bias,gy_bias,gz_bias,p0_pa\n");
	});

	test("warns once about an older format version, and decodes it the same", () => {
		const current = run(["decode", MINIMAL]);
		assert.doesNotMatch(current.stderr, /warning/);

		const older = new Uint8Array(readFileSync(MINIMAL));
		older[4] = 0;
		const { status, stdout, stderr } = run(["decode"], older);
		assert.equal(status, 0);
		assert.equal(stdout, current.stdout);
		assert.equal(stderr.match(/warning: this log has format version 0, older than the supported 1/g)?.length, 1);
	});

	test("rejects a newer format version", () => {
		const newer = new Uint8Array(readFileSync(MINIMAL));
		newer[4] = 2;
		const { status, stdout, stderr } = run(["decode"], newer);
		assert.equal(status, 1);
		assert.equal(stdout, "");
		assert.match(stderr, /format version 2 is newer than the supported 1/);
	});

	test("explains data that is not a log", () => {
		const { status, stderr } = run(["decode"], new TextEncoder().encode("hello"));
		assert.equal(status, 1);
		assert.match(stderr, /does not start with the CGSL header/);
		assert.match(stderr, /restart it with the decoder already running/);
	});

	test("explains a log that ends before its header", () => {
		const { status, stderr } = run(["decode"], new Uint8Array(0));
		assert.equal(status, 1);
		assert.match(stderr, /ended before its header/);
	});

	test("shows the usage for a wrong command", () => {
		const { status, stderr } = run(["nonsense"]);
		assert.equal(status, 2);
		assert.match(stderr, /Usage: cgs decode/);
	});
});
