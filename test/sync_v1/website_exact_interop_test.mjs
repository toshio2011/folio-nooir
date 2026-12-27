import { createPrivateKey, sign } from "node:crypto";
import { mkdtemp, readFile, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";
import { spawn } from "node:child_process";
import { execFileSync } from "node:child_process";
import readline from "node:readline";
import https from "node:https";

const [binary, websiteServer] = process.argv.slice(2);
if (!binary || !websiteServer) throw new Error("usage: node website_exact_interop_test.mjs <SyncV1RelayDevice> <exact-Website-server.ts>");
const serverPath = resolve(websiteServer);
const websiteRoot = resolve(serverPath, "../../..");
const websiteRevision = execFileSync("git", ["-C", websiteRoot, "rev-parse", "HEAD"], { encoding: "utf8" }).trim();
if (websiteRevision !== "de52e0ab221572a4cb01b5e82ce97e11e31040fc") {
  throw new Error(`expected exact Website revision de52e0ab221572a4cb01b5e82ce97e11e31040fc, got ${websiteRevision}`);
}
const { startDevelopmentFixture } = await import(pathToFileURL(serverPath).href);
const temporary = await mkdtemp(join(tmpdir(), "nooir-website-de52-"));
const statePath = join(temporary, "fixture-state.json");
let fixture;
let child;
try {
  fixture = await startDevelopmentFixture({ origin: "https://localhost", statePath });
  const identityKey = createPrivateKey(await readFile(`${statePath}.fixture-p256.pem`));
  child = spawn(resolve(binary), [
    fixture.keyId, String(Date.now()), fixture.deviceId, fixture.identity.boardRevision,
    fixture.identity.buildId, fixture.identity.firmwareVersion, fixture.identity.model,
  ], { stdio: ["pipe", "pipe", "inherit"] });
  const lines = readline.createInterface({ input: child.stdout, crlfDelay: Infinity });
  const requests = [];

  async function request(command) {
    const payload = command.body === undefined ? undefined : Buffer.from(command.body);
    return await new Promise((resolveRequest, reject) => {
      const headers = { Origin: fixture.origin, Accept: "application/json" };
      if (command.authorization) headers.Authorization = command.authorization;
      if (command.contentType) headers["Content-Type"] = command.contentType;
      if (command.sha256) headers["X-Nooir-Sha256"] = command.sha256;
      if (payload) headers["Content-Length"] = String(payload.length);
      const request = https.request(new URL(command.path, fixture.url), {
        method: command.method ?? (payload === undefined ? "GET" : "POST"), headers, ca: fixture.certPem,
        rejectUnauthorized: true, servername: "localhost",
      }, (response) => {
        const chunks = [];
        response.on("data", (chunk) => chunks.push(chunk));
        response.on("end", () => resolveRequest({
          status: response.statusCode,
          authorization: response.headers.authorization ?? "",
          body: Buffer.concat(chunks).toString("utf8"),
        }));
      });
      request.on("error", reject);
      if (payload) request.write(payload);
      request.end();
    });
  }

  for await (const line of lines) {
    const command = JSON.parse(line);
    if (command.type === "sign") {
      const signature = sign("sha256", Buffer.from(command.proof), {
        key: identityKey, dsaEncoding: "ieee-p1363",
      }).toString("base64url");
      child.stdin.write(`${JSON.stringify({ signature })}\n`);
    } else if (command.type === "request") {
      const response = await request(command);
      requests.push({ method: command.method ?? (command.body === undefined ? "GET" : "POST"), path: command.path, status: response.status });
      child.stdin.write(`${JSON.stringify(response)}\n`);
    } else {
      throw new Error(`unexpected firmware bridge command: ${line}`);
    }
  }
  const exitCode = await new Promise((resolveExit, reject) => {
    child.once("error", reject);
    child.once("close", resolveExit);
  });
  if (exitCode !== 0) throw new Error(`C++ firmware bridge exited ${exitCode}; HTTPS exchanges: ${JSON.stringify(requests)}`);
  const expected = ["/api/v1/pair/challenges", "/api/v1/pair/sessions", "/api/v1/sync/changes",
    "/api/v1/sync/snapshot?", "/api/v1/files?id=native-font-interop-probe"];
  for (const path of expected) if (!requests.some((item) => item.path.startsWith(path) && item.status >= 200 && item.status < 300)) {
    throw new Error(`missing successful HTTPS route ${path}: ${JSON.stringify(requests)}`);
  }
  if (!requests.some((item) => item.method === "GET" && item.path.includes("/api/v1/files?") && item.status === 401)) {
    throw new Error(`unauthenticated file access was not rejected: ${JSON.stringify(requests)}`);
  }
  console.log(`PASS: exact Website HTTPS fixture ${fixture.url}; C++ pairing, Sync push/pull, authenticated file PUT/GET and unauthenticated rejection`);
} finally {
  if (child && child.exitCode === null) child.kill("SIGTERM");
  if (fixture) await fixture.close();
  await rm(temporary, { recursive: true, force: true });
}
