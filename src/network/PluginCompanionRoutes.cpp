#include "PluginCompanionRoutes.h"

#include <WebServer.h>

#include "PluginHubSession.h"

// The browser host follows CrossPoint's script-element registration and
// render callback at crosspoint-reader/crosspoint-reader@665c2ec.
// MIT, Copyright (c) 2025 CrossPoint Reader organization.
// See licenses/CrossPoint-Plugin-Host-MIT.txt.
namespace {
constexpr char kPage[] = R"html(<!doctype html><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Plugin Hub</title>
<style>body{font-family:system-ui;margin:1em} iframe{width:100%;min-height:14em;border:1px solid #aaa}</style>
<a href="/">Device</a><h1>Plugin Hub</h1><div id="plugin-container">Loading enabled plugins…</div>
<script>
async function loadPlugins() {
  const host = document.getElementById('plugin-container');
  try {
    const response = await fetch('/api/plugins', {cache:'no-store'});
    if (!response.ok) throw Error(response.status);
    const list = await response.json();
    host.textContent = list.length ? '' : 'No enabled browser plugins.';
    for (const p of list) {
      const container = document.createElement('section');
      const heading = document.createElement('h2');
      heading.textContent = p.name;
      const frame = document.createElement('iframe');
      frame.setAttribute('sandbox', 'allow-scripts');
      frame.title = p.name;
      frame.loading = 'lazy';
      frame.src = '/plugins/frame?name=' + encodeURIComponent(p.name);
      container.append(heading, frame);
      host.append(container);
    }
  } catch (_) { host.textContent = 'Plugin inventory is unavailable.'; }
}
loadPlugins();
</script>)html";

constexpr char kFrameStart[] = R"html(<!doctype html><meta charset="utf-8"><div id="plugin-container"></div>
<script>
window.CrossPoint = Object.freeze({
  registerPlugin(fn) { if (document.currentScript) document.currentScript.cpRender = fn; }
});
const bytes = ')html";

constexpr char kFrameEnd[] = R"html(';
const script = document.createElement('script');
script.textContent = new TextDecoder().decode(Uint8Array.from(bytes, c => c.charCodeAt(0)));
document.head.appendChild(script);
const host = document.getElementById('plugin-container');
if (typeof script.cpRender === 'function') {
  Promise.resolve().then(() => script.cpRender(host, Object.freeze({})))
    .catch(() => { host.textContent = 'Plugin failed to render.'; });
} else {
  host.textContent = 'The plugin did not register a renderer.';
}
</script>)html";

void sendPluginList(WebServer& server) {
  server.sendHeader("Cache-Control", "no-store");
  PluginHubSession hub;
  if (!hub.loadInventory()) {
    server.send(200, "application/json", "[]");
    return;
  }
  server.chunkResponseBegin("application/json");
  server.sendContent("[");
  bool first = true;
  for (size_t i = 0; i < 128; ++i) {
    char id[PluginHubOffline::kInventoryIdCapacity];
    const auto* entry = hub.actions.onlineCandidate(i, id);
    if (!id[0]) break;
    if (!entry || !hub.actions.hasCompanionScript(id) || !hub.actions.isManaged(id)) continue;
    // Inventory IDs and the managed-path validator restrict this to ASCII identifiers.
    char item[64];
    snprintf(item, sizeof(item), "%s{\"name\":\"%s\"}", first ? "" : ",", id);
    server.sendContent(item);
    first = false;
  }
  server.sendContent("]");
  server.chunkResponseEnd();
}

void sendPluginFrame(WebServer& server) {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("Content-Security-Policy",
                    "sandbox allow-scripts; default-src 'none'; script-src 'unsafe-inline'; "
                    "style-src 'unsafe-inline'; form-action 'none'; base-uri 'none'; frame-ancestors 'self'");
  server.sendHeader("Referrer-Policy", "no-referrer");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  PluginHubSession hub;
  const auto id = server.arg("name");
  if (id.length() == 0 || id.length() >= PluginHubOffline::kInventoryIdCapacity || !hub.loadInventory()) {
    server.send(404, "text/plain", "Plugin unavailable");
    return;
  }
  size_t size = 0;
  const auto script = hub.actions.readCompanionScript(id.c_str(), size);
  if (!script) {
    server.send(404, "text/plain", "Plugin unavailable");
    return;
  }

  server.chunkResponseBegin("text/html; charset=utf-8");
  server.sendContent(kFrameStart);
  constexpr char hex[] = "0123456789abcdef";
  // Encode every byte as a JS string escape. Bytes cannot close the script tag.
  char chunk[128 + 1];
  size_t written = 0;
  for (size_t i = 0; i < size && server.client().connected(); ++i) {
    chunk[written++] = '\\';
    chunk[written++] = 'x';
    chunk[written++] = hex[script[i] >> 4];
    chunk[written++] = hex[script[i] & 15];
    if (written == sizeof(chunk) - 1) {
      chunk[written] = '\0';
      server.sendContent(chunk);
      written = 0;
    }
  }
  if (written) {
    chunk[written] = '\0';
    server.sendContent(chunk);
  }
  server.sendContent(kFrameEnd);
  server.chunkResponseEnd();
}
}  // namespace

void registerPluginCompanionRoutes(WebServer& server) {
  server.on("/plugins", HTTP_GET,
            [&server] { server.send_P(200, "text/html; charset=utf-8", kPage, sizeof(kPage) - 1); });
  server.on("/api/plugins", HTTP_GET, [&server] { sendPluginList(server); });
  server.on("/plugins/frame", HTTP_GET, [&server] { sendPluginFrame(server); });
}
