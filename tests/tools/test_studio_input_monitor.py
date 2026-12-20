# SPDX-License-Identifier: MIT
"""Exercise the browser monitor state machine with independent synthetic readings."""
from pathlib import Path
import shutil
import subprocess

import pytest

SCRIPT = Path(__file__).resolve().parents[2] / "tools/suf-studio/web/input-monitor.js"
NODE = shutil.which("node")


@pytest.mark.skipif(NODE is None, reason="Node.js is required for browser monitor tests")
def test_monitor_modes_selection_disconnect_and_cancel():
    subprocess.run(
        [NODE, "-", str(SCRIPT)], check=True, text=True, timeout=10,
        input=r"""
const assert = require("node:assert/strict");
const vm = require("node:vm");
const code = require("node:fs").readFileSync(process.argv[2], "utf8");

function harness(mock, read) {
  function element() {
    return {
      dataset: {}, children: [], events: {}, hidden: true, textContent: "",
      classList: {toggle() {}}, getContext() { return null; },
      get options() { return this.children; },
      replaceChildren(...children) { this.children = children; },
      addEventListener(name, callback) { this.events[name] = callback; },
    };
  }
  const ids = new Map();
  const document = Object.assign(element(), {
    hidden: false,
    createElement: element,
    getElementById(id) {
      if (!ids.has(id)) ids.set(id, element());
      return ids.get(id);
    },
  });
  const queued = new Map();
  let nextId = 0;
  let time = 0;
  const context = vm.createContext({
    document, navigator: {getGamepads: read},
    Option: function(textContent, value) { Object.assign(this, {textContent, value}); },
    requestAnimationFrame: (fn) => (queued.set(++nextId, fn), nextId),
    cancelAnimationFrame: (id) => queued.delete(id),
  });
  vm.runInContext(code, context);
  const monitor = context.createInputMonitor((k) => k, mock);
  const get = (name) => document.getElementById("input-" + name);
  return {
    get,
    monitor,
    document,
    click() { get("toggle").events.click(); },
    tick() {
      time += 350;
      assert.equal(queued.size, 1);
      const [id, fn] = queued.entries().next().value;
      queued.delete(id);
      fn(time);
    },
    status() { return get("status").textContent; },
    queued,
  };
}

let reads = 0;
const sim = harness(true, () => { reads++; return []; });
assert.equal(sim.status(), "inputSim");
sim.click();
sim.tick();
const first = sim.get("axes").children[0].textContent;
sim.tick();
assert.notEqual(sim.get("axes").children[0].textContent, first);
assert.equal(sim.get("buttons").children.length, 17);
assert.equal(reads, 0);
sim.monitor.stop();
assert.equal(sim.queued.size, 0);
assert.equal(sim.get("sample").hidden, true);

const standard = {
  index: 2, id: "A", mapping: "standard", connected: true,
  buttons: [{value: 0.75, pressed: true}], axes: [-0.5, 0.25, 0, 0.9],
};
const unmapped = {...standard, index: 4, id: "B", mapping: "", axes: [NaN, 1.2]};
let pads = [];
const live = harness(false, () => pads);
live.click();
live.tick();
assert.equal(live.status(), "inputWaiting");
pads = [null, standard, unmapped, {...standard, index: 6, connected: false}];
live.tick();
assert.equal(live.status(), "inputPick");
assert.equal(live.get("device").children.length, 3);
live.get("device").value = JSON.stringify([2, "A"]);
live.get("device").events.change();
live.tick();
assert.equal(live.status(), "inputLive");
assert.equal(live.get("buttons").children[0].textContent, "A 0.75 ●");
assert.equal(live.get("axes").children[0].textContent, "LX -0.50");
pads = [unmapped];
live.tick();
assert.equal(live.status(), "inputRaw");
assert.equal(live.get("buttons").children[0].textContent, "B0 0.75 ●");
assert.equal(live.get("axes").children[0].textContent, "A0 —");
assert.equal(live.get("axes").children[1].textContent, "A1 1.00");
pads = [];
live.tick();
assert.equal(live.get("sample").hidden, true);
assert.equal(live.status(), "inputWaiting");
live.document.hidden = true;
live.document.events.visibilitychange();
assert.equal(live.queued.size, 0);

const denied = harness(false, () => { throw new Error("blocked"); });
denied.click();
denied.tick();
assert.equal(denied.status(), "inputUnsupported");
assert.equal(denied.queued.size, 0);
""",
    )
