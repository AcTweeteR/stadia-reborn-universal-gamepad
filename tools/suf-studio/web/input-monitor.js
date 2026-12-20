// SPDX-License-Identifier: MIT
"use strict";

const STANDARD_BUTTON_NAMES = [
  "A", "B", "X", "Y", "L1", "R1", "L2", "R2", "−", "+", "L3", "R3", "↑", "↓", "←", "→", "Home",
];

function sampleGamepad(pad) {
  function normalized(value, min) {
    return Number.isFinite(value) ? Math.min(1, Math.max(min, value)) : null;
  }
  return {
    standard: pad.mapping === "standard",
    buttons: Array.from(pad.buttons, ({value, pressed}) => ({
      value: normalized(value, 0), pressed: Boolean(pressed),
    })),
    axes: Array.from(pad.axes, (axis) => normalized(axis, -1)),
  };
}

function syntheticGamepad(time) {
  const phase = time / 800;
  const active = Math.floor(time / 300) % 17;
  return {
    mapping: "standard",
    buttons: STANDARD_BUTTON_NAMES.map((_, i) => ({
      value: i === 6 ? (Math.sin(phase) + 1) / 2 :
        i === 7 ? (Math.cos(phase) + 1) / 2 : Number(active === i),
      pressed: active === i,
    })),
    axes: [Math.cos(phase) * 0.8, Math.sin(phase) * 0.8,
           Math.cos(phase + 2) * 0.55, Math.sin(phase + 2) * 0.55],
  };
}

function drawInputModel(ctx, sample) {
  const {buttons, axes} = sample;
  function circle(x, y, radius, color) {
    ctx.beginPath();
    ctx.fillStyle = color;
    ctx.arc(x, y, radius, 0, Math.PI * 2);
    ctx.fill();
  }
  function button(index, x, y, radius = 16) {
    if (!buttons[index]) return;
    circle(x, y, radius, buttons[index].pressed ? "#ff5a36" : "#303744");
    ctx.fillStyle = "#fff";
    ctx.font = "14px system-ui";
    ctx.fillText(STANDARD_BUTTON_NAMES[index], x, y);
  }
  function stick(index, x, y, pressed) {
    const [dx, dy] = axes.slice(index, index + 2);
    if (!Number.isFinite(dx) || !Number.isFinite(dy)) return;
    circle(x, y, 34, "#303744");
    circle(x + dx * 22, y + dy * 22, 12, pressed ? "#ff5a36" : "#e4e9f4");
  }
  function trigger(index, x) {
    const reading = buttons[index];
    if (!reading || reading.value === null) return;
    ctx.fillStyle = "#303744";
    ctx.fillRect(x, 58, 110, 11);
    ctx.fillStyle = "#ff5a36";
    ctx.fillRect(x, 58, 110 * reading.value, 11);
    ctx.fillStyle = "#e4e9f4";
    ctx.font = "14px system-ui";
    ctx.fillText(STANDARD_BUTTON_NAMES[index], x + 55, 42);
  }
  ctx.clearRect(0, 0, 640, 360);
  ctx.beginPath();
  ctx.moveTo(160, 105);
  ctx.bezierCurveTo(100, 105, 78, 185, 60, 267);
  ctx.bezierCurveTo(45, 332, 102, 356, 141, 309);
  ctx.lineTo(198, 250);
  ctx.quadraticCurveTo(211, 240, 233, 240);
  ctx.lineTo(407, 240);
  ctx.quadraticCurveTo(429, 240, 442, 250);
  ctx.lineTo(499, 309);
  ctx.bezierCurveTo(538, 356, 595, 332, 580, 267);
  ctx.bezierCurveTo(562, 185, 540, 105, 480, 105);
  ctx.closePath();
  ctx.fillStyle = "#202631";
  ctx.fill();
  ctx.strokeStyle = "#3e4a5d";
  ctx.lineWidth = 3;
  ctx.stroke();
  ctx.textAlign = "center";
  ctx.textBaseline = "middle";
  trigger(6, 124);
  trigger(7, 406);
  button(4, 179, 105);
  button(5, 461, 105);
  button(0, 464, 213);
  button(1, 494, 183);
  button(2, 434, 183);
  button(3, 464, 153);
  button(8, 285, 133);
  button(9, 355, 133);
  button(16, 320, 164, 18);
  button(12, 176, 153);
  button(13, 176, 213);
  button(14, 146, 183);
  button(15, 206, 183);
  stick(0, 250, 208, buttons[10]?.pressed);
  stick(2, 390, 208, buttons[11]?.pressed);
}

