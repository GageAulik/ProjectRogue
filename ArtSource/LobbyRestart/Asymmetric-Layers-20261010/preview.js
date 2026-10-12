/* Local art placement only. Source files and the game are never changed. */
(() => {
  "use strict";
  const $ = id => document.getElementById(id);
  const clone = value => JSON.parse(JSON.stringify(value));
  const number = (value, fallback) => Number.isFinite(Number(value)) ? Number(value) : fallback;
  const pair = (value, fallback) => Array.isArray(value) && value.length >= 2 ? [number(value[0], fallback[0]), number(value[1], fallback[1])] : [...fallback];
  const round = value => Math.round(value * 1000000) / 1000000;
  const format = value => Number(value.toFixed(3)).toString();
  const stage = $("stage"), viewport = $("viewport"), background = $("background");
  let manifest = window.LOBBY_ART, selected = null, zoomMode = "fit", zoom = 1, toastTimer;
  const entries = [], byId = new Map(), imageCache = new Map();
  let backgroundReady = false, backgroundFailed = false;

  function toast(message) {
    clearTimeout(toastTimer); $("toast").textContent = message; $("toast").hidden = false;
    toastTimer = setTimeout(() => { $("toast").hidden = true; }, 2800);
  }

  if (!manifest || !Array.isArray(manifest.canvas) || !manifest.background) {
    $("empty-state").querySelector("p").textContent = "Add manifest.js and the artwork beside this preview, then reload.";
    $("asset-status").textContent = "Waiting for manifest.js";
    $("reset").disabled = true; $("export").disabled = true;
    return;
  }
  manifest = clone(manifest);
  const native = pair(manifest.canvas, [896, 504]).map(value => Math.max(1, value));
  stage.style.width = `${native[0]}px`; stage.style.height = `${native[1]}px`;
  $("native-label").textContent = `${format(native[0])} × ${format(native[1])}`;
  $("scene-name").textContent = manifest.title || manifest.name || "Selected background";

  function getImage(file) {
    if (!imageCache.has(file)) imageCache.set(file, new Promise((resolve, reject) => {
      const image = new Image();
      image.onload = () => resolve(image);
      image.onerror = () => reject(new Error(`Could not load ${file}`));
      image.src = file;
    }));
    return imageCache.get(file);
  }

  function updateStatus() {
    const ready = entries.filter(entry => entry.loaded).length;
    const failed = entries.filter(entry => entry.error).length + (backgroundFailed ? 1 : 0);
    const visible = entries.filter(entry => entry.visible && entry.loaded).length;
    $("asset-status").textContent = failed ? `${failed} image${failed === 1 ? "" : "s"} unavailable · ${ready}/${entries.length} layers loaded` :
      ready < entries.length || !backgroundReady ? `Loading artwork · ${ready}/${entries.length} layers` : `${visible}/${entries.length} layers visible · Background fixed`;
    $("empty-state").hidden = backgroundReady;
    if (backgroundFailed) $("empty-state").querySelector("p").textContent = "The background could not be loaded. Check its filename in manifest.js.";
  }

  function render(entry) {
    entry.element.style.left = `${entry.foot[0] - entry.pivot[0] * entry.size[0]}px`;
    entry.element.style.top = `${entry.foot[1] - entry.pivot[1] * entry.size[1]}px`;
    entry.element.style.width = `${entry.size[0]}px`;
    entry.element.style.height = `${entry.size[1]}px`;
    entry.depth = entry.source.zIndex !== undefined ? number(entry.source.zIndex, 1) : 1000 + Math.round(entry.foot[1] * 10);
    entry.element.style.zIndex = entry.depth;
    entry.element.hidden = !entry.visible;
    entry.row.classList.toggle("is-hidden", !entry.visible);
    entry.checkbox.checked = entry.visible;
    if (entry.id === selected) refreshSelection();
  }

  function refreshSelection() {
    const entry = byId.get(selected);
    $("selection-empty").hidden = !!entry; $("selection-controls").hidden = !entry;
    entries.forEach(item => {
      const active = item.id === selected;
      item.row.classList.toggle("selected", active);
      item.button.setAttribute("aria-pressed", String(active));
    });
    const guides = !!entry && entry.visible && entry.loaded && $("show-guides").checked;
    $("selection-frame").hidden = !guides; $("anchor-marker").hidden = !guides;
    if (!entry) return;
    $("selected-name").textContent = entry.name;
    $("foot-x").value = format(entry.foot[0]); $("foot-y").value = format(entry.foot[1]);
    $("selected-size").textContent = `${format(entry.size[0])} × ${format(entry.size[1])}`;
    $("selected-pivot").textContent = `${format(entry.pivot[0])}, ${format(entry.pivot[1])}`;
    Object.assign($("selection-frame").style, { left: entry.element.style.left, top: entry.element.style.top, width: entry.element.style.width, height: entry.element.style.height });
    $("anchor-marker").style.left = `${entry.foot[0]}px`; $("anchor-marker").style.top = `${entry.foot[1]}px`;
  }

  function select(id, focusScene = false) {
    selected = byId.has(id) ? id : null; refreshSelection();
    if (focusScene) viewport.focus({ preventScroll: true });
  }

  function addEntry(source, isCharacter = false, index = 0) {
    const sourceId = String(source.id || (isCharacter ? "character" : `layer-${index + 1}`));
    let id = sourceId; while (byId.has(id)) id += "-copy";
    const entry = {
      id, source, isCharacter, index, order: entries.length, name: String(source.name || (isCharacter ? "Character" : sourceId)),
      size: pair(source.size, [1, 1]).map(value => Math.max(.001, value)),
      foot: pair(source.foot, [native[0] / 2, native[1] / 2]), pivot: pair(source.pivot, [.5, 1]),
      visible: source.visible !== false, loaded: false, error: null, alpha: null
    };
    entry.initial = { foot: [...entry.foot], visible: entry.visible };
    const canvas = document.createElement("canvas"); canvas.className = "art-layer pixel-art"; canvas.dataset.layerId = id;
    canvas.setAttribute("aria-label", entry.name); canvas.width = Math.max(1, Math.round(entry.size[0])); canvas.height = Math.max(1, Math.round(entry.size[1]));
    entry.element = canvas; stage.append(canvas);
    const row = document.createElement("div"); row.className = "layer-row";
    const button = document.createElement("button"); button.type = "button"; button.className = "layer-select"; button.setAttribute("aria-pressed", "false");
    const icon = document.createElement("span"); icon.className = "layer-icon"; icon.setAttribute("aria-hidden", "true"); icon.textContent = isCharacter ? "♙" : "◇";
    const name = document.createElement("span"); name.className = "layer-name"; name.textContent = entry.name;
    button.append(icon, name); button.addEventListener("click", () => select(id, true));
    const toggle = document.createElement("label"); toggle.className = "visibility-toggle";
    const checkbox = document.createElement("input"); checkbox.type = "checkbox"; checkbox.checked = entry.visible; checkbox.setAttribute("aria-label", `Show ${entry.name}`);
    checkbox.addEventListener("change", () => { entry.visible = checkbox.checked; render(entry); updateStatus(); });
    toggle.append(checkbox); row.append(button, toggle); $(isCharacter ? "character-list" : "layer-list").append(row);
    entry.row = row; entry.button = button; entry.checkbox = checkbox; entries.push(entry); byId.set(id, entry); render(entry);
    getImage(source.file).then(image => {
      const crop = source.bbox || source.crop || [0, 0, image.naturalWidth, image.naturalHeight];
      if (!Array.isArray(crop) || crop.length < 4 || crop.some(value => !Number.isFinite(Number(value))) || crop[2] <= 0 || crop[3] <= 0 || crop[0] < 0 || crop[1] < 0 || crop[0] + crop[2] > image.naturalWidth + 1 || crop[1] + crop[3] > image.naturalHeight + 1) throw new Error("The source crop is outside this image.");
      const context = canvas.getContext("2d", { willReadFrequently: true }); context.imageSmoothingEnabled = false;
      context.save();
      if (source.flip_x) { context.translate(canvas.width, 0); context.scale(-1, 1); }
      context.drawImage(image, ...crop, 0, 0, canvas.width, canvas.height);
      context.restore();
      // HTTP permits transparent-pixel picking. File:// may restrict pixel reads;
      // the scene then uses bounds picking and the layer list remains exact.
      try { entry.alpha = context.getImageData(0, 0, canvas.width, canvas.height).data; } catch (_) { entry.alpha = null; }
      entry.loaded = true; row.title = entry.name; render(entry); updateStatus();
    }).catch(error => {
      entry.error = error.message; row.classList.add("failed"); row.title = `${entry.name}: ${error.message}`; updateStatus();
    });
  }

  (manifest.layers || []).forEach((source, index) => addEntry(source, false, index));
  if (manifest.character && manifest.character.file) {
    addEntry(manifest.character, true);
    const size = pair(manifest.character.size, [0, 0]);
    $("character-note").textContent = `${format(size[0])} × ${format(size[1])} native pixels · Original character artwork.`;
  } else $("character-note").textContent = "No character artwork is listed in the manifest.";
  $("layer-count").textContent = String((manifest.layers || []).length);
  background.onload = () => { backgroundReady = true; updateStatus(); };
  background.onerror = () => { backgroundFailed = true; updateStatus(); };
  background.src = manifest.background;

  function setZoom(mode, preserveScroll = false) {
    zoomMode = mode;
    const fit = Math.max(.1, Math.min((viewport.clientWidth - 60) / native[0], (viewport.clientHeight - 60) / native[1]));
    zoom = mode === "fit" ? fit : Number(mode);
    stage.style.transform = `scale(${zoom})`;
    $("stage-space").style.width = `${native[0] * zoom}px`; $("stage-space").style.height = `${native[1] * zoom}px`;
    document.querySelectorAll("[data-zoom]").forEach(button => button.setAttribute("aria-pressed", String(button.dataset.zoom === mode)));
    $("zoom-status").textContent = `${mode === "fit" ? "Fit · " : ""}${Math.round(zoom * 100)}%`;
    if (!preserveScroll) { viewport.scrollLeft = Math.max(0, (viewport.scrollWidth - viewport.clientWidth) / 2); viewport.scrollTop = Math.max(0, (viewport.scrollHeight - viewport.clientHeight) / 2); }
  }
  document.querySelectorAll("[data-zoom]").forEach(button => button.addEventListener("click", () => setZoom(button.dataset.zoom)));
  if ("ResizeObserver" in window) new ResizeObserver(() => { if (zoomMode === "fit") setZoom("fit", true); }).observe(viewport);
  else window.addEventListener("resize", () => { if (zoomMode === "fit") setZoom("fit", true); });

  viewport.addEventListener("click", event => {
    const rect = stage.getBoundingClientRect();
    const x = (event.clientX - rect.left) / zoom, y = (event.clientY - rect.top) / zoom;
    if (x < 0 || y < 0 || x >= native[0] || y >= native[1]) return;
    const candidates = entries.filter(entry => entry.visible && entry.loaded).sort((a, b) => b.depth - a.depth || b.order - a.order);
    const hit = candidates.find(entry => {
      const left = entry.foot[0] - entry.pivot[0] * entry.size[0], top = entry.foot[1] - entry.pivot[1] * entry.size[1];
      const u = (x - left) / entry.size[0], v = (y - top) / entry.size[1];
      if (u < 0 || u >= 1 || v < 0 || v >= 1) return false;
      if (!entry.alpha) return true;
      const pixel = (Math.floor(v * entry.element.height) * entry.element.width + Math.floor(u * entry.element.width)) * 4;
      return entry.alpha[pixel + 3] > 24;
    });
    select(hit ? hit.id : null, true);
  });

  document.addEventListener("keydown", event => {
    if (event.target.closest?.("input, textarea, select, [contenteditable=true]") || event.altKey || event.ctrlKey || event.metaKey) return;
    const entry = byId.get(selected);
    if (event.key === "Escape") { select(null); return; }
    if (!entry || !["ArrowLeft", "ArrowRight", "ArrowUp", "ArrowDown"].includes(event.key)) return;
    event.preventDefault(); const step = event.shiftKey ? 8 : 1;
    if (event.key === "ArrowLeft") entry.foot[0] -= step;
    if (event.key === "ArrowRight") entry.foot[0] += step;
    if (event.key === "ArrowUp") entry.foot[1] -= step;
    if (event.key === "ArrowDown") entry.foot[1] += step;
    entry.foot = entry.foot.map(round); render(entry);
  });
  ["foot-x", "foot-y"].forEach((id, axis) => $(id).addEventListener("input", () => {
    const entry = byId.get(selected); if (!entry) return;
    const value = $(id).valueAsNumber; if (Number.isFinite(value)) entry.foot[axis] = round(value);
    render(entry);
  }));
  $("show-guides").addEventListener("change", refreshSelection);
  $("reset-selected").addEventListener("click", () => { const entry = byId.get(selected); if (entry) { entry.foot = [...entry.initial.foot]; render(entry); } });
  $("reset").addEventListener("click", () => {
    entries.forEach(entry => { entry.foot = [...entry.initial.foot]; entry.visible = entry.initial.visible; render(entry); });
    select(null); setZoom("fit"); updateStatus(); toast("Original placements restored.");
  });
  $("export").addEventListener("click", () => {
    const output = clone(manifest);
    const serialize = entry => ({ ...clone(entry.source), foot: entry.foot.map(round), visible: entry.visible });
    output.layers = entries.filter(entry => !entry.isCharacter).map(serialize);
    const character = entries.find(entry => entry.isCharacter); if (character) output.character = serialize(character);
    output.preview = { nativeCanvas: native, placementUnit: "native pixel", rotation: "unchanged", exportedAt: new Date().toISOString() };
    const url = URL.createObjectURL(new Blob([JSON.stringify(output, null, 2) + "\n"], { type: "application/json" }));
    const link = document.createElement("a"); link.href = url; link.download = "lobby-layout.json"; document.body.append(link); link.click(); link.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000); toast("Layout JSON download started.");
  });
  setZoom("fit"); updateStatus();
})();
