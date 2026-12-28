// Runs a built pair program against the real server code: node tests/meeting/run.mjs <program> [program to start it with]
// Needs `npm install` in server/ first.
import { spawn } from "node:child_process";
import { createRequire } from "node:module";
import { fileURLToPath } from "node:url";

const server = new URL("../../server/", import.meta.url);
const { Miniflare } = createRequire(server)("miniflare");
const mf = new Miniflare({
  modules: true,
  scriptPath: fileURLToPath(new URL("src/index.js", server)),
  compatibilityDate: "2026-06-01",
  durableObjects: { PLACE: { className: "MeetingPlace", useSQLite: true } },
  host: "127.0.0.1",
  port: 0,
});
const { port } = await mf.ready;
const program = process.argv.slice(2).reverse();
program.push(`http://127.0.0.1:${port}`);
const child = spawn(program[0], program.slice(1), { stdio: "inherit" });
child.on("exit", async (code) => {
  await mf.dispose();
  process.exit(code ?? 1);
});