function createInputMonitor(t, simulation) {
  const byId = (id) => document.getElementById(id);
  const toggle = byId("input-toggle");
  const status = byId("input-status");
  const picker = byId("input-device");
  const pickerLabel = byId("input-select-label");
  const samplePanel = byId("input-sample");
  const model = byId("input-model");
  const canvas = byId("input-canvas").getContext("2d");
  let frame = null;
  let active = false;
  let simulatedSince = null;
  let selected = "";
  let devices = [];
  let statusKey = "inputIdle";

  function say(key) {
    statusKey = key;
    const value = t(key);
    if (status.textContent !== value) status.textContent = value;
  }

  function updateReadings(container, rows) {
    if (container.children.length !== rows.length) {
      container.replaceChildren(...rows.map(() => document.createElement("li")));
    }
    rows.forEach(({text, pressed}, i) => {
      const row = container.children[i];
      if (row.textContent !== text) row.textContent = text;
      row.classList.toggle("pressed", pressed);
    });
  }

  function render(sample) {
    model.hidden = !sample.standard || !canvas;
    if (!model.hidden) drawInputModel(canvas, sample);
    const value = (n) => n?.toFixed(2) ?? "—";
    updateReadings(byId("input-buttons"), sample.buttons.map(({value: reading, pressed}, i) => ({
      text: ((sample.standard && STANDARD_BUTTON_NAMES[i]) || "B" + i) +
        " " + value(reading) + (pressed ? " ●" : ""),
      pressed,
    })));
    updateReadings(byId("input-axes"), sample.axes.map((axis, i) => ({
      text: ((sample.standard && ["LX", "LY", "RX", "RY"][i]) || "A" + i) + " " + value(axis),
      pressed: false,
    })));
    samplePanel.hidden = false;
  }

  function updateDevices(pads) {
    const next = pads.map(({index, id}) => ({key: JSON.stringify([index, id]), label: "#" + (index + 1) + " · " + id}));
    if (JSON.stringify(next) === JSON.stringify(devices)) return;
    if (!next.some(({key}) => key === selected)) selected = next.length === 1 ? next[0].key : "";
    devices = next;
    picker.replaceChildren(new Option(t("inputChoose"), ""), ...devices.map(
      ({label, key}) => new Option(label, key)
    ));
    picker.value = selected;
    pickerLabel.hidden = !next.length;
  }

  function stop(key = "inputIdle") {
    if (frame !== null) cancelAnimationFrame(frame);
    frame = null;
    active = false;
    simulatedSince = null;
    devices = [];
    selected = "";
    picker.replaceChildren();
    pickerLabel.hidden = true;
    samplePanel.hidden = true;
    toggle.dataset.i18n = "inputStart";
    toggle.textContent = t("inputStart");
    say(key);
  }

  function tick(now) {
    if (!active) return;
    if (simulation) {
      simulatedSince ??= now;
      say("inputSim");
      render(sampleGamepad(syntheticGamepad(now - simulatedSince)));
    } else {
      let pads;
      try {
        pads = Array.from(navigator.getGamepads()).filter(pad => pad?.connected);
      } catch {
        stop("inputUnsupported");
        return;
      }
      updateDevices(pads);
      const pad = pads.find(({index, id}) => JSON.stringify([index, id]) === selected);
      if (pad) {
        const sample = sampleGamepad(pad);
        say(sample.standard ? "inputLive" : "inputRaw");
        render(sample);
      } else {
        samplePanel.hidden = true;
        say(pads.length ? "inputPick" : "inputWaiting");
      }
    }
    frame = requestAnimationFrame(tick);
  }

  picker.addEventListener("change", () => { selected = picker.value; });
  toggle.addEventListener("click", () => {
    if (active) {
      stop();
    } else if (!simulation && !navigator.getGamepads) {
      stop("inputUnsupported");
    } else {
      active = true;
      toggle.dataset.i18n = "inputStop";
      toggle.textContent = t("inputStop");
      if (simulation) say("inputSim");
      frame = requestAnimationFrame(tick);
    }
  });
  document.addEventListener("visibilitychange", () => { if (document.hidden && active) stop(); });
  toggle.disabled = false;
  if (simulation) stop("inputSim");
  return {
    stop: () => { if (active) stop(); },
    translate: () => {
      say(statusKey);
      if (picker.options.length) picker.options[0].textContent = t("inputChoose");
    },
  };
}
