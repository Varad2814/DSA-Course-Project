(() => {
  'use strict';

  const CATEGORY_COLORS = {
    Academic: '#3b82f6',
    Food: '#f59e0b',
    Hostel: '#8b5cf6',
    Sports: '#10b981',
    Medical: '#ef4444',
    Parking: '#64748b',
    Admin: '#6366f1',
    Gate: '#14b8a6',
    General: '#71717a',
  };

  const state = {
    graph: { locations: [], paths: [], stats: { locations: 0, paths: 0, blocked: 0 } },
    selectedNodeId: null,
    hoverNodeId: null,
    hoverEdgeKey: null,
    draggingId: null,
    dragMoved: false,
    pickXYMode: false,

    // Route highlighting
    routeData: null,
    showShortest: true,
    showFewestHops: true,
    showDfsRoute: false,
    selectedAltIndex: null,

    // Visualiser
    visType: 'bfs',
    visData: null,
    visStep: -1,
    visTimer: null,

    // Trip
    tripStops: [],
    tripData: null,

    // Nearest
    nearestPath: null,

    // Analytics
    analyticsData: null,
    overlayBridges: false,
    overlayMst: false,

    // Background image
    bgImg: null,
    bgOpacity: 0.45,

    // Pickers selected IDs
    pickers: {
      routeFrom: null,
      routeTo: null,
      visStart: null,
      visEnd: null,
      tripStart: null,
      tripStop: null,
      nearestFrom: null,
      pathA: null,
      pathB: null,
      delLoc: null,
    },
  };

  let loadingCount = 0;

  // ---------- Helpers ----------
  function $(id) {
    return document.getElementById(id);
  }

  function catColor(kind) {
    return CATEGORY_COLORS[kind] || CATEGORY_COLORS.General;
  }

  function locById(id) {
    return state.graph.locations.find((l) => l.id === id) || null;
  }

  function locName(id) {
    const loc = locById(id);
    return loc ? loc.name : `#${id}`;
  }

  function edgeKey(a, b) {
    return a < b ? `${a}-${b}` : `${b}-${a}`;
  }

  function pathToPairs(path) {
    const set = new Set();
    if (!Array.isArray(path)) return set;
    for (let i = 0; i + 1 < path.length; i++) {
      set.add(edgeKey(path[i], path[i + 1]));
    }
    return set;
  }

  function escapeHtml(s) {
    return String(s)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;');
  }

  function toast(msg, type = 'ok') {
    const el = document.createElement('div');
    el.className = `toast ${type}`;
    el.textContent = msg;
    $('toastRegion').appendChild(el);
    setTimeout(() => el.remove(), 3400);
  }

  function setLoading(delta) {
    loadingCount = Math.max(0, loadingCount + delta);
    $('loadingIndicator').classList.toggle('hidden', loadingCount === 0);
  }

  async function api(url, opts = {}) {
    setLoading(1);
    try {
      const headers = opts.headers ? { ...opts.headers } : {};
      if (opts.body && typeof opts.body !== 'string') {
        headers['Content-Type'] = 'application/json';
        opts.body = JSON.stringify(opts.body);
      }
      const res = await fetch(url, { ...opts, headers });
      const ct = res.headers.get('content-type') || '';
      const payload = ct.includes('application/json') ? await res.json() : await res.text();
      if (!res.ok) {
        const msg = typeof payload === 'object' && payload && payload.error ? payload.error : `HTTP ${res.status}`;
        throw new Error(msg);
      }
      return payload;
    } finally {
      setLoading(-1);
    }
  }

  // ---------- Theme ----------
  function initTheme() {
    const saved = localStorage.getItem('campus_theme');
    const prefersLight = window.matchMedia && window.matchMedia('(prefers-color-scheme: light)').matches;
    const theme = saved || (prefersLight ? 'light' : 'dark');
    applyTheme(theme);
  }

  function applyTheme(theme) {
    document.documentElement.setAttribute('data-theme', theme);
    localStorage.setItem('campus_theme', theme);
    $('btnTheme').textContent = theme === 'dark' ? 'Light Mode' : 'Dark Mode';
    drawMap();
  }

  // ---------- Legend & Categories ----------
  function renderLegend() {
    const leg = $('categoryLegend');
    leg.innerHTML = '';
    Object.entries(CATEGORY_COLORS).forEach(([cat, color]) => {
      if (cat === 'General') return;
      const item = document.createElement('span');
      item.className = 'legend-item';
      item.innerHTML = `<span class="legend-dot" style="background:${color}"></span>${escapeHtml(cat)}`;
      leg.appendChild(item);
    });
  }

  function refreshCategoryOptions() {
    const sel = $('nearestCategory');
    const prev = sel.value;
    const cats = new Set(['Food', 'Medical', 'Parking', 'Sports', 'Hostel', 'Academic', 'Admin', 'Gate']);
    state.graph.locations.forEach((l) => cats.add(l.kind));
    sel.innerHTML = '';
    [...cats].forEach((c) => {
      const opt = document.createElement('option');
      opt.value = c;
      opt.textContent = c;
      sel.appendChild(opt);
    });
    if (prev && cats.has(prev)) sel.value = prev;
  }

  // ---------- Graph Refresh ----------
  async function loadGraph() {
    const data = await api('/api/graph');
    state.graph = data;
    $('statLocs').textContent = data.stats.locations;
    $('statPaths').textContent = data.stats.paths;
    $('statBlocked').textContent = data.stats.blocked;
    refreshCategoryOptions();

    // Clean up deleted IDs from pickers & stops
    Object.keys(state.pickers).forEach((k) => {
      if (state.pickers[k] !== null && !locById(state.pickers[k])) {
        state.pickers[k] = null;
      }
    });
    state.tripStops = state.tripStops.filter((id) => Boolean(locById(id)));
    renderTripStops();

    if (state.selectedNodeId !== null && !locById(state.selectedNodeId)) {
      closeNodePopover();
    } else if (state.selectedNodeId !== null) {
      openNodePopover(state.selectedNodeId);
    }

    // Default picker presets on initial empty state
    if (state.pickers.routeFrom === null && locById(0)) setPickerValue('routeFrom', 0);
    if (state.pickers.routeTo === null && locById(7)) setPickerValue('routeTo', 7);
    if (state.pickers.visStart === null && locById(0)) setPickerValue('visStart', 0);
    if (state.pickers.visEnd === null && locById(7)) setPickerValue('visEnd', 7);
    if (state.pickers.tripStart === null && locById(0)) setPickerValue('tripStart', 0);
    if (state.pickers.nearestFrom === null && locById(2)) setPickerValue('nearestFrom', 2);

    drawMap();
  }

  // ---------- Autocomplete Pickers ----------
  const PICKER_CONFIG = {
    routeFrom: { input: 'routeFromInput', drop: 'routeFromDrop' },
    routeTo: { input: 'routeToInput', drop: 'routeToDrop' },
    visStart: { input: 'visStartInput', drop: 'visStartDrop' },
    visEnd: { input: 'visEndInput', drop: 'visEndDrop' },
    tripStart: { input: 'tripStartInput', drop: 'tripStartDrop' },
    tripStop: { input: 'tripAddStopInput', drop: 'tripStopDrop' },
    nearestFrom: { input: 'nearestFromInput', drop: 'nearestFromDrop' },
    pathA: { input: 'pathAInput', drop: 'pathADrop' },
    pathB: { input: 'pathBInput', drop: 'pathBDrop' },
    delLoc: { input: 'delLocInput', drop: 'delLocDrop' },
  };

  function setPickerValue(key, id) {
    state.pickers[key] = id;
    const cfg = PICKER_CONFIG[key];
    if (!cfg) return;
    const loc = id !== null ? locById(id) : null;
    $(cfg.input).value = loc ? loc.name : '';
    $(cfg.drop).classList.add('hidden');
  }

  function closeAllDropdowns() {
    Object.values(PICKER_CONFIG).forEach((cfg) => {
      $(cfg.drop).classList.add('hidden');
    });
  }

  function setupAutocomplete(key) {
    const cfg = PICKER_CONFIG[key];
    const input = $(cfg.input);
    const drop = $(cfg.drop);
    let activeIdx = -1;
    let items = [];
    let reqSeq = 0;

    function renderDropdown(matches, hintMsg) {
      items = matches;
      activeIdx = -1;
      drop.innerHTML = '';
      if (hintMsg) {
        const hint = document.createElement('div');
        hint.className = 'ac-hint';
        hint.textContent = hintMsg;
        drop.appendChild(hint);
      }
      matches.forEach((loc, idx) => {
        const div = document.createElement('div');
        div.className = 'ac-item';
        div.setAttribute('role', 'option');
        div.innerHTML = `<span>${escapeHtml(loc.name)}</span><span class="ac-meta">[${loc.id}] ${escapeHtml(loc.kind)}</span>`;
        div.addEventListener('mousedown', (ev) => {
          ev.preventDefault();
          setPickerValue(key, loc.id);
        });
        div.addEventListener('mouseenter', () => {
          activeIdx = idx;
          highlightActive();
        });
        drop.appendChild(div);
      });
      drop.classList.toggle('hidden', matches.length === 0 && !hintMsg);
    }

    function highlightActive() {
      const children = drop.querySelectorAll('.ac-item');
      children.forEach((el, i) => el.classList.toggle('active', i === activeIdx));
    }

    async function updateList() {
      const q = input.value.trim();
      if (!q) {
        renderDropdown(state.graph.locations.slice(0, 12), null);
        return;
      }
      const ql = q.toLowerCase();
      const local = state.graph.locations.filter(
        (l) => l.name.toLowerCase().includes(ql) || String(l.id) === ql
      );
      if (local.length > 0) {
        renderDropdown(local.slice(0, 12), null);
      }

      const seq = ++reqSeq;
      try {
        const res = await fetch(`/api/resolve?q=${encodeURIComponent(q)}`);
        if (!res.ok || seq !== reqSeq) return;
        const data = await res.json();
        if (data.status === 'Ok') {
          const exact = locById(data.id);
          if (exact) {
            state.pickers[key] = exact.id;
            if (local.length === 0) renderDropdown([exact], null);
          }
        } else if (data.status === 'Ambiguous') {
          renderDropdown(data.suggestions, 'Multiple matches:');
        } else if (data.status === 'NotFound' && data.suggestions.length > 0) {
          renderDropdown(data.suggestions, `Did you mean "${data.suggestions[0].name}"?`);
        } else if (local.length === 0) {
          renderDropdown([], 'No matching location found.');
        }
      } catch {
        // Fallback to local filtering silently
      }
    }

    input.addEventListener('focus', updateList);
    input.addEventListener('input', () => {
      state.pickers[key] = null;
      updateList();
    });
    input.addEventListener('keydown', (e) => {
      const count = items.length;
      if (e.key === 'ArrowDown' && count > 0) {
        e.preventDefault();
        activeIdx = (activeIdx + 1) % count;
        highlightActive();
      } else if (e.key === 'ArrowUp' && count > 0) {
        e.preventDefault();
        activeIdx = (activeIdx - 1 + count) % count;
        highlightActive();
      } else if (e.key === 'Enter' && !drop.classList.contains('hidden')) {
        if (activeIdx >= 0 && items[activeIdx]) {
          e.preventDefault();
          setPickerValue(key, items[activeIdx].id);
        } else if (items.length === 1) {
          e.preventDefault();
          setPickerValue(key, items[0].id);
        }
      } else if (e.key === 'Escape') {
        drop.classList.add('hidden');
      }
    });
    input.addEventListener('blur', () => {
      setTimeout(() => drop.classList.add('hidden'), 140);
    });
  }

  async function resolvePickerId(key, label) {
    if (state.pickers[key] !== null && locById(state.pickers[key])) {
      return state.pickers[key];
    }
    const q = $(PICKER_CONFIG[key].input).value.trim();
    if (!q) throw new Error(`Please select a ${label} location.`);
    const res = await api(`/api/resolve?q=${encodeURIComponent(q)}`);
    if (res.status === 'Ok' && locById(res.id)) {
      setPickerValue(key, res.id);
      return res.id;
    }
    if (res.status === 'Ambiguous') {
      throw new Error(`"${q}" is ambiguous (${res.suggestions.map((s) => s.name).join(', ')}).`);
    }
    if (res.suggestions && res.suggestions.length > 0) {
      throw new Error(`"${q}" not found. Did you mean "${res.suggestions[0].name}"?`);
    }
    throw new Error(`Location "${q}" not found.`);
  }

  // ---------- Canvas Map Rendering & Interaction ----------
  function getCanvasMetrics() {
    const canvas = $('mapCanvas');
    const rect = canvas.getBoundingClientRect();
    const pad = 44;
    const w = Math.max(rect.width, 1);
    const h = Math.max(rect.height, 1);
    return { canvas, w, h, pad, innerW: Math.max(w - pad * 2, 1), innerH: Math.max(h - pad * 2, 1) };
  }

  function toScreen(nx, ny, m) {
    return {
      x: m.pad + nx * m.innerW,
      y: m.pad + ny * m.innerH,
    };
  }

  function toNorm(sx, sy, m) {
    return {
      x: Math.min(1, Math.max(0, (sx - m.pad) / m.innerW)),
      y: Math.min(1, Math.max(0, (sy - m.pad) / m.innerH)),
    };
  }

  function distPointToSeg(px, py, x1, y1, x2, y2) {
    const dx = x2 - x1;
    const dy = y2 - y1;
    const lenSq = dx * dx + dy * dy;
    if (lenSq === 0) return Math.hypot(px - x1, py - y1);
    let t = ((px - x1) * dx + (py - y1) * dy) / lenSq;
    t = Math.max(0, Math.min(1, t));
    return Math.hypot(px - (x1 + t * dx), py - (y1 + t * dy));
  }

  function getOverlayEdgeSets() {
    const styles = getComputedStyle(document.documentElement);
    const edgeColor = styles.getPropertyValue('--edge-color').trim() || '#64748b';

    const shortestSet = state.routeData && state.routeData.reachable && state.showShortest
      ? pathToPairs(state.routeData.shortest) : new Set();
    const hopsSet = state.routeData && state.routeData.reachable && state.showFewestHops
      ? pathToPairs(state.routeData.fewestHops) : new Set();
    const dfsSet = state.routeData && state.routeData.reachable && state.showDfsRoute
      ? pathToPairs(state.routeData.firstFoundDfs) : new Set();

    let altSet = new Set();
    if (state.routeData && state.selectedAltIndex !== null && state.routeData.allRoutes[state.selectedAltIndex]) {
      altSet = pathToPairs(state.routeData.allRoutes[state.selectedAltIndex].path);
    }

    const tripSet = new Set();
    if (state.tripData && Array.isArray(state.tripData.legs)) {
      state.tripData.legs.forEach((leg) => {
        pathToPairs(leg.path).forEach((k) => tripSet.add(k));
      });
    }

    const nearestSet = state.nearestPath ? pathToPairs(state.nearestPath) : new Set();

    const bridgeSet = new Set();
    const artSet = new Set();
    const mstSet = new Set();
    if (state.analyticsData) {
      if (state.overlayBridges) {
        state.analyticsData.bridges.forEach((b) => bridgeSet.add(edgeKey(b.u, b.v)));
        state.analyticsData.articulationPoints.forEach((id) => artSet.add(id));
      }
      if (state.overlayMst) {
        state.analyticsData.mstEdges.forEach((e) => mstSet.add(edgeKey(e.u, e.v)));
      }
    }

    return { edgeColor, shortestSet, hopsSet, dfsSet, altSet, tripSet, nearestSet, bridgeSet, artSet, mstSet };
  }

  function getVisualiserNodeState() {
    const visited = new Set();
    const frontier = new Set();
    let current = null;
    if (state.visData && state.visStep >= 0 && state.visData.trace && state.visData.trace.length > 0) {
      const idx = Math.min(state.visStep, state.visData.trace.length - 1);
      for (let i = 0; i < idx; i++) visited.add(state.visData.trace[i].node);
      const step = state.visData.trace[idx];
      current = step.node;
      visited.add(current);
      if (Array.isArray(step.frontier)) {
        step.frontier.forEach((id) => frontier.add(id));
      }
    }
    return { visited, frontier, current };
  }

  function drawMap() {
    const m = getCanvasMetrics();
    const dpr = window.devicePixelRatio || 1;
    if (m.canvas.width !== Math.round(m.w * dpr) || m.canvas.height !== Math.round(m.h * dpr)) {
      m.canvas.width = Math.round(m.w * dpr);
      m.canvas.height = Math.round(m.h * dpr);
    }
    const ctx = m.canvas.getContext('2d');
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);

    const styles = getComputedStyle(document.documentElement);
    const canvasBg = styles.getPropertyValue('--canvas-bg').trim() || '#0b1220';
    const gridLine = styles.getPropertyValue('--grid-line').trim() || 'rgba(148,163,184,0.08)';
    const textCol = styles.getPropertyValue('--text').trim() || '#f1f5f9';
    const labelBg = styles.getPropertyValue('--edge-label-bg').trim() || 'rgba(15,23,42,0.9)';

    ctx.fillStyle = canvasBg;
    ctx.fillRect(0, 0, m.w, m.h);

    // Subtle grid
    ctx.strokeStyle = gridLine;
    ctx.lineWidth = 1;
    for (let x = 0; x < m.w; x += 40) {
      ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, m.h); ctx.stroke();
    }
    for (let y = 0; y < m.h; y += 40) {
      ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(m.w, y); ctx.stroke();
    }

    // Optional uploaded campus background image
    if (state.bgImg) {
      ctx.save();
      ctx.globalAlpha = state.bgOpacity;
      ctx.drawImage(state.bgImg, m.pad * 0.5, m.pad * 0.5, m.w - m.pad, m.h - m.pad);
      ctx.restore();
    }

    const sets = getOverlayEdgeSets();
    const vis = getVisualiserNodeState();

    // Draw edges
    state.graph.paths.forEach((p) => {
      const a = locById(p.a);
      const b = locById(p.b);
      if (!a || !b) return;
      const pa = toScreen(a.x, a.y, m);
      const pb = toScreen(b.x, b.y, m);
      const k = edgeKey(p.a, p.b);
      const isHover = state.hoverEdgeKey === k;

      // Base edge
      ctx.save();
      if (p.blocked) {
        ctx.strokeStyle = '#ef4444';
        ctx.lineWidth = isHover ? 4 : 2.5;
        ctx.setLineDash([7, 5]);
      } else {
        ctx.strokeStyle = sets.edgeColor;
        ctx.lineWidth = isHover ? 4 : 2;
      }
      ctx.beginPath();
      ctx.moveTo(pa.x, pa.y);
      ctx.lineTo(pb.x, pb.y);
      ctx.stroke();
      ctx.restore();

      // Overlay route / MST / bridge layers
      const overlays = [];
      if (!p.blocked) {
        if (sets.mstSet.has(k)) overlays.push({ color: '#3b82f6', width: 5, offset: 0 });
        if (sets.bridgeSet.has(k)) overlays.push({ color: '#ef4444', width: 5, offset: 0 });
        if (sets.dfsSet.has(k)) overlays.push({ color: '#eab308', width: 4, offset: 4 });
        if (sets.hopsSet.has(k)) overlays.push({ color: '#06b6d4', width: 4.5, offset: -4 });
        if (sets.shortestSet.has(k)) overlays.push({ color: '#22c55e', width: 5.5, offset: 0 });
        if (sets.altSet.has(k)) overlays.push({ color: '#ec4899', width: 5, offset: 0 });
        if (sets.tripSet.has(k)) overlays.push({ color: '#a855f7', width: 5, offset: 0 });
        if (sets.nearestSet.has(k)) overlays.push({ color: '#10b981', width: 5, offset: 0 });
      }

      if (overlays.length > 0) {
        const dx = pb.x - pa.x;
        const dy = pb.y - pa.y;
        const len = Math.hypot(dx, dy) || 1;
        const nx = -dy / len;
        const ny = dx / len;
        overlays.forEach((ov) => {
          ctx.save();
          ctx.strokeStyle = ov.color;
          ctx.lineWidth = ov.width;
          ctx.lineCap = 'round';
          ctx.beginPath();
          ctx.moveTo(pa.x + nx * ov.offset, pa.y + ny * ov.offset);
          ctx.lineTo(pb.x + nx * ov.offset, pb.y + ny * ov.offset);
          ctx.stroke();
          ctx.restore();
        });
      }

      // Edge distance pill
      const mx = (pa.x + pb.x) / 2;
      const my = (pa.y + pb.y) / 2;
      const lbl = p.blocked ? `${p.w}m ✕` : `${p.w}m`;
      ctx.font = '600 11px Inter, system-ui, sans-serif';
      const tw = ctx.measureText(lbl).width;
      ctx.fillStyle = labelBg;
      ctx.beginPath();
      ctx.roundRect(mx - tw / 2 - 5, my - 9, tw + 10, 18, 5);
      ctx.fill();
      ctx.fillStyle = p.blocked ? '#ef4444' : textCol;
      ctx.textAlign = 'center';
      ctx.textBaseline = 'middle';
      ctx.fillText(lbl, mx, my);
    });

    // Trip order badge lookup
    const tripIndexMap = new Map();
    if (state.tripData && Array.isArray(state.tripData.visitOrder)) {
      state.tripData.visitOrder.forEach((id, idx) => {
        if (!tripIndexMap.has(id)) tripIndexMap.set(id, []);
        tripIndexMap.get(id).push(idx + 1);
      });
    }

    // Draw nodes
    state.graph.locations.forEach((loc) => {
      const pos = toScreen(loc.x, loc.y, m);
      const isSelected = state.selectedNodeId === loc.id;
      const isHover = state.hoverNodeId === loc.id;
      const isArt = sets.artSet.has(loc.id);
      const isCurrent = vis.current === loc.id;
      const isVisited = vis.visited.has(loc.id);
      const isFrontier = vis.frontier.has(loc.id);
      const r = isSelected || isHover || isCurrent ? 14 : 12;

      // Outer ring for visualiser / articulation / selection
      if (isCurrent || isFrontier || isVisited || isArt || isSelected) {
        ctx.save();
        ctx.beginPath();
        ctx.arc(pos.x, pos.y, r + 5, 0, Math.PI * 2);
        if (isCurrent) ctx.strokeStyle = '#f97316';
        else if (isFrontier) ctx.strokeStyle = '#06b6d4';
        else if (isVisited) ctx.strokeStyle = '#22c55e';
        else if (isArt) ctx.strokeStyle = '#ef4444';
        else ctx.strokeStyle = '#38bdf8';
        ctx.lineWidth = isCurrent || isSelected ? 3 : 2.5;
        ctx.stroke();
        ctx.restore();
      }

      // Node fill circle
      ctx.beginPath();
      ctx.arc(pos.x, pos.y, r, 0, Math.PI * 2);
      ctx.fillStyle = catColor(loc.kind);
      ctx.fill();
      ctx.lineWidth = 2;
      ctx.strokeStyle = '#ffffff';
      ctx.stroke();

      // Node ID inside circle
      ctx.fillStyle = '#ffffff';
      ctx.font = '700 10px Inter, system-ui, sans-serif';
      ctx.textAlign = 'center';
      ctx.textBaseline = 'middle';
      ctx.fillText(String(loc.id), pos.x, pos.y);

      // Node label below circle
      ctx.font = '600 12px Inter, system-ui, sans-serif';
      const tw = ctx.measureText(loc.name).width;
      ctx.fillStyle = labelBg;
      ctx.beginPath();
      ctx.roundRect(pos.x - tw / 2 - 6, pos.y + r + 5, tw + 12, 19, 6);
      ctx.fill();
      ctx.fillStyle = textCol;
      ctx.fillText(loc.name, pos.x, pos.y + r + 14.5);

      // Trip visit order badge
      if (tripIndexMap.has(loc.id)) {
        const ordLbl = tripIndexMap.get(loc.id).join(',');
        ctx.fillStyle = '#a855f7';
        ctx.beginPath();
        ctx.arc(pos.x + r, pos.y - r, 9, 0, Math.PI * 2);
        ctx.fill();
        ctx.fillStyle = '#fff';
        ctx.font = '700 9px Inter, system-ui, sans-serif';
        ctx.fillText(ordLbl, pos.x + r, pos.y - r);
      }
    });
  }

  function hitTestNode(sx, sy, m) {
    for (let i = state.graph.locations.length - 1; i >= 0; i--) {
      const loc = state.graph.locations[i];
      const pos = toScreen(loc.x, loc.y, m);
      if (Math.hypot(sx - pos.x, sy - pos.y) <= 17) return loc;
    }
    return null;
  }

  function hitTestEdge(sx, sy, m) {
    let best = null;
    let bestD = 10;
    state.graph.paths.forEach((p) => {
      const a = locById(p.a);
      const b = locById(p.b);
      if (!a || !b) return;
      const pa = toScreen(a.x, a.y, m);
      const pb = toScreen(b.x, b.y, m);
      const d = distPointToSeg(sx, sy, pa.x, pa.y, pb.x, pb.y);
      if (d < bestD) {
        bestD = d;
        best = p;
      }
    });
    return best;
  }

  function openNodePopover(id) {
    const loc = locById(id);
    if (!loc) return;
    state.selectedNodeId = id;
    const pop = $('nodePopover');
    pop.classList.remove('hidden');
    pop.innerHTML = `
      <div class="node-popover-head">
        <div>
          <strong>[${loc.id}] ${escapeHtml(loc.name)}</strong>
          <div class="route-meta">${escapeHtml(loc.kind)} • (${loc.x.toFixed(2)}, ${loc.y.toFixed(2)})</div>
        </div>
        <button type="button" class="btn btn-ghost btn-sm" id="popClose">✕</button>
      </div>
      <div class="node-popover-grid">
        <button type="button" class="btn btn-secondary btn-sm" id="popSetFrom">Set From</button>
        <button type="button" class="btn btn-secondary btn-sm" id="popSetTo">Set To</button>
        <button type="button" class="btn btn-secondary btn-sm" id="popAddStop">+ Trip Stop</button>
        <button type="button" class="btn btn-secondary btn-sm" id="popRunBfs">Run BFS</button>
        <button type="button" class="btn btn-secondary btn-sm" id="popRename">Rename</button>
        <button type="button" class="btn btn-danger btn-sm" id="popDelete">Delete</button>
      </div>
    `;
    $('popClose').onclick = closeNodePopover;
    $('popSetFrom').onclick = () => {
      setPickerValue('routeFrom', id);
      switchTab('route');
      toast(`Route From set to ${loc.name}`);
    };
    $('popSetTo').onclick = () => {
      setPickerValue('routeTo', id);
      switchTab('route');
      toast(`Route To set to ${loc.name}`);
    };
    $('popAddStop').onclick = () => {
      addTripStop(id);
      switchTab('trip');
    };
    $('popRunBfs').onclick = () => {
      setPickerValue('visStart', id);
      $('visAlgo').value = 'bfs';
      $('visEndField').classList.add('hidden');
      switchTab('visualiser');
      loadVisualiserTrace();
    };
    $('popRename').onclick = async () => {
      const next = window.prompt('New location name:', loc.name);
      if (next === null) return;
      try {
        await api(`/api/location/${id}`, { method: 'PATCH', body: { name: next } });
        toast('Location renamed.');
        await loadGraph();
      } catch (err) {
        toast(err.message, 'err');
      }
    };
    $('popDelete').onclick = async () => {
      try {
        await api(`/api/location/${id}`, { method: 'DELETE' });
        toast(`Removed ${loc.name}.`);
        closeNodePopover();
        await loadGraph();
      } catch (err) {
        toast(err.message, 'err');
      }
    };
    drawMap();
  }

  function closeNodePopover() {
    state.selectedNodeId = null;
    $('nodePopover').classList.add('hidden');
    drawMap();
  }

  function setupCanvasEvents() {
    const canvas = $('mapCanvas');

    canvas.addEventListener('pointerdown', (e) => {
      const rect = canvas.getBoundingClientRect();
      const sx = e.clientX - rect.left;
      const sy = e.clientY - rect.top;
      const m = getCanvasMetrics();

      if (state.pickXYMode) {
        const norm = toNorm(sx, sy, m);
        $('addLocX').value = norm.x.toFixed(3);
        $('addLocY').value = norm.y.toFixed(3);
        state.pickXYMode = false;
        $('btnPlaceOnMap').textContent = 'Pick XY on Map';
        $('canvasHint').textContent = 'Drag nodes to move • Click node to inspect • Click edge to block/unblock';
        toast(`Coordinates picked: (${norm.x.toFixed(2)}, ${norm.y.toFixed(2)})`);
        return;
      }

      const hit = hitTestNode(sx, sy, m);
      if (hit) {
        state.draggingId = hit.id;
        state.dragMoved = false;
        canvas.setPointerCapture(e.pointerId);
      }
    });

    canvas.addEventListener('pointermove', (e) => {
      const rect = canvas.getBoundingClientRect();
      const sx = e.clientX - rect.left;
      const sy = e.clientY - rect.top;
      const m = getCanvasMetrics();

      if (state.draggingId !== null) {
        const loc = locById(state.draggingId);
        if (!loc) return;
        const norm = toNorm(sx, sy, m);
        loc.x = norm.x;
        loc.y = norm.y;
        state.dragMoved = true;
        drawMap();
        return;
      }

      const node = hitTestNode(sx, sy, m);
      const edge = node ? null : hitTestEdge(sx, sy, m);
      const nextNodeId = node ? node.id : null;
      const nextEdgeKey = edge ? edgeKey(edge.a, edge.b) : null;
      if (nextNodeId !== state.hoverNodeId || nextEdgeKey !== state.hoverEdgeKey) {
        state.hoverNodeId = nextNodeId;
        state.hoverEdgeKey = nextEdgeKey;
        canvas.style.cursor = state.pickXYMode ? 'crosshair' : node ? 'grab' : edge ? 'pointer' : 'default';
        drawMap();
      }
    });

    canvas.addEventListener('pointerup', async (e) => {
      const rect = canvas.getBoundingClientRect();
      const sx = e.clientX - rect.left;
      const sy = e.clientY - rect.top;
      const m = getCanvasMetrics();

      if (state.draggingId !== null) {
        const id = state.draggingId;
        const moved = state.dragMoved;
        state.draggingId = null;
        state.dragMoved = false;
        if (canvas.hasPointerCapture(e.pointerId)) {
          canvas.releasePointerCapture(e.pointerId);
        }
        if (moved) {
          const loc = locById(id);
          if (loc) {
            try {
              await api(`/api/location/${id}`, {
                method: 'PATCH',
                body: { x: loc.x, y: loc.y },
              });
              if (state.selectedNodeId === id) openNodePopover(id);
            } catch (err) {
              toast(err.message, 'err');
              await loadGraph();
            }
          }
        } else {
          openNodePopover(id);
        }
        return;
      }

      const edge = hitTestEdge(sx, sy, m);
      if (edge) {
        try {
          const res = await api('/api/path/block', {
            method: 'POST',
            body: { a: edge.a, b: edge.b },
          });
          toast(
            `${locName(edge.a)} — ${locName(edge.b)} ${res.blocked ? 'BLOCKED' : 'reopened'}.`
          );
          await loadGraph();
          if (state.routeData) await runFindRoute();
          if (state.analyticsData) await runAnalytics();
        } catch (err) {
          toast(err.message, 'err');
        }
      } else {
        closeNodePopover();
      }
    });

    window.addEventListener('resize', drawMap);
  }

  // ---------- Tabs & Drawer ----------
  function switchTab(name) {
    document.querySelectorAll('.tab').forEach((t) => {
      const active = t.dataset.tab === name;
      t.classList.toggle('active', active);
      t.setAttribute('aria-selected', active ? 'true' : 'false');
    });
    document.querySelectorAll('.tab-panel').forEach((p) => {
      p.classList.toggle('active', p.id === `panel-${name}`);
    });
  }

  function setDrawer(title, badge, html) {
    $('drawerTitle').textContent = title;
    $('drawerBadge').textContent = badge;
    $('drawerBody').innerHTML = html;
  }

  // ---------- Feature 1: Route Finder ----------
  async function runFindRoute() {
    try {
      const from = await resolvePickerId('routeFrom', 'From');
      const to = await resolvePickerId('routeTo', 'To');
      const data = await api(`/api/route?from=${from}&to=${to}`);
      state.routeData = data;
      state.selectedAltIndex = null;
      state.tripData = null;
      state.nearestPath = null;
      renderRouteResults(data);
      drawMap();
    } catch (err) {
      toast(err.message, 'err');
    }
  }

  function renderRouteResults(data) {
    const out = $('routeResults');
    if (data.sameLocation) {
      out.innerHTML = `<div class="route-card shortest"><strong>Already there</strong><div class="route-meta">Origin and destination are both ${escapeHtml(locName(data.from))}.</div></div>`;
      setDrawer('Turn-by-Turn Directions', '0 m', '<div class="empty-state">Already at destination.</div>');
      return;
    }
    if (!data.reachable) {
      out.innerHTML = `<div class="route-card" style="border-left-color:#ef4444">
        <strong>No route found</strong>
        <div class="route-meta">${data.blockedCount > 0 ? `${data.blockedCount} path(s) currently blocked. Click a red dashed edge on the map to reopen.` : 'These locations belong to disconnected components.'}</div>
      </div>`;
      setDrawer('Turn-by-Turn Directions', 'Unreachable', '<div class="empty-state">No reachable path between selected locations.</div>');
      return;
    }

    const fmtPath = (arr) => arr.map((id) => escapeHtml(locName(id))).join(' → ');
    out.innerHTML = `
      <div class="card">
        <div class="toggle-group">
          <label class="checkbox-row"><input type="checkbox" id="chkShowShortest" ${state.showShortest ? 'checked' : ''}/><span>Shortest (Green)</span></label>
          <label class="checkbox-row"><input type="checkbox" id="chkShowHops" ${state.showFewestHops ? 'checked' : ''}/><span>Fewest Hops (Cyan)</span></label>
          <label class="checkbox-row"><input type="checkbox" id="chkShowDfs" ${state.showDfsRoute ? 'checked' : ''}/><span>DFS First Found (Yellow)</span></label>
        </div>
      </div>
      <div class="route-card shortest">
        <div class="route-card-head"><span>Shortest (Dijkstra)</span><span class="badge">${data.distance} m • ${escapeHtml(data.eta)}</span></div>
        <div class="route-path">${fmtPath(data.shortest)}</div>
        <div class="route-meta">${data.shortest.length - 1} hop(s)</div>
      </div>
      <div class="route-card hops">
        <div class="route-card-head"><span>Fewest Hops (BFS)</span><span class="badge">${data.fewestHopsDistance} m • ${escapeHtml(data.fewestHopsEta)}</span></div>
        <div class="route-path">${fmtPath(data.fewestHops)}</div>
        <div class="route-meta">${data.fewestHops.length - 1} hop(s)</div>
      </div>
      <div class="route-card dfs">
        <div class="route-card-head"><span>First Route (DFS)</span><span class="badge">${data.firstFoundDfsDistance} m • ${escapeHtml(data.firstFoundDfsEta)}</span></div>
        <div class="route-path">${fmtPath(data.firstFoundDfs)}</div>
        <div class="route-meta">${data.firstFoundDfs.length - 1} hop(s) — not guaranteed optimal</div>
      </div>
      <div class="card">
        <div class="vis-header">
          <h3>Alternative Simple Routes</h3>
          <span class="badge">${data.totalRoutes}${data.capped ? '+' : ''} found</span>
        </div>
        <div class="route-meta" style="margin-bottom:6px">Showing top ${data.allRoutes.length}${data.capped ? ' (backtracking cap reached)' : ''}. Click any route to highlight it.</div>
        <div id="altRoutesList" class="results-stack"></div>
      </div>
    `;

    $('chkShowShortest').onchange = (e) => { state.showShortest = e.target.checked; drawMap(); };
    $('chkShowHops').onchange = (e) => { state.showFewestHops = e.target.checked; drawMap(); };
    $('chkShowDfs').onchange = (e) => { state.showDfsRoute = e.target.checked; drawMap(); };

    const altList = $('altRoutesList');
    data.allRoutes.forEach((rt, idx) => {
      const card = document.createElement('div');
      card.className = `route-card alt${state.selectedAltIndex === idx ? ' selected' : ''}`;
      card.tabIndex = 0;
      card.innerHTML = `
        <div class="route-card-head"><span>#${idx + 1}</span><span class="badge">${rt.distance} m • ${escapeHtml(rt.eta)}</span></div>
        <div class="route-path">${fmtPath(rt.path)}</div>
      `;
      const selectAlt = () => {
        state.selectedAltIndex = state.selectedAltIndex === idx ? null : idx;
        renderRouteResults(data);
        drawMap();
      };
      card.onclick = selectAlt;
      card.onkeydown = (e) => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); selectAlt(); } };
      altList.appendChild(card);
    });

    const turnsHtml = `<ol class="turn-list">
      ${data.turnByTurn.map((t) => `<li>Walk <strong>${t.distance} m</strong> from ${escapeHtml(locName(t.from))} to <strong>${escapeHtml(locName(t.to))}</strong></li>`).join('')}
    </ol>`;
    setDrawer(`Turn-by-Turn: ${locName(data.from)} → ${locName(data.to)}`, `${data.distance} m (${data.eta})`, turnsHtml);
  }

  // ---------- Feature 2: Algorithm Visualiser ----------
  function stopVisTimer() {
    if (state.visTimer) {
      clearInterval(state.visTimer);
      state.visTimer = null;
    }
    $('btnVisPlay').textContent = 'Play';
  }

  async function loadVisualiserTrace() {
    stopVisTimer();
    try {
      const algo = $('visAlgo').value;
      const start = await resolvePickerId('visStart', 'Start');
      let data;
      if (algo === 'bfs') {
        data = await api(`/api/bfs?start=${start}`);
      } else if (algo === 'dfs') {
        data = await api(`/api/dfs?start=${start}`);
      } else {
        const end = await resolvePickerId('visEnd', 'Target');
        data = await api(`/api/route?from=${start}&to=${end}`);
      }
      state.visType = algo;
      state.visData = data;
      state.visStep = data.trace && data.trace.length > 0 ? 0 : -1;
      updateVisualiserUI();
      drawMap();
    } catch (err) {
      toast(err.message, 'err');
    }
  }

  function updateVisualiserUI() {
    const trace = state.visData && state.visData.trace ? state.visData.trace : [];
    const total = trace.length;
    const stepIdx = state.visStep;
    $('visStepBadge').textContent = total > 0 ? `Step ${stepIdx + 1} / ${total}` : 'Step 0 / 0';
    $('btnVisPrev').disabled = total === 0 || stepIdx <= 0;
    $('btnVisNext').disabled = total === 0 || stepIdx >= total - 1;
    $('btnVisPlay').disabled = total === 0;
    $('btnVisReset').disabled = total === 0;

    if (!state.visData) return;

    if (state.visType === 'bfs') {
      const rings = new Map();
      state.visData.order.forEach((id) => {
        const lv = state.visData.level[id];
        if (!rings.has(lv)) rings.set(lv, []);
        rings.get(lv).push(locName(id));
      });
      $('visSummary').innerHTML = `
        <div class="route-card hops">
          <div class="route-card-head"><span>BFS Traversal</span><span class="badge">${state.visData.order.length} visited</span></div>
          <div class="route-path">${state.visData.order.map((id) => escapeHtml(locName(id))).join(' → ')}</div>
          <div class="route-meta">${state.visData.unreachable > 0 ? `${state.visData.unreachable} unreachable` : 'All locations reachable'}</div>
        </div>
        <div class="card">
          <h3>Hop Rings</h3>
          ${[...rings.entries()].map(([lv, names]) => `<div class="route-meta"><strong>Ring ${lv}:</strong> ${names.map(escapeHtml).join(', ')}</div>`).join('')}
        </div>
      `;
    } else if (state.visType === 'dfs') {
      $('visSummary').innerHTML = `
        <div class="route-card dfs">
          <div class="route-card-head"><span>DFS Traversal</span><span class="badge">${state.visData.same ? 'Stack == Recursion' : 'Mismatch'}</span></div>
          <div class="route-path"><strong>Recursive:</strong> ${state.visData.recursiveOrder.map((id) => escapeHtml(locName(id))).join(' → ')}</div>
          <div class="route-meta"><strong>Iterative:</strong> ${state.visData.iterativeOrder.map((id) => escapeHtml(locName(id))).join(' → ')}</div>
        </div>
      `;
    } else {
      $('visSummary').innerHTML = `
        <div class="route-card shortest">
          <div class="route-card-head"><span>Dijkstra Trace</span><span class="badge">${state.visData.reachable ? `${state.visData.distance} m` : 'Unreachable'}</span></div>
          <div class="route-path">${state.visData.reachable ? state.visData.shortest.map((id) => escapeHtml(locName(id))).join(' → ') : 'No path'}</div>
        </div>
      `;
    }

    if (total === 0 || stepIdx < 0) {
      setDrawer('Algorithm Step Trace', 'Empty', '<div class="empty-state">No trace steps recorded (e.g., origin == target).</div>');
      return;
    }

    const cur = trace[stepIdx];
    const frontierLabel = state.visType === 'bfs' ? 'Queue' : state.visType === 'dfs' ? 'Active Call Stack' : 'MinHeap Frontier';
    const frontierChips = (cur.frontier || []).length > 0
      ? cur.frontier.map((id) => `<span class="chip">${escapeHtml(locName(id))}</span>`).join('')
      : '<span class="route-meta">(empty)</span>';

    let extraHtml = '';
    if (state.visType === 'dijkstra' && Array.isArray(cur.distances)) {
      const changedSet = new Set((cur.distChanges || []).map((c) => c.node));
      const rows = state.graph.locations.map((loc) => {
        const d = cur.distances[loc.id];
        const ch = (cur.distChanges || []).find((c) => c.node === loc.id);
        return `<tr class="${changedSet.has(loc.id) ? 'changed' : ''}">
          <td>${escapeHtml(loc.name)}</td>
          <td>${d === null || d === undefined ? '∞' : `${d} m`}</td>
          <td>${ch ? `relaxed via ${escapeHtml(locName(ch.parent))}` : loc.id === cur.node ? 'popped' : ''}</td>
        </tr>`;
      }).join('');
      extraHtml = `<table class="data-table mt-sm"><thead><tr><th>Location</th><th>dist[]</th><th>Update</th></tr></thead><tbody>${rows}</tbody></table>`;
    }

    setDrawer(
      `${state.visType.toUpperCase()} Step ${stepIdx + 1}: Visit ${locName(cur.node)}`,
      state.visType === 'dijkstra' ? `dist = ${cur.level} m` : `level/depth = ${cur.level}`,
      `<div><strong>${frontierLabel}:</strong><div class="chip-row">${frontierChips}</div></div>${extraHtml}`
    );
  }

  // ---------- Feature 3: Trip Planner ----------
  function addTripStop(id) {
    if (state.tripStops.includes(id)) {
      toast(`${locName(id)} is already in the stops list.`, 'err');
      return;
    }
    if (state.tripStops.length >= 12) {
      toast('Max 12 stops allowed.', 'err');
      return;
    }
    state.tripStops.push(id);
    renderTripStops();
  }

  function renderTripStops() {
    const ul = $('tripStopsList');
    ul.innerHTML = '';
    if (state.tripStops.length === 0) {
      ul.innerHTML = '<li class="empty-state">No stops added yet.</li>';
      return;
    }
    state.tripStops.forEach((id, idx) => {
      const li = document.createElement('li');
      li.className = 'sortable-item';
      li.draggable = true;
      li.dataset.idx = String(idx);
      li.innerHTML = `
        <span><strong>#${idx + 1}</strong> ${escapeHtml(locName(id))}</span>
        <span class="sortable-controls">
          <button type="button" class="btn btn-ghost btn-sm" data-act="up" aria-label="Move up">↑</button>
          <button type="button" class="btn btn-ghost btn-sm" data-act="down" aria-label="Move down">↓</button>
          <button type="button" class="btn btn-ghost btn-sm" data-act="del" aria-label="Remove stop">✕</button>
        </span>
      `;
      li.querySelector('[data-act="up"]').onclick = () => {
        if (idx > 0) {
          [state.tripStops[idx - 1], state.tripStops[idx]] = [state.tripStops[idx], state.tripStops[idx - 1]];
          renderTripStops();
        }
      };
      li.querySelector('[data-act="down"]').onclick = () => {
        if (idx + 1 < state.tripStops.length) {
          [state.tripStops[idx + 1], state.tripStops[idx]] = [state.tripStops[idx], state.tripStops[idx + 1]];
          renderTripStops();
        }
      };
      li.querySelector('[data-act="del"]').onclick = () => {
        state.tripStops.splice(idx, 1);
        renderTripStops();
      };

      // Drag and drop reordering
      li.addEventListener('dragstart', (e) => {
        li.classList.add('dragging');
        e.dataTransfer.setData('text/plain', String(idx));
      });
      li.addEventListener('dragend', () => li.classList.remove('dragging'));
      li.addEventListener('dragover', (e) => e.preventDefault());
      li.addEventListener('drop', (e) => {
        e.preventDefault();
        const fromIdx = parseInt(e.dataTransfer.getData('text/plain'), 10);
        if (Number.isNaN(fromIdx) || fromIdx === idx) return;
        const [moved] = state.tripStops.splice(fromIdx, 1);
        state.tripStops.splice(idx, 0, moved);
        renderTripStops();
      });
      ul.appendChild(li);
    });
  }

  async function runPlanTrip() {
    try {
      const start = await resolvePickerId('tripStart', 'Start');
      const data = await api('/api/trip', {
        method: 'POST',
        body: { start, stops: state.tripStops, returnToStart: $('tripReturn').checked },
      });
      state.tripData = data;
      state.routeData = null;
      state.nearestPath = null;

      const orderStr = data.visitOrder.map((id) => escapeHtml(locName(id))).join(' → ');
      const legsHtml = data.legs.map((leg, i) => `
        <div class="route-meta"><strong>Leg ${i + 1} (${leg.distance} m):</strong> ${leg.path.map((id) => escapeHtml(locName(id))).join(' → ')}</div>
      `).join('');

      $('tripResults').innerHTML = `
        <div class="route-card" style="border-left-color:#a855f7">
          <div class="route-card-head"><span>Optimal Tour</span><span class="badge">${data.total} m • ${escapeHtml(data.eta)}</span></div>
          <div class="route-path">${orderStr}</div>
          <div class="route-meta">${data.saved > 0 ? `Typed order: ${data.naive} m — Saved ${data.saved} m (${data.savedPercent}%)` : 'Your typed order was already optimal!'}</div>
        </div>
        <div class="card"><h3>Legs</h3>${legsHtml}</div>
      `;

      setDrawer('Trip Plan Breakdown', `${data.total} m (${data.eta})`, legsHtml);
      drawMap();
    } catch (err) {
      toast(err.message, 'err');
    }
  }

  // ---------- Feature 4: Nearest Facility ----------
  async function runNearest() {
    try {
      const from = await resolvePickerId('nearestFrom', 'Origin');
      const category = $('nearestCategory').value;
      const data = await api(`/api/nearest?from=${from}&category=${encodeURIComponent(category)}`);
      if (data.hits.length === 0) {
        state.nearestPath = null;
        $('nearestResults').innerHTML = `<div class="empty-state">No reachable "${escapeHtml(category)}" facility found. Known: ${data.knownCategories.map(escapeHtml).join(', ')}</div>`;
      } else {
        state.nearestPath = data.hits[0].path;
        state.routeData = null;
        state.tripData = null;
        $('nearestResults').innerHTML = '';
        data.hits.forEach((h, idx) => {
          const card = document.createElement('div');
          card.className = 'route-card shortest';
          card.style.cursor = 'pointer';
          card.innerHTML = `
            <div class="route-card-head"><span>#${idx + 1} ${escapeHtml(h.name)}</span><span class="badge">${h.distance} m • ${escapeHtml(h.eta)}</span></div>
            <div class="route-path">${h.path.map((id) => escapeHtml(locName(id))).join(' → ')}</div>
          `;
          card.onclick = () => {
            state.nearestPath = h.path;
            drawMap();
          };
          $('nearestResults').appendChild(card);
        });
      }
      drawMap();
    } catch (err) {
      toast(err.message, 'err');
    }
  }

  // ---------- Feature 5: Analytics ----------
  async function runAnalytics() {
    try {
      const a = await api('/api/analytics');
      state.analyticsData = a;

      const bridgesHtml = a.bridges.length === 0
        ? '<div class="route-meta">None — campus has cycle redundancy.</div>'
        : a.bridges.map((b) => `<div class="route-meta">✖ ${escapeHtml(locName(b.u))} — ${escapeHtml(locName(b.v))} (${b.w} m)</div>`).join('');

      const artHtml = a.articulationPoints.length === 0
        ? '<div class="route-meta">None</div>'
        : a.articulationPoints.map((id) => `<div class="route-meta">⚠ ${escapeHtml(locName(id))}</div>`).join('');

      const mstHtml = a.mstEdges.map((e) => `<div class="route-meta">${escapeHtml(locName(e.u))} — ${escapeHtml(locName(e.v))} (${e.w} m)</div>`).join('');

      $('analyticsResults').innerHTML = `
        <div class="analytics-grid">
          <div class="metric-box"><span>Locations (V)</span><strong>${a.V}</strong></div>
          <div class="metric-box"><span>Paths (E / Active)</span><strong>${a.E} / ${a.activeEdges}</strong></div>
          <div class="metric-box"><span>Blocked Paths</span><strong>${a.blockedEdges}</strong></div>
          <div class="metric-box"><span>Components / Cycles</span><strong>${a.components} / ${a.cycles}</strong></div>
          <div class="metric-box"><span>Density / Avg Deg</span><strong>${a.density.toFixed(2)} / ${a.avgDegree.toFixed(2)}</strong></div>
          <div class="metric-box"><span>Busiest Hub</span><strong>${a.hubName ? `${escapeHtml(a.hubName)} (${a.hubDegree})` : '—'}</strong></div>
        </div>
        <div class="card"><h3>Critical Paths (Tarjan Bridges)</h3>${bridgesHtml}</div>
        <div class="card"><h3>Critical Locations (Articulation Points)</h3>${artHtml}</div>
        <div class="card">
          <div class="vis-header"><h3>Kruskal MST</h3><span class="badge">${a.mstLength} / ${a.totalLength} m</span></div>
          ${mstHtml}
        </div>
      `;
      drawMap();
    } catch (err) {
      toast(err.message, 'err');
    }
  }

  // ---------- Feature 6: Matrix ----------
  async function loadMatrix() {
    try {
      const data = await api('/api/allpairs');
      const mode = $('matrixMode').value;
      const n = data.ids.length;
      if (n === 0) {
        $('matrixResults').innerHTML = '<div class="empty-state">Graph is empty.</div>';
        return;
      }

      let maxVal = 1;
      if (mode === 'allpairs') {
        data.dist.forEach((row) => row.forEach((v) => { if (v !== null && v > maxVal) maxVal = v; }));
      } else {
        data.direct.forEach((row) => row.forEach((v) => { if (v > maxVal) maxVal = v; }));
      }

      let html = '<table class="matrix-table"><thead><tr><th></th>';
      data.ids.forEach((id, j) => { html += `<th title="${escapeHtml(data.names[j])}">${id}</th>`; });
      html += '</tr></thead><tbody>';

      for (let i = 0; i < n; i++) {
        html += `<tr><th class="row-label">${data.ids[i]} ${escapeHtml(data.names[i])}</th>`;
        for (let j = 0; j < n; j++) {
          if (mode === 'allpairs') {
            const v = data.dist[i][j];
            if (v === null) {
              html += `<td title="${escapeHtml(data.names[i])} → ${escapeHtml(data.names[j])}: unreachable" style="color:#ef4444">--</td>`;
            } else {
              const ratio = v / maxVal;
              const hue = Math.round(140 * (1 - ratio));
              const bg = i === j ? 'transparent' : `hsla(${hue}, 75%, 45%, 0.25)`;
              html += `<td title="${escapeHtml(data.names[i])} → ${escapeHtml(data.names[j])}: ${v} m" style="background:${bg}">${v}</td>`;
            }
          } else {
            const v = data.direct[i][j];
            if (v === -1) html += '<td>.</td>';
            else if (v === -2) html += '<td style="color:#ef4444">X</td>';
            else html += `<td>${v}</td>`;
          }
        }
        html += '</tr>';
      }
      html += '</tbody></table>';
      $('matrixResults').innerHTML = html;
    } catch (err) {
      toast(err.message, 'err');
    }
  }

  // ---------- Wire Events ----------
  function initUI() {
    initTheme();
    renderLegend();
    Object.keys(PICKER_CONFIG).forEach(setupAutocomplete);
    setupCanvasEvents();
    renderTripStops();

    // Tabs
    document.querySelectorAll('.tab').forEach((tab) => {
      tab.addEventListener('click', () => {
        switchTab(tab.dataset.tab);
        if (tab.dataset.tab === 'analytics' && !state.analyticsData) runAnalytics();
        if (tab.dataset.tab === 'matrix') loadMatrix();
      });
    });

    $('btnTheme').onclick = () => {
      const cur = document.documentElement.getAttribute('data-theme');
      applyTheme(cur === 'dark' ? 'light' : 'dark');
    };

    $('btnHelp').onclick = () => $('helpModal').classList.remove('hidden');
    $('btnCloseHelp').onclick = () => $('helpModal').classList.add('hidden');
    $('helpModal').onclick = (e) => { if (e.target === $('helpModal')) $('helpModal').classList.add('hidden'); };

    document.addEventListener('keydown', (e) => {
      if (e.key === 'Escape') {
        $('helpModal').classList.add('hidden');
        closeAllDropdowns();
        closeNodePopover();
        if (state.pickXYMode) {
          state.pickXYMode = false;
          $('btnPlaceOnMap').textContent = 'Pick XY on Map';
        }
      }
    });

    $('btnToggleDrawer').onclick = () => {
      const drawer = document.querySelector('.bottom-drawer');
      drawer.classList.toggle('collapsed');
      $('btnToggleDrawer').textContent = drawer.classList.contains('collapsed') ? 'Expand' : 'Collapse';
    };

    // Route tab
    $('btnSwapRoute').onclick = () => {
      const f = state.pickers.routeFrom;
      const t = state.pickers.routeTo;
      setPickerValue('routeFrom', t);
      setPickerValue('routeTo', f);
    };
    $('btnFindRoute').onclick = runFindRoute;

    // Visualiser tab
    $('visAlgo').onchange = () => {
      $('visEndField').classList.toggle('hidden', $('visAlgo').value !== 'dijkstra');
    };
    $('btnVisLoad').onclick = loadVisualiserTrace;
    $('btnVisPrev').onclick = () => {
      stopVisTimer();
      if (state.visStep > 0) {
        state.visStep--;
        updateVisualiserUI();
        drawMap();
      }
    };
    $('btnVisNext').onclick = () => {
      stopVisTimer();
      if (state.visData && state.visStep + 1 < state.visData.trace.length) {
        state.visStep++;
        updateVisualiserUI();
        drawMap();
      }
    };
    $('btnVisReset').onclick = () => {
      stopVisTimer();
      state.visStep = 0;
      updateVisualiserUI();
      drawMap();
    };
    $('btnVisPlay').onclick = () => {
      if (state.visTimer) {
        stopVisTimer();
        return;
      }
      if (!state.visData || state.visData.trace.length === 0) return;
      if (state.visStep >= state.visData.trace.length - 1) state.visStep = 0;
      $('btnVisPlay').textContent = 'Pause';
      const delay = parseInt($('visSpeed').value, 10) || 450;
      state.visTimer = setInterval(() => {
        if (!state.visData || state.visStep >= state.visData.trace.length - 1) {
          stopVisTimer();
          return;
        }
        state.visStep++;
        updateVisualiserUI();
        drawMap();
      }, delay);
    };
    $('visSpeed').oninput = () => {
      $('visSpeedLabel').textContent = `${$('visSpeed').value} ms`;
    };

    // Trip tab
    $('btnTripAddStop').onclick = async () => {
      try {
        const id = await resolvePickerId('tripStop', 'Stop');
        addTripStop(id);
        setPickerValue('tripStop', null);
      } catch (err) {
        toast(err.message, 'err');
      }
    };
    $('btnTripClearStops').onclick = () => {
      state.tripStops = [];
      state.tripData = null;
      renderTripStops();
      drawMap();
    };
    $('btnPlanTrip').onclick = runPlanTrip;

    // Nearest tab
    $('btnFindNearest').onclick = runNearest;

    // Analytics tab
    $('btnRefreshAnalytics').onclick = runAnalytics;
    $('chkOverlayBridges').onchange = (e) => {
      state.overlayBridges = e.target.checked;
      if (state.overlayBridges && !state.analyticsData) runAnalytics();
      else drawMap();
    };
    $('chkOverlayMst').onchange = (e) => {
      state.overlayMst = e.target.checked;
      if (state.overlayMst && !state.analyticsData) runAnalytics();
      else drawMap();
    };

    // Matrix tab
    $('btnRefreshMatrix').onclick = loadMatrix;
    $('matrixMode').onchange = loadMatrix;

    // Edit & I/O tab
    $('btnPlaceOnMap').onclick = () => {
      state.pickXYMode = !state.pickXYMode;
      $('btnPlaceOnMap').textContent = state.pickXYMode ? 'Cancel Pick' : 'Pick XY on Map';
      $('canvasHint').textContent = state.pickXYMode
        ? 'Click anywhere on the map canvas to capture (x, y) coordinates'
        : 'Drag nodes to move • Click node to inspect • Click edge to block/unblock';
    };

    $('btnAddLocation').onclick = async () => {
      const name = $('addLocName').value.trim();
      const kind = $('addLocKind').value;
      const xRaw = $('addLocX').value.trim();
      const yRaw = $('addLocY').value.trim();
      const body = { name, kind };
      if (xRaw !== '' && yRaw !== '') {
        body.x = parseFloat(xRaw);
        body.y = parseFloat(yRaw);
      }
      try {
        const res = await api('/api/location', { method: 'POST', body });
        toast(`Added "${res.location.name}".`);
        $('addLocName').value = '';
        $('addLocX').value = '';
        $('addLocY').value = '';
        await loadGraph();
      } catch (err) {
        toast(err.message, 'err');
      }
    };

    $('btnAddPath').onclick = async () => {
      try {
        const a = await resolvePickerId('pathA', 'Location A');
        const b = await resolvePickerId('pathB', 'Location B');
        const w = parseInt($('pathWeight').value, 10);
        if (Number.isNaN(w) || w <= 0) throw new Error('Distance must be a positive integer.');
        await api('/api/path', { method: 'POST', body: { a, b, w } });
        toast(`Saved path ${locName(a)} ⇄ ${locName(b)} (${w} m).`);
        await loadGraph();
      } catch (err) {
        toast(err.message, 'err');
      }
    };

    $('btnToggleBlock').onclick = async () => {
      try {
        const a = await resolvePickerId('pathA', 'Location A');
        const b = await resolvePickerId('pathB', 'Location B');
        const res = await api('/api/path/block', { method: 'POST', body: { a, b } });
        toast(`${locName(a)} — ${locName(b)} ${res.blocked ? 'BLOCKED' : 'reopened'}.`);
        await loadGraph();
      } catch (err) {
        toast(err.message, 'err');
      }
    };

    $('btnDeletePath').onclick = async () => {
      try {
        const a = await resolvePickerId('pathA', 'Location A');
        const b = await resolvePickerId('pathB', 'Location B');
        await api('/api/path', { method: 'DELETE', body: { a, b } });
        toast(`Removed path ${locName(a)} — ${locName(b)}.`);
        await loadGraph();
      } catch (err) {
        toast(err.message, 'err');
      }
    };

    $('btnDeleteLocation').onclick = async () => {
      try {
        const id = await resolvePickerId('delLoc', 'Location');
        const nm = locName(id);
        await api(`/api/location/${id}`, { method: 'DELETE' });
        setPickerValue('delLoc', null);
        toast(`Removed "${nm}".`);
        await loadGraph();
      } catch (err) {
        toast(err.message, 'err');
      }
    };

    $('btnSaveFile').onclick = async () => {
      const file = $('ioFilename').value.trim() || 'campus.txt';
      try {
        const res = await api('/api/save', { method: 'POST', body: { file } });
        toast(`Saved to ${res.path}.`);
      } catch (err) {
        toast(err.message, 'err');
      }
    };

    $('btnLoadFile').onclick = async () => {
      const file = $('ioFilename').value.trim() || 'campus.txt';
      try {
        await api('/api/load', { method: 'POST', body: { file } });
        toast(`Loaded data/${file}.`);
        state.routeData = null;
        state.tripData = null;
        state.analyticsData = null;
        await loadGraph();
      } catch (err) {
        toast(err.message, 'err');
      }
    };

    $('btnExportDot').onclick = async () => {
      try {
        const dot = await api('/api/export/dot');
        const blob = new Blob([dot], { type: 'text/plain;charset=utf-8' });
        const url = URL.createObjectURL(blob);
        const a = document.createElement('a');
        a.href = url;
        a.download = 'campus.dot';
        a.click();
        URL.revokeObjectURL(url);
        toast('Exported campus.dot.');
      } catch (err) {
        toast(err.message, 'err');
      }
    };

    $('btnResetDefault').onclick = async () => {
      try {
        await api('/api/reset', { method: 'POST' });
        state.routeData = null;
        state.tripData = null;
        state.visData = null;
        state.visStep = -1;
        state.analyticsData = null;
        state.nearestPath = null;
        toast('Default campus restored.');
        await loadGraph();
      } catch (err) {
        toast(err.message, 'err');
      }
    };

    $('bgImageInput').onchange = (e) => {
      const f = e.target.files && e.target.files[0];
      if (!f) return;
      const url = URL.createObjectURL(f);
      const img = new Image();
      img.onload = () => {
        state.bgImg = img;
        drawMap();
        toast('Background image loaded.');
      };
      img.src = url;
    };
    $('bgOpacity').oninput = () => {
      state.bgOpacity = parseFloat($('bgOpacity').value) || 0.45;
      drawMap();
    };
    $('btnClearBg').onclick = () => {
      state.bgImg = null;
      $('bgImageInput').value = '';
      drawMap();
    };
  }

  document.addEventListener('DOMContentLoaded', async () => {
    initUI();
    try {
      await loadGraph();
      // Pre-populate Trip Planner demo stops so it's immediately usable
      [2, 10, 8, 6, 7].forEach((id) => {
        if (locById(id) && !state.tripStops.includes(id)) state.tripStops.push(id);
      });
      renderTripStops();
    } catch (err) {
      toast(`Failed to load campus: ${err.message}`, 'err');
    }
  });
})();
