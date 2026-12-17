const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const source = fs.readFileSync(path.join(__dirname, '../../src/network/PluginCompanionRoutes.cpp'), 'utf8');
function markup(name) {
  return source.match(new RegExp('constexpr char ' + name + '\\[\\] = R"html\\(([\\s\\S]*?)\\)html";'))[1];
}
function javascript(html) {
  return html.match(/<script>([\s\S]*?)<\/script>/)[1];
}

async function main() {
  const host = { textContent: '' };
  const document = {
    getElementById: () => host,
    createElement: () => ({}),
    head: { appendChild(script) {
      document.currentScript = script;
      vm.runInContext(script.textContent, frame);
      document.currentScript = null;
    }}
  };
  const frame = vm.createContext({document, TextDecoder});
  frame.window = frame;
  const plugin = Buffer.from(`CrossPoint.registerPlugin((root, api) => {
    if (Object.keys(api).length) throw Error('Unexpected capability');
    root.textContent = 'Example </script> résumé';
  });`);
  const encoded = Array.from(plugin, byte => '\\x' + byte.toString(16).padStart(2, '0')).join('');
  await vm.runInContext(javascript(markup('kFrameStart') + encoded + markup('kFrameEnd')), frame);
  assert.equal(host.textContent, 'Example </script> résumé');

  const cards = [];
  const view = {
    getElementById: () => ({ append: card => cards.push(card) }),
    createElement: type => ({
      type,
      children: [],
      setAttribute(key, value) { this[key] = value; },
      append(...children) { this.children.push(...children); }
    })
  };
  await vm.runInNewContext(javascript(markup('kPage')), {
    document: view,
    fetch: async url => {
      assert.equal(url, '/api/plugins');
      return {ok: true, json: async () => [{name: 'demo'}]};
    }
  });
  assert.equal(cards.length, 1);
  const iframe = cards[0].children[1];
  assert.equal(iframe.type, 'iframe');
  assert.equal(iframe.sandbox, 'allow-scripts');
  assert.equal(iframe.src, '/plugins/frame?name=demo');
  assert.match(source, /sandbox allow-scripts; default-src 'none'/);
}

main().catch(error => { process.stderr.write(error.stack + '\n'); process.exitCode = 1; });
