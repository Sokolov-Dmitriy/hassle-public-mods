(function () {
  if (!root) return;

  var MOD_ID = 'sokolovds.speedometers';
  var SPEEDO_ATTR = 'data-ws-mod-hide';
  var RADAR_ATTR = 'data-ws-mod-radar';
  var NS = 'http:' + '//www.w3.org/2000/svg';

  function isPageDetached() {
    if (!root || !root.parentNode || root.isConnected === false) return true;
    if (typeof document !== 'undefined' && document.body &&
        typeof document.body.contains === 'function' &&
        !document.body.contains(root)) {
      return true;
    }
    return false;
  }

  if (window.__sokolovdsSpeedometersReset) {
    try { window.__sokolovdsSpeedometersReset(true); } catch (e) {}
  }
  if (window.__sokolovdsBmwSpeedoTimer) {
    try { clearTimeout(window.__sokolovdsBmwSpeedoTimer); } catch (e) {}
    window.__sokolovdsBmwSpeedoTimer = 0;
  }

  function removeStrayClusterRoots(keepEl) {
    if (typeof document === 'undefined' || !document.querySelectorAll) return;
    try {
      var list = document.querySelectorAll('#bmw-csl-root[data-ws-mod="' + MOD_ID + '"]');
      for (var i = 0; i < list.length; i++) {
        if (list[i] !== keepEl && list[i].parentNode) {
          list[i].parentNode.removeChild(list[i]);
        }
      }
    } catch (e) {}
  }

  var rootEl = root.querySelector('#bmw-csl-root') || (typeof document !== 'undefined' ? document.getElementById('bmw-csl-root') : null);
  var wrapEl = rootEl ? rootEl.querySelector('#bmw-csl-wrap') : null;
  var slotEl = rootEl ? rootEl.querySelector('#bmw-csl-map-slot') : null;
  var bmwSvgEl = rootEl ? rootEl.querySelector('#bmw-csl-svg') : null;
  var dynSvgEl = rootEl ? rootEl.querySelector('#rh-dyn-svg') : null;
  var dynContentEl = rootEl ? rootEl.querySelector('#rh-dyn-content') : null;
  if (!rootEl || !wrapEl || !slotEl) return;
  removeStrayClusterRoots(rootEl);

  var activeTheme = '';
  var dynRefs = null;

  function setSvgVisible(node, vis) {
    if (!node) return;
    try {
      if (node.style) node.style.display = vis ? 'block' : 'none';
    } catch (e) {}
    try {
      if (node.classList) {
        if (vis) node.classList.remove('bmw-csl-svg-hidden');
        else node.classList.add('bmw-csl-svg-hidden');
      }
    } catch (e2) {}
  }

  function resolveThemeId(rawTheme) {
    var themes = (typeof window !== 'undefined') ? window.__sokolovdsClusterThemes : null;
    if (!themes) return 'bmw';
    if (rawTheme === 'standard' || rawTheme === 'mercedes' || rawTheme === 'vag') {
      return themes[rawTheme] ? rawTheme : 'bmw';
    }
    return 'bmw';
  }

  function ensureTheme(rawTheme) {
    var target = resolveThemeId(rawTheme);
    if (target === activeTheme) return target;
    activeTheme = target;
    dynRefs = null;
    if (target === 'bmw') {
      setSvgVisible(bmwSvgEl, true);
      setSvgVisible(dynSvgEl, false);
      return target;
    }
    var themes = window.__sokolovdsClusterThemes;
    var hostNode = dynContentEl || dynSvgEl;
    if (hostNode && themes && themes[target]) {
      try {
        dynRefs = themes[target].mount(hostNode, NS);
        setSvgVisible(bmwSvgEl, false);
        setSvgVisible(dynSvgEl, true);
        return target;
      } catch (e) {
        dynRefs = null;
      }
    }
    activeTheme = 'bmw';
    setSvgVisible(bmwSvgEl, true);
    setSvgVisible(dynSvgEl, false);
    return 'bmw';
  }

  // Polylines synchronized 1-to-1 with cluster.html paths (viewBox 1200x340)
  var SPEED_PTS = [
    [300, 256], [226, 238], [176, 198], [168, 154],
    [202, 102], [268, 56],  [344, 38],  [434, 38]
  ];
  var RPM_PTS = [
    [900, 256], [974, 238], [1024, 198], [1032, 154],
    [998, 102], [932, 56],  [856, 38],   [766, 38]
  ];
  var FUEL_PTS = [
    [134, 272], [106, 260], [86, 240], [80, 222],
    [84, 200],  [98, 182],  [122, 178]
  ];
  var TEMP_PTS = [
    [1066, 272], [1094, 260], [1114, 240], [1120, 222],
    [1116, 200], [1102, 182], [1078, 178]
  ];
  var DMG_PTS = [
    [848, 212], [872, 184], [878, 156], [868, 128], [844, 110]
  ];

  function clampVal(x, lo, hi) {
    return x < lo ? lo : (x > hi ? hi : x);
  }

  function readFlag(val, fallback) {
    if (typeof val === 'boolean') return val;
    if (typeof val === 'number' && !isNaN(val)) return val !== 0;
    return !!fallback;
  }

  function polyLengths(pts) {
    var cum = [0];
    var total = 0;
    var i;
    for (i = 1; i < pts.length; i++) {
      var dx = pts[i][0] - pts[i - 1][0];
      var dy = pts[i][1] - pts[i - 1][1];
      total += Math.sqrt(dx * dx + dy * dy);
      cum.push(total);
    }
    return { pts: pts, cum: cum, total: total };
  }

  var P_SPD  = polyLengths(SPEED_PTS);
  var P_RPM  = polyLengths(RPM_PTS);
  var P_FUEL = polyLengths(FUEL_PTS);
  var P_TEMP = polyLengths(TEMP_PTS);
  var P_DMG  = polyLengths(DMG_PTS);

  function samplePoly(poly, frac) {
    var f = clampVal(frac, 0, 1);
    var target = f * poly.total;
    var i;
    for (i = 1; i < poly.cum.length; i++) {
      if (target <= poly.cum[i] || i === poly.cum.length - 1) {
        var segStart = poly.cum[i - 1];
        var segLen = poly.cum[i] - segStart;
        var t = segLen > 0.001 ? (target - segStart) / segLen : 0;
        var p0 = poly.pts[i - 1];
        var p1 = poly.pts[i];
        return {
          x: p0[0] + (p1[0] - p0[0]) * t,
          y: p0[1] + (p1[1] - p0[1]) * t,
          dx: p1[0] - p0[0],
          dy: p1[1] - p0[1]
        };
      }
    }
    return { x: poly.pts[0][0], y: poly.pts[0][1], dx: 1, dy: 0 };
  }

  function buildSubPath(poly, frac) {
    if (frac <= 0.002) return '';
    var f = clampVal(frac, 0.002, 1);
    var target = f * poly.total;
    var pts = poly.pts;
    var cum = poly.cum;
    var d = 'M ' + pts[0][0].toFixed(1) + ' ' + pts[0][1].toFixed(1);
    var i;
    for (i = 1; i < cum.length; i++) {
      if (target >= cum[i]) {
        d += ' L ' + pts[i][0].toFixed(1) + ' ' + pts[i][1].toFixed(1);
      } else {
        var segLen = cum[i] - cum[i - 1];
        var t = segLen > 0.001 ? (target - cum[i - 1]) / segLen : 0;
        var px = pts[i - 1][0] + (pts[i][0] - pts[i - 1][0]) * t;
        var py = pts[i - 1][1] + (pts[i][1] - pts[i - 1][1]) * t;
        d += ' L ' + px.toFixed(1) + ' ' + py.toFixed(1);
        break;
      }
    }
    return d;
  }

  function smoothedNormal(poly, frac, inwardSign) {
    var s = samplePoly(poly, frac);
    var sA = samplePoly(poly, clampVal(frac - 0.025, 0, 1));
    var sB = samplePoly(poly, clampVal(frac + 0.025, 0, 1));
    var dx = sB.x - sA.x;
    var dy = sB.y - sA.y;
    var mag = Math.sqrt(dx * dx + dy * dy);
    if (mag < 0.001) {
      dx = s.dx;
      dy = s.dy;
      mag = Math.sqrt(dx * dx + dy * dy) || 1;
    }
    return {
      x: s.x,
      y: s.y,
      nx: (inwardSign > 0 ? -dy : dy) / mag,
      ny: (inwardSign > 0 ? dx : -dx) / mag
    };
  }

  function clearModChildren(node) {
    if (!node) return;
    var ch = node.firstChild;
    while (ch) {
      var next = ch.nextSibling;
      var owner = ch.getAttribute ? ch.getAttribute('data-ws-mod') : null;
      if (!owner || owner === MOD_ID) {
        node.removeChild(ch);
      }
      ch = next;
    }
  }

  function buildTicksAndLabels(poly, tickGroupId, labelGroupId, labels, subPerMajor, inwardSign, redFromMajor) {
    var tGrp = rootEl.querySelector('#' + tickGroupId);
    var lGrp = rootEl.querySelector('#' + labelGroupId);
    if (!tGrp || !lGrp) return [];
    clearModChildren(tGrp);
    clearModChildren(lGrp);

    var majorCount = labels.length;
    var steps = (majorCount - 1) * subPerMajor;
    var items = [];
    var i;
    for (i = 0; i <= steps; i++) {
      var frac = i / steps;
      var sn = smoothedNormal(poly, frac, inwardSign);
      var isMajor = (i % subPerMajor === 0);
      var majorIdx = Math.floor(i / subPerMajor);
      var isRed = (redFromMajor >= 0 && majorIdx >= redFromMajor);
      var tickLen = isMajor ? 10 : 5;

      var line = document.createElementNS(NS, 'line');
      line.setAttribute('data-ws-mod', MOD_ID);
      line.setAttribute('x1', sn.x.toFixed(1));
      line.setAttribute('y1', sn.y.toFixed(1));
      line.setAttribute('x2', (sn.x + sn.nx * tickLen).toFixed(1));
      line.setAttribute('y2', (sn.y + sn.ny * tickLen).toFixed(1));
      line.setAttribute('stroke', isRed ? '#E22718' : '#F8FAFC');
      line.setAttribute('stroke-width', isMajor ? '2' : '1.1');
      line.setAttribute('stroke-opacity', isMajor ? '0.88' : '0.46');
      tGrp.appendChild(line);

      items.push({
        el: line,
        frac: frac,
        isMajor: isMajor,
        isRed: isRed
      });

      if (isMajor) {
        var lblDist = sn.ny > 0.7 ? 20.5 : 23;
        var lx = sn.x + sn.nx * lblDist;
        var ly = sn.y + sn.ny * lblDist + 4.5;
        var txt = document.createElementNS(NS, 'text');
        txt.setAttribute('data-ws-mod', MOD_ID);
        txt.setAttribute('x', lx.toFixed(1));
        txt.setAttribute('y', ly.toFixed(1));
        txt.setAttribute('fill', isRed ? '#FCA5A5' : '#F1F5F9');
        txt.setAttribute('font-size', majorCount > 10 ? '12.5' : '13.5');
        txt.setAttribute('font-weight', '700');
        txt.setAttribute('text-anchor', 'middle');
        txt.setAttribute('font-family', 'Hassle Open Sans, sans-serif');
        txt.textContent = labels[majorIdx];
        lGrp.appendChild(txt);
      }
    }
    return items;
  }

  var SPD_LABELS = ['0', '30', '60', '90', '120', '150', '180', '210', '240', '270', '300', '330'];
  var RPM_LABELS = ['0', '1', '2', '3', '4', '5', '6', '7', '8'];
  var spdTickRefs = buildTicksAndLabels(P_SPD, 'csl-spd-ticks', 'csl-spd-labels', SPD_LABELS, 3, 1, -1);
  var rpmTickRefs = buildTicksAndLabels(P_RPM, 'csl-rpm-ticks', 'csl-rpm-labels', RPM_LABELS, 4, -1, 7);

  // ---- Game HUD Integration (Hide Stock Speedometer + Embed ONLY .hud-radmir-radar) ----
  var hudMem = {
    speedoNodes: [],
    radarEl: null,
    savedRadar: null
  };

  function getHudComp() {
    try {
      return interface('Hud') || null;
    } catch (e) {
      return null;
    }
  }

  function getHudEl() {
    var h = getHudComp();
    return (h && h.$el) ? h.$el : null;
  }

  function getHudSpeedo() {
    var h = getHudComp();
    if (!h) return null;
    if (h.speedometer) return h.speedometer;
    if (h.$data && h.$data.speedometer) return h.$data.speedometer;
    return null;
  }

  function restoreStyleProp(el, jsProp, cssProp, savedVal) {
    try {
      if (!el || !el.style) return;
      if (savedVal) {
        el.style[jsProp] = savedVal;
      } else {
        if (el.style.removeProperty) {
          el.style.removeProperty(cssProp);
        }
        el.style[jsProp] = '';
      }
    } catch (e) {}
  }

  function clearRadarInline(el, sv) {
    if (!el) return;
    try {
      restoreStyleProp(el, 'position', 'position', sv ? sv.position : '');
      restoreStyleProp(el, 'left', 'left', sv ? sv.left : '');
      restoreStyleProp(el, 'top', 'top', sv ? sv.top : '');
      restoreStyleProp(el, 'bottom', 'bottom', sv ? sv.bottom : '');
      restoreStyleProp(el, 'right', 'right', sv ? sv.right : '');
      restoreStyleProp(el, 'overflow', 'overflow', sv ? sv.overflow : '');
      restoreStyleProp(el, 'opacity', 'opacity', sv ? sv.opacity : '');
      restoreStyleProp(el, 'transform', 'transform', sv ? sv.transform : '');
      restoreStyleProp(el, 'transformOrigin', 'transform-origin', sv ? sv.transformOrigin : '');
      restoreStyleProp(el, 'zIndex', 'z-index', sv ? sv.zIndex : '');
      if (!sv || !sv.hadStyleAttr) {
        el.removeAttribute('style');
      }
      if (el.getAttribute(RADAR_ATTR) === MOD_ID) {
        el.removeAttribute(RADAR_ATTR);
      }
      if (el.getAttribute('data-ws-mod') === MOD_ID) {
        el.removeAttribute('data-ws-mod');
      }
    } catch (e) {}
  }

  function cancelSpeedoRestoreTimer() {
    if (window.__sokolovdsBmwSpeedoTimer) {
      try { clearTimeout(window.__sokolovdsBmwSpeedoTimer); } catch (e) {}
      window.__sokolovdsBmwSpeedoTimer = 0;
    }
  }

  function restoreSpeedoNode(node, rec) {
    if (!node || !node.style) return;
    restoreStyleProp(node, 'opacity', 'opacity', rec ? rec.opacity : '');
    restoreStyleProp(node, 'visibility', 'visibility', rec ? rec.visibility : '');
    restoreStyleProp(node, 'pointerEvents', 'pointer-events', rec ? rec.pointerEvents : '');
    if (rec ? !rec.hadStyleAttr : !node.getAttribute('style')) {
      node.removeAttribute('style');
    }
    if (node.getAttribute && node.getAttribute(SPEEDO_ATTR) === MOD_ID) {
      node.removeAttribute(SPEEDO_ATTR);
    }
    if (node.getAttribute && node.getAttribute('data-ws-mod') === MOD_ID) {
      node.removeAttribute('data-ws-mod');
    }
  }

  function restoreSpeedo() {
    var i;
    for (i = 0; i < hudMem.speedoNodes.length; i++) {
      var rec = hudMem.speedoNodes[i];
      try {
        if (!rec.el) continue;
        var hideOwner = rec.el.getAttribute ? rec.el.getAttribute(SPEEDO_ATTR) : null;
        var modOwner = rec.el.getAttribute ? rec.el.getAttribute('data-ws-mod') : null;
        if ((hideOwner && hideOwner !== MOD_ID) || (modOwner && modOwner !== MOD_ID)) continue;
        restoreSpeedoNode(rec.el, rec);
      } catch (e) {}
    }
    hudMem.speedoNodes = [];

    var scanRoots = [];
    var hudEl = getHudEl();
    if (hudEl && hudEl.querySelectorAll) scanRoots.push(hudEl);
    if (typeof document !== 'undefined' && document.querySelectorAll) scanRoots.push(document);
    var r;
    for (r = 0; r < scanRoots.length; r++) {
      try {
        var spStrays = scanRoots[r].querySelectorAll('.hud-radmir-speedometer, .hud-speedometer, .hud-hassle-speedometer');
        var s;
        for (s = 0; s < spStrays.length; s++) {
          var node = spStrays[s];
          var hideOwner2 = node.getAttribute ? node.getAttribute(SPEEDO_ATTR) : null;
          var modOwner2 = node.getAttribute ? node.getAttribute('data-ws-mod') : null;
          if (hideOwner2 === MOD_ID || modOwner2 === MOD_ID) {
            restoreSpeedoNode(node, null);
          }
        }
      } catch (e) {}
    }
  }

  function scheduleSpeedoRestore() {
    cancelSpeedoRestoreTimer();
    window.__sokolovdsBmwSpeedoTimer = setTimeout(function () {
      window.__sokolovdsBmwSpeedoTimer = 0;
      restoreSpeedo();
    }, 1300);
  }

  function restoreRadar() {
    if (hudMem.radarEl) {
      clearRadarInline(hudMem.radarEl, hudMem.savedRadar);
    }
    hudMem.radarEl = null;
    hudMem.savedRadar = null;

    var scanRoots = [];
    var hudEl = getHudEl();
    if (hudEl && hudEl.querySelectorAll) scanRoots.push(hudEl);
    if (typeof document !== 'undefined' && document.querySelectorAll) scanRoots.push(document);
    var r;
    for (r = 0; r < scanRoots.length; r++) {
      try {
        var strays = scanRoots[r].querySelectorAll('.hud-radmir-radar, .hud-hassle-radar');
        var s;
        for (s = 0; s < strays.length; s++) {
          var rn = strays[s];
          var rOwner = rn.getAttribute ? rn.getAttribute(RADAR_ATTR) : null;
          var mOwner = rn.getAttribute ? rn.getAttribute('data-ws-mod') : null;
          if (rOwner === MOD_ID || mOwner === MOD_ID) {
            clearRadarInline(rn, null);
          }
        }
      } catch (e) {}
    }
  }

  function mountClusterIntoHud(hudEl) {
    if (!rootEl) return false;
    if (hudEl && hudEl.appendChild) {
      if (rootEl.parentNode !== hudEl) {
        try { hudEl.appendChild(rootEl); } catch (e) { return false; }
      }
      return true;
    }
    return false;
  }

  function restoreClusterHost() {
    if (!rootEl) return;
    try {
      if (!rootEl.classList.contains('bmw-csl-hidden')) {
        rootEl.classList.add('bmw-csl-hidden');
      }
      if (root && root.parentNode) {
        if (rootEl.parentNode !== root) {
          root.appendChild(rootEl);
        }
      } else if (rootEl.parentNode) {
        rootEl.parentNode.removeChild(rootEl);
      }
    } catch (e) {}
  }

  function resetAllHud(restoreSpeedoNow) {
    activeTheme = '';
    dynRefs = null;
    restoreRadar();
    restoreClusterHost();
    if (restoreSpeedoNow === false) {
      scheduleSpeedoRestore();
    } else {
      cancelSpeedoRestoreTimer();
      restoreSpeedo();
    }
  }

  var rafId = 0;
  function stopLoop() {
    if (rafId) {
      try { cancelAnimationFrame(rafId); } catch (e) {}
      rafId = 0;
    }
  }

  window.__sokolovdsSpeedometersReset = function (restoreSpeedoNow) {
    stopLoop();
    resetAllHud(restoreSpeedoNow);
  };

  var cppState = {
    visible: false,
    theme: 'bmw',
    scale: 100,
    bottom: 18,
    opacity: 85,
    map_opacity: 100,
    bg_style: 1,
    dynamic_fade: false,
    align: 0,
    speed: 0,
    max_speed: 330,
    rpm: 0,
    max_rpm: 8000,
    fuel_pct: 100,
    temp_c: 90,
    hp_pct: 100,
    clean_pct: 100,
    mileage: 0,
    gear: 'P',
    lights: false,
    belt: false,
    doors_locked: true,
    engine: false,
    turn_left: false,
    turn_right: false,
    is_electro: false,
    alert_text: 'M DRIVE READY',
    alert_sev: 0,
    door_alert: false
  };

  function syncGameHud(isVisible) {
    if (!isVisible) {
      resetAllHud(false);
      return;
    }
    var hudComp = getHudComp();
    var hudEl = (hudComp && hudComp.$el) ? hudComp.$el : null;
    if (!hudEl || !hudEl.querySelector) return;
    if (!mountClusterIntoHud(hudEl)) return;

    // 1. Additive Hud modification while driving (ui_modify: ["Hud"]):
    //    Reversibly hide only the stock speedometer widget with full inline-style restoration on exit/unload/disable.
    //    All other Hud widgets (chat, HP/armor/hunger, balance, weapon selector, voice/timers) remain untouched.
    cancelSpeedoRestoreTimer();
    var spList = hudEl.querySelectorAll('.hud-radmir-speedometer, .hud-speedometer, .hud-hassle-speedometer');
    var i;
    for (i = 0; i < spList.length; i++) {
      var sp = spList[i];
      var spHideOwner = sp.getAttribute ? sp.getAttribute(SPEEDO_ATTR) : null;
      var spOwner = sp.getAttribute ? sp.getAttribute('data-ws-mod') : null;
      if ((spHideOwner && spHideOwner !== MOD_ID) || (spOwner && spOwner !== MOD_ID)) continue;
      if (spOwner === MOD_ID) {
        try { sp.removeAttribute('data-ws-mod'); } catch (e) {}
      }
      var known = false;
      var k;
      for (k = 0; k < hudMem.speedoNodes.length; k++) {
        if (hudMem.speedoNodes[k].el === sp) { known = true; break; }
      }
      if (!known) {
        hudMem.speedoNodes.push({
          el: sp,
          hadStyleAttr: !!sp.getAttribute('style'),
          opacity: sp.style.opacity || '',
          visibility: sp.style.visibility || '',
          pointerEvents: sp.style.pointerEvents || ''
        });
      }
      if (spHideOwner !== MOD_ID) {
        try { sp.setAttribute(SPEEDO_ATTR, MOD_ID); } catch (e) {}
      }
      if (sp.style.opacity !== '0') sp.style.opacity = '0';
      if (sp.style.visibility !== 'hidden') sp.style.visibility = 'hidden';
      if (sp.style.pointerEvents !== 'none') sp.style.pointerEvents = 'none';
    }

    // 2. Visually align ONLY .hud-radmir-radar / .hud-hassle-radar inside #bmw-csl-map-slot via position: fixed.
    //    The radar node is NEVER reparented out of Vue's DOM; inline styles are fully restored on exit/unload/disable.
    var isScaled = isRadarScaledNow(hudComp, hudEl);

    var radarEl = hudEl.querySelector('.hud-radmir-radar') || hudEl.querySelector('.hud-hassle-radar');
    if (!radarEl) return;
    var radarMarkOwner = radarEl.getAttribute ? radarEl.getAttribute(RADAR_ATTR) : null;
    var radarOwner = radarEl.getAttribute ? radarEl.getAttribute('data-ws-mod') : null;
    if ((radarMarkOwner && radarMarkOwner !== MOD_ID) || (radarOwner && radarOwner !== MOD_ID)) return;
    if (radarOwner === MOD_ID) {
      try { radarEl.removeAttribute('data-ws-mod'); } catch (e) {}
    }

    var slotRect = slotEl.getBoundingClientRect ? slotEl.getBoundingClientRect() : null;
    if (!slotRect || slotRect.width < 40 || slotRect.height < 30) {
      restoreRadar();
      return;
    }

    var baseW = radarEl.offsetWidth || 0;
    var baseH = radarEl.offsetHeight || 0;
    if (baseW < 30 || baseH < 30) {
      restoreRadar();
      return;
    }

    if (hudMem.radarEl !== radarEl) {
      restoreRadar();
      hudMem.radarEl = radarEl;
      hudMem.savedRadar = {
        hadStyleAttr: !!radarEl.getAttribute('style'),
        position: radarEl.style.position || '',
        left: radarEl.style.left || '',
        top: radarEl.style.top || '',
        bottom: radarEl.style.bottom || '',
        right: radarEl.style.right || '',
        overflow: radarEl.style.overflow || '',
        opacity: radarEl.style.opacity || '',
        transform: radarEl.style.transform || '',
        transformOrigin: radarEl.style.transformOrigin || '',
        zIndex: radarEl.style.zIndex || ''
      };
    }
    if (radarMarkOwner !== MOD_ID) {
      try { radarEl.setAttribute(RADAR_ATTR, MOD_ID); } catch (e) {}
    }

    var mapOp = clampVal(cppState.map_opacity, 35, 100) / 100;
    var mapEl = isScaled ? radarEl.querySelector('.hud-hassle-map') : null;
    var mapW = mapEl ? (mapEl.offsetWidth || 0) : 0;
    var mapH = mapEl ? (mapEl.offsetHeight || 0) : 0;

    if (isScaled && mapW > baseW * 1.05 && mapH > baseH * 1.05) {
      var fsx = slotRect.width / mapW;
      var fsy = slotRect.height / mapH;
      var fitScale = (fsx > fsy ? fsx : fsy) * 1.02;
      var desiredLeft = slotRect.left + (slotRect.width - mapW * fitScale) * 0.5;
      var desiredTop = slotRect.top + (slotRect.height - mapH * fitScale) * 0.5;
      var expLeft = Math.round(desiredLeft);
      var expTop = Math.round(desiredTop + (mapH - baseH) * fitScale);

      radarEl.style.position = 'fixed';
      radarEl.style.left = expLeft + 'px';
      radarEl.style.top = expTop + 'px';
      radarEl.style.bottom = 'auto';
      radarEl.style.right = 'auto';
      radarEl.style.overflow = 'visible';
      radarEl.style.opacity = mapOp.toFixed(2);
      radarEl.style.transformOrigin = 'top left';
      radarEl.style.transform = 'scale(' + fitScale.toFixed(4) + ')';
      radarEl.style.zIndex = '1';
    } else {
      var sx = slotRect.width / baseW;
      var sy = slotRect.height / baseH;
      var coverScale = (sx > sy ? sx : sy) * 1.02;
      var targetW = baseW * coverScale;
      var targetH = baseH * coverScale;
      var leftPx = Math.round(slotRect.left + (slotRect.width - targetW) * 0.5);
      var topPx = Math.round(slotRect.top + (slotRect.height - targetH) * 0.5);

      radarEl.style.position = 'fixed';
      radarEl.style.left = leftPx + 'px';
      radarEl.style.top = topPx + 'px';
      radarEl.style.bottom = 'auto';
      radarEl.style.right = 'auto';
      radarEl.style.overflow = 'hidden';
      radarEl.style.opacity = mapOp.toFixed(2);
      radarEl.style.transformOrigin = 'top left';
      radarEl.style.transform = 'scale(' + coverScale.toFixed(4) + ')';
      radarEl.style.zIndex = '1';
    }
  }

  function pad2(n) {
    return n < 10 ? ('0' + n) : ('' + n);
  }

  function setAttr(id, name, val) {
    var el = rootEl.querySelector('#' + id);
    if (el) el.setAttribute(name, val);
  }

  function setText(id, val) {
    var el = rootEl.querySelector('#' + id);
    if (el) el.textContent = val;
  }

  function isRadarScaledNow(hudComp, hudEl) {
    try {
      if (hudComp && hudComp.isRadarScaled) return true;
      if (hudEl && hudEl.classList && hudEl.classList.contains('hud_radar-scaled')) return true;
      if (hudEl && hudEl.querySelector && hudEl.querySelector('.hud_radar-scaled, .hud-hassle-map_scaled')) return true;
    } catch (e) {}
    return false;
  }

  function isNodeVisible(node) {
    if (!node || node.nodeType !== 1) return false;
    for (var n = node; n && n.nodeType === 1; n = n.parentNode) {
      var cs = getComputedStyle(n);
      if (!cs || cs.display === 'none' || cs.visibility === 'hidden') return false;
      var op = parseFloat(cs.opacity);
      if (!isNaN(op) && op <= 0.01) return false;
    }
    return true;
  }

  function isHudVisibleNow() {
    try {
      var hud = getHudComp();
      var el = (hud && hud.$el) ? hud.$el : null;
      if (!isNodeVisible(el)) return false;
      if (hud.show === false) return false;
      if (hud.radar && hud.radar.show === false) return false;
      var map = el.querySelector
        ? el.querySelector('.hud-radmir-radar__map,.hud-hassle-radar__map,.hud-radmir-radar__radar,.hud-hassle-map,.hud-radmir-radar,.hud-hassle-radar')
        : null;
      return isNodeVisible(map);
    } catch (e) {
      return false;
    }
  }

  var smoothRpm = 0;
  var smoothSpeed = 0;
  var smoothBgOp = 0.85;
  var smoothZoom = 1.0;
  var hudCheckTick = 0;
  var lastHudVisible = true;

  function readLiveTelemetry() {
    var hs = getHudSpeedo();
    var ws = null;
    try { ws = window.Speedometer || null; } catch (e) {}
    var hp = (hs && hs.params) ? hs.params : null;

    var liveShow = cppState.visible;
    if (hs && typeof hs.show === 'boolean' && !hs.show && !cppState.visible) {
      liveShow = false;
    }

    var spd = cppState.speed;
    if (ws && typeof ws.speed === 'number' && !isNaN(ws.speed)) {
      spd = ws.speed < 0 ? 0 : ws.speed;
    }

    var engineOn = (hp && hp.engine !== undefined && hp.engine !== null)
      ? readFlag(hp.engine, cppState.engine)
      : !!cppState.engine;
    var lightsOn = hp ? readFlag(hp.lights, cppState.lights) : !!cppState.lights;
    var beltOn   = hp ? readFlag(hp.seatBelt, cppState.belt) : !!cppState.belt;
    var doorsLocked = hp ? readFlag(hp.doors, cppState.doors_locked) : !!cppState.doors_locked;
    var checkEng = hp ? readFlag(hp.checkEngine, false) : false;

    var turnLNative = false;
    var turnL = false;
    if (ws && (typeof ws.leftTurnLight === 'boolean' || typeof ws.leftTurnLight === 'number')) {
      turnLNative = true;
      turnL = !!ws.leftTurnLight;
    } else {
      turnL = (hp && hp.turns) ? readFlag(hp.turns.left, cppState.turn_left) : !!cppState.turn_left;
    }

    var turnRNative = false;
    var turnR = false;
    if (ws && (typeof ws.rightTurnLight === 'boolean' || typeof ws.rightTurnLight === 'number')) {
      turnRNative = true;
      turnR = !!ws.rightTurnLight;
    } else {
      turnR = (hp && hp.turns) ? readFlag(hp.turns.right, cppState.turn_right) : !!cppState.turn_right;
    }

    var maxRpm = cppState.max_rpm > 500 ? cppState.max_rpm : 8000;
    if (ws && typeof ws.maxRpm === 'number' && ws.maxRpm > 500) {
      maxRpm = ws.maxRpm;
    } else if (hs && hs.tachometer && typeof hs.tachometer.maxRpm === 'number' && hs.tachometer.maxRpm > 500) {
      maxRpm = hs.tachometer.maxRpm;
    }

    var rawRpm = cppState.rpm;
    if (ws && typeof ws.rpm === 'number' && !isNaN(ws.rpm) && ws.rpm >= 100) {
      rawRpm = ws.rpm;
    } else if (hs && hs.tachometer && typeof hs.tachometer.rpm === 'number' && hs.tachometer.rpm >= 100) {
      rawRpm = hs.tachometer.rpm;
    } else if (engineOn) {
      if (rawRpm < 100) {
        var modSpd = (spd % 48) / 48;
        rawRpm = spd < 2 ? 860 : (1600 + modSpd * (maxRpm * 0.68));
      }
    } else {
      rawRpm = 0;
    }

    var fuelPct = clampVal(cppState.fuel_pct, 0, 100);
    var fuelTxt = Math.round(fuelPct) + '%';
    if (hs && typeof hs.fuel === 'number' && typeof hs.maxFuel === 'number' && hs.maxFuel > 0) {
      fuelPct = clampVal((hs.fuel / hs.maxFuel) * 100, 0, 100);
      var fUnit = (typeof hs.fuelUnit === 'string' && hs.fuelUnit) ? hs.fuelUnit : 'л';
      fuelTxt = fUnit === '%' ? (Math.round(fuelPct) + '%') : (Math.floor(hs.fuel) + ' ' + fUnit);
    }

    var cleanPct = clampVal(cppState.clean_pct, 0, 100);
    if (hp && typeof hp.wash === 'number' && !isNaN(hp.wash)) {
      cleanPct = clampVal(Math.round((1 - hp.wash) * 100), 0, 100);
    }

    var mileage = cppState.mileage;
    if (hs && hs.mileage !== undefined && hs.mileage !== null) {
      var parsedMil = parseInt(hs.mileage, 10);
      if (!isNaN(parsedMil) && parsedMil >= 0) mileage = parsedMil;
    }

    var gearTxt = cppState.gear || 'P';
    if (!engineOn && spd < 2) {
      gearTxt = 'P';
    } else if (ws && ws.gear !== undefined && ws.gear !== null && ws.gear !== '') {
      gearTxt = '' + ws.gear;
    } else if (hs && hs.tachometer && hs.tachometer.gear) {
      gearTxt = '' + hs.tachometer.gear;
    }
    var themeNow = resolveThemeId(cppState.theme);
    var gNum = parseInt(gearTxt.replace(/^[A-Za-z]+/, ''), 10);
    if (gearTxt !== 'P' && gearTxt !== 'R' && gearTxt !== 'N' && !isNaN(gNum) && gNum > 0) {
      if (themeNow === 'mercedes') gearTxt = '' + gNum;
      else if (themeNow === 'bmw') gearTxt = 'M' + gNum;
      else gearTxt = 'D' + gNum;
    }

    var engTemp = cppState.temp_c;
    if (engineOn) {
      var rpmRatio = clampVal(rawRpm / maxRpm, 0, 1);
      var spdRatio = clampVal(spd / 300, 0, 1);
      engTemp = Math.round(86 + rpmRatio * 28 + spdRatio * 10);
    } else {
      engTemp = 54;
    }
    engTemp = clampVal(engTemp, 50, 150);

    var ambTxt = '+16 C';
    if (hp && typeof hp.temperature === 'number' && !isNaN(hp.temperature)) {
      var amb = Math.round(hp.temperature);
      ambTxt = (amb > 0 ? '+' : '') + amb + ' C';
    }

    var hpPct = clampVal(cppState.hp_pct, 0, 100);
    var dmgLabel = hpPct + '%';
    if (hp && typeof hp.checkEngine === 'number' && !isNaN(hp.checkEngine) && hp.checkEngine > 1) {
      hpPct = clampVal(Math.round(100 - hp.checkEngine), 0, 100);
      dmgLabel = hpPct + '%';
      checkEng = hpPct <= 35;
    } else if (checkEng && hpPct >= 100) {
      hpPct = 25;
      dmgLabel = 'CHECK';
    }
    var isElectro = (hs && typeof hs.isElectro === 'boolean') ? hs.isElectro : !!cppState.is_electro;

    var alertText = cppState.alert_text || 'M DRIVE READY';
    var alertSev = cppState.alert_sev || 0;
    var doorAlert = !doorsLocked;
    if (hs && hs.notice && hs.notice.show && hs.notice.text) {
      alertText = '' + hs.notice.text;
      alertSev = hs.notice.isDanger ? 2 : 1;
    } else if (!doorsLocked) {
      alertText = 'Дверь открыта.';
      alertSev = 1;
    } else if (!engineOn) {
      alertText = 'Двигатель заглушен.';
      alertSev = 1;
    } else if (fuelPct <= 15) {
      alertText = 'Низкий уровень топлива!';
      alertSev = 2;
    } else if (hpPct <= 35) {
      alertText = checkEng ? 'Неисправность двигателя!' : 'Повреждение автомобиля!';
      alertSev = 2;
    } else if (!beltOn && spd > 15) {
      alertText = 'Пристегните ремень.';
      alertSev = 2;
    } else if (cleanPct <= 25) {
      alertText = 'Требуется мойка.';
      alertSev = 1;
    } else {
      if (themeNow === 'mercedes') alertText = spd >= 180 ? 'SPORT+' : 'SPORT';
      else if (themeNow === 'vag') alertText = 'READY';
      else if (themeNow === 'standard') alertText = 'DRIVE READY';
      else alertText = spd >= 180 ? 'M MODE: TRACK' : 'M DRIVE READY';
      alertSev = 0;
    }

    return {
      visible: liveShow,
      speed: spd,
      rpm: rawRpm,
      maxRpm: maxRpm,
      fuelPct: fuelPct,
      fuelTxt: fuelTxt,
      cleanPct: cleanPct,
      hpPct: hpPct,
      dmgLabel: dmgLabel,
      engTemp: engTemp,
      ambTxt: ambTxt,
      mileage: mileage,
      gear: gearTxt,
      engineOn: engineOn,
      lights: lightsOn,
      belt: beltOn,
      doorsLocked: doorsLocked,
      checkEngine: checkEng,
      turnLeft: turnL,
      turnRight: turnR,
      turnLNative: turnLNative,
      turnRNative: turnRNative,
      doorAlert: doorAlert,
      alertText: alertText,
      alertSev: alertSev,
      isElectro: isElectro
    };
  }

  function updateTickHighlights(refs, activeFrac, redThresholdFrac) {
    var i;
    for (i = 0; i < refs.length; i++) {
      var r = refs[i];
      var lit = activeFrac > 0.004 && r.frac <= activeFrac + 0.008;
      if (lit) {
        r.el.setAttribute('stroke', (r.isRed || activeFrac >= redThresholdFrac) ? '#FF4528' : '#FFFFFF');
        r.el.setAttribute('stroke-opacity', '1');
      } else {
        r.el.setAttribute('stroke', r.isRed ? '#E22718' : '#F8FAFC');
        r.el.setAttribute('stroke-opacity', r.isMajor ? '0.82' : '0.42');
      }
    }
  }

  function renderFrame() {
    if (isPageDetached() || !rootEl) {
      stopLoop();
      resetAllHud(true);
      return;
    }
    if (!cppState.visible) {
      stopLoop();
      resetAllHud(false);
      return;
    }

    if (hudCheckTick <= 0) {
      lastHudVisible = isHudVisibleNow();
      hudCheckTick = 3;
    } else {
      hudCheckTick -= 1;
    }
    if (!lastHudVisible) {
      if (!rootEl.classList.contains('bmw-csl-hidden')) {
        rootEl.classList.add('bmw-csl-hidden');
      }
      if (hudMem.radarEl) {
        restoreRadar();
      }
      rafId = requestAnimationFrame(renderFrame);
      return;
    }

    var t = readLiveTelemetry();
    if (!t.visible) {
      rootEl.classList.add('bmw-csl-hidden');
      resetAllHud(false);
      stopLoop();
      return;
    }

    if (!mountClusterIntoHud(getHudEl())) {
      if (!rootEl.classList.contains('bmw-csl-hidden')) {
        rootEl.classList.add('bmw-csl-hidden');
      }
      if (hudMem.radarEl) {
        restoreRadar();
      }
      rafId = requestAnimationFrame(renderFrame);
      return;
    }

    rootEl.classList.remove('bmw-csl-hidden');

    var sc = clampVal(cppState.scale, 70, 125) / 100;
    var bot = clampVal(cppState.bottom, 0, 90);
    rootEl.style.bottom = bot + 'px';
    if (cppState.align === 1) {
      rootEl.style.justifyContent = 'flex-start';
      rootEl.style.paddingLeft = '24px';
      rootEl.style.paddingRight = '0';
      wrapEl.style.transformOrigin = 'bottom left';
    } else if (cppState.align === 2) {
      rootEl.style.justifyContent = 'flex-end';
      rootEl.style.paddingLeft = '0';
      rootEl.style.paddingRight = '24px';
      wrapEl.style.transformOrigin = 'bottom right';
    } else {
      rootEl.style.justifyContent = 'center';
      rootEl.style.paddingLeft = '0';
      rootEl.style.paddingRight = '0';
      wrapEl.style.transformOrigin = 'bottom center';
    }
    var hudCompNow = getHudComp();
    var hudElNow = (hudCompNow && hudCompNow.$el) ? hudCompNow.$el : null;
    var scaledNow = isRadarScaledNow(hudCompNow, hudElNow);
    var targetZoom = scaledNow ? 1.48 : 1.0;
    if (scaledNow && wrapEl.offsetWidth > 40 && typeof window !== 'undefined' && window.innerWidth > 200) {
      var maxZoom = (window.innerWidth * 0.94) / (wrapEl.offsetWidth * sc);
      if (maxZoom < targetZoom) {
        targetZoom = maxZoom > 1.0 ? maxZoom : 1.0;
      }
    }
    smoothZoom += (targetZoom - smoothZoom) * 0.28;
    if (Math.abs(targetZoom - smoothZoom) < 0.004) smoothZoom = targetZoom;

    wrapEl.style.opacity = '1';
    wrapEl.style.transform = 'scale(' + (sc * smoothZoom).toFixed(4) + ')';

    // Smooth 60 FPS interpolation
    smoothSpeed += (t.speed - smoothSpeed) * 0.35;
    if (Math.abs(t.speed - smoothSpeed) < 0.25) smoothSpeed = t.speed;
    smoothRpm += (t.rpm - smoothRpm) * 0.30;
    if (Math.abs(t.rpm - smoothRpm) < 15) smoothRpm = t.rpm;

    // Selective shell transparency + Glass / Speed fade
    var baseBgOp = clampVal(cppState.opacity, 0, 100) / 100;
    var isGlass = cppState.bg_style !== 0;
    var targetBgOp = baseBgOp;
    if (cppState.dynamic_fade) {
      var fadeT = clampVal((smoothSpeed - 60) / 100, 0, 1);
      targetBgOp = baseBgOp * (1 - 0.45 * fadeT);
    }
    smoothBgOp += (targetBgOp - smoothBgOp) * 0.14;
    if (Math.abs(targetBgOp - smoothBgOp) < 0.005) smoothBgOp = targetBgOp;

    var curTheme = ensureTheme(cppState.theme);
    var blinkOn = (Math.floor(Date.now() / 420) % 2) === 0;
    var lOn = t.turnLeft && (t.turnLNative || blinkOn);
    var rOn = t.turnRight && (t.turnRNative || blinkOn);
    var now = new Date();
    var timeStr = pad2(now.getHours()) + ':' + pad2(now.getMinutes());

    if (curTheme !== 'bmw' && dynRefs && window.__sokolovdsClusterThemes && window.__sokolovdsClusterThemes[curTheme]) {
      try {
        window.__sokolovdsClusterThemes[curTheme].update(dynRefs, {
          speed: smoothSpeed,
          rpm: smoothRpm,
          maxRpm: t.maxRpm,
          fuelPct: t.fuelPct,
          fuelTxt: t.fuelTxt,
          cleanPct: t.cleanPct,
          hpPct: t.hpPct,
          dmgLabel: t.dmgLabel,
          engTemp: t.engTemp,
          ambTxt: t.ambTxt,
          mileage: t.mileage,
          gear: t.gear,
          engineOn: t.engineOn,
          lights: t.lights,
          belt: t.belt,
          doorsLocked: t.doorsLocked,
          checkEngine: t.checkEngine,
          turnLActive: lOn,
          turnRActive: rOn,
          blinkOn: blinkOn,
          alertText: t.alertText,
          alertSev: t.alertSev,
          isElectro: t.isElectro,
          timeStr: timeStr
        }, { bgOp: smoothBgOp, isGlass: isGlass });

        syncGameHud(true);
        rafId = requestAnimationFrame(renderFrame);
        return;
      } catch (eDyn) {
        activeTheme = 'bmw';
        dynRefs = null;
        setSvgVisible(bmwSvgEl, true);
        setSvgVisible(dynSvgEl, false);
      }
    }

    setAttr('csl-shell-bg', 'fill-opacity', smoothBgOp.toFixed(3));
    var borderOp = isGlass ? (0.14 + smoothBgOp * 0.24) : (smoothBgOp * 0.24);
    setAttr('csl-shell-bg', 'stroke-opacity', borderOp.toFixed(3));
    var rimOp = isGlass ? (0.08 + smoothBgOp * 0.12) : (smoothBgOp * 0.07);
    setAttr('csl-shell-rim', 'stroke-opacity', rimOp.toFixed(3));
    var sheenOp = (isGlass && smoothBgOp > 0.05) ? (0.35 + smoothBgOp * 0.65) : 0;
    setAttr('csl-glass-sheen', 'opacity', sheenOp.toFixed(3));
    var botScrimOp = isGlass ? (0.16 + smoothBgOp * 0.22) : 0;
    setAttr('csl-glass-bottom', 'fill-opacity', botScrimOp.toFixed(3));
    setAttr('csl-red-base-l', 'opacity', smoothBgOp.toFixed(3));
    setAttr('csl-red-base-r', 'opacity', smoothBgOp.toFixed(3));

    var dispSpd = Math.round(clampVal(smoothSpeed, 0, 330));
    var spdFrac = clampVal(smoothSpeed / 330, 0, 1);
    var rpmFrac = clampVal(smoothRpm / t.maxRpm, 0, 1);
    var fuelFrac = clampVal(t.fuelPct / 100, 0, 1);
    var tempFrac = clampVal((t.engTemp - 50) / 100, 0, 1);
    var dmgFrac  = clampVal(t.hpPct / 100, 0, 1);

    setText('csl-spd-val', '' + dispSpd);

    var spdD = buildSubPath(P_SPD, spdFrac);
    setAttr('csl-spd-glow', 'd', spdD);
    setAttr('csl-spd-mid', 'd', spdD);
    setAttr('csl-spd-core', 'd', spdD);
    var spdTip = rootEl.querySelector('#csl-spd-tip');
    if (spdTip) {
      if (spdFrac > 0.003) {
        var sp = samplePoly(P_SPD, spdFrac);
        spdTip.setAttribute('transform', 'translate(' + sp.x.toFixed(1) + ',' + sp.y.toFixed(1) + ')');
        spdTip.setAttribute('opacity', '1');
      } else {
        spdTip.setAttribute('opacity', '0');
      }
    }
    updateTickHighlights(spdTickRefs, spdFrac, 0.85);

    var rpmD = buildSubPath(P_RPM, rpmFrac);
    var rpmRed = rpmFrac >= 0.82;
    setAttr('csl-rpm-glow', 'd', rpmD);
    setAttr('csl-rpm-mid', 'd', rpmD);
    setAttr('csl-rpm-core', 'd', rpmD);
    setAttr('csl-rpm-glow', 'stroke', rpmRed ? '#E22718' : '#FF451A');
    setAttr('csl-rpm-mid', 'stroke', rpmRed ? '#E22718' : '#FF3B24');
    var rpmTip = rootEl.querySelector('#csl-rpm-tip');
    if (rpmTip) {
      if (rpmFrac > 0.003) {
        var rp = samplePoly(P_RPM, rpmFrac);
        rpmTip.setAttribute('transform', 'translate(' + rp.x.toFixed(1) + ',' + rp.y.toFixed(1) + ')');
        rpmTip.setAttribute('opacity', '1');
      } else {
        rpmTip.setAttribute('opacity', '0');
      }
    }
    updateTickHighlights(rpmTickRefs, rpmFrac, 0.82);

    // Fuel light bar
    var fuelD = buildSubPath(P_FUEL, fuelFrac);
    var fuelLow = fuelFrac <= 0.15;
    setAttr('csl-fuel-glow', 'd', fuelD);
    setAttr('csl-fuel-core', 'd', fuelD);
    setAttr('csl-fuel-glow', 'stroke', fuelLow ? '#E22718' : '#38BDF8');
    setAttr('csl-fuel-core', 'stroke', fuelLow ? '#FF4528' : '#7DD3FC');
    setText('csl-fuel-txt', t.fuelTxt);

    // Temp light bar
    var tempD = buildSubPath(P_TEMP, tempFrac);
    var tempHot = t.engTemp >= 120;
    setAttr('csl-temp-glow', 'd', tempD);
    setAttr('csl-temp-core', 'd', tempD);
    setAttr('csl-temp-glow', 'stroke', tempHot ? '#E22718' : '#38BDF8');
    setAttr('csl-temp-core', 'stroke', tempHot ? '#FF4528' : '#7DD3FC');
    setText('csl-engtemp-txt', t.engTemp + ' C');

    // Damage / HP inner semi-arc
    var dmgD = buildSubPath(P_DMG, dmgFrac);
    var dmgClr = t.hpPct <= 35 ? '#E22718' : (t.hpPct <= 65 ? '#F59E0B' : '#00A8FF');
    setAttr('csl-dmg-glow', 'd', dmgD);
    setAttr('csl-dmg-arc', 'd', dmgD);
    setAttr('csl-dmg-glow', 'stroke', dmgClr);
    setAttr('csl-dmg-arc', 'stroke', dmgClr);
    setText('csl-dmg-val', t.dmgLabel);
    setAttr('csl-electro-ico', 'opacity', t.isElectro ? '0.95' : '0');

    // WASH indicator
    var washClr = t.cleanPct <= 25 ? '#E22718' : (t.cleanPct <= 55 ? '#F59E0B' : '#00A8FF');
    setText('csl-wash-txt', 'WASH ' + t.cleanPct + '%');
    var washBar = rootEl.querySelector('#csl-wash-bar');
    if (washBar) {
      washBar.setAttribute('width', '' + Math.round(76 * t.cleanPct / 100));
      washBar.setAttribute('fill', washClr);
    }
    setAttr('csl-wash-drop', 'stroke', washClr);

    // Icons & status
    setAttr('csl-lights', 'opacity', t.lights ? '1' : '0.18');

    var beltClr = t.belt ? '#22C55E' : '#EF4444';
    setAttr('csl-belt-head', 'fill', beltClr);
    setAttr('csl-belt-body', 'fill', beltClr);
    setAttr('csl-belt', 'opacity', t.belt ? '1' : ((t.speed > 15 && !blinkOn) ? '0.35' : '1'));

    var engClr = t.engineOn ? '#22C55E' : '#EF4444';
    setAttr('csl-engine-shape', 'stroke', engClr);
    setAttr('csl-engine-ico', 'opacity', t.engineOn ? '1' : '0.92');

    var lockClr = t.doorsLocked ? '#22C55E' : '#F59E0B';
    setAttr('csl-lock-shackle', 'stroke', lockClr);
    setAttr('csl-lock-body', 'stroke', lockClr);
    setAttr('csl-lock-ico', 'opacity', t.doorsLocked ? '0.92' : '1');

    setAttr('csl-check-eng', 'opacity', t.checkEngine ? '1' : '0.20');
    setAttr('csl-door-ico', 'opacity', t.doorAlert ? '1' : '0.22');
    setAttr('csl-warn', 'opacity', t.alertSev > 0 ? '1' : '0.18');
    setText('csl-gear', t.gear);
    setText('csl-ambient', t.ambTxt);

    var elAlert = rootEl.querySelector('#csl-alert');
    if (elAlert) {
      elAlert.textContent = t.alertText;
      elAlert.setAttribute('fill', t.alertSev === 2 ? '#FCA5A5' : (t.alertSev === 1 ? '#FFFFFF' : '#94A3B8'));
    }

    setText('csl-odo', t.mileage + ' km  ' + timeStr);

    setAttr('csl-turn-l-path', 'fill', lOn ? '#22C55E' : '#334155');
    setAttr('csl-turn-l', 'opacity', lOn ? '1' : '0.32');
    setAttr('csl-turn-r-path', 'fill', rOn ? '#22C55E' : '#334155');
    setAttr('csl-turn-r', 'opacity', rOn ? '1' : '0.32');

    syncGameHud(true);

    rafId = requestAnimationFrame(renderFrame);
  }

  function applyVeh(d) {
    if (!d) return;
    cppState.visible = !!d.visible;
    cppState.theme = typeof d.theme === 'string' ? d.theme : 'bmw';
    cppState.scale = typeof d.scale === 'number' ? d.scale : 100;
    cppState.bottom = typeof d.bottom === 'number' ? d.bottom : 18;
    cppState.opacity = typeof d.opacity === 'number' ? d.opacity : 85;
    cppState.map_opacity = typeof d.map_opacity === 'number' ? d.map_opacity : 100;
    cppState.bg_style = typeof d.bg_style === 'number' ? d.bg_style : 1;
    cppState.dynamic_fade = !!d.dynamic_fade;
    cppState.align = typeof d.align === 'number' ? d.align : 0;

    cppState.speed = typeof d.speed === 'number' ? d.speed : 0;
    cppState.max_speed = typeof d.max_speed === 'number' ? d.max_speed : 330;
    cppState.rpm = typeof d.rpm === 'number' ? d.rpm : 0;
    cppState.max_rpm = typeof d.max_rpm === 'number' ? d.max_rpm : 8000;
    cppState.fuel_pct = typeof d.fuel_pct === 'number' ? d.fuel_pct : 100;
    cppState.temp_c = typeof d.temp_c === 'number' ? d.temp_c : 90;
    cppState.hp_pct = typeof d.hp_pct === 'number' ? d.hp_pct : 100;
    cppState.clean_pct = typeof d.clean_pct === 'number' ? d.clean_pct : 100;
    cppState.mileage = typeof d.mileage === 'number' ? d.mileage : 0;
    cppState.gear = typeof d.gear === 'string' ? d.gear : 'P';
    cppState.lights = !!d.lights;
    cppState.belt = !!d.belt;
    cppState.doors_locked = d.doors_locked !== false;
    cppState.engine = !!d.engine;
    cppState.turn_left = !!d.turn_left;
    cppState.turn_right = !!d.turn_right;
    cppState.is_electro = !!d.is_electro;
    cppState.alert_text = typeof d.alert_text === 'string' ? d.alert_text : 'M DRIVE READY';
    cppState.alert_sev = typeof d.alert_sev === 'number' ? d.alert_sev : 0;
    cppState.door_alert = !!d.door_alert;

    if (!cppState.visible) {
      rootEl.classList.add('bmw-csl-hidden');
      stopLoop();
      resetAllHud(false);
      return;
    }

    cancelSpeedoRestoreTimer();
    hudCheckTick = 0;

    if (!rafId) {
      rafId = requestAnimationFrame(renderFrame);
    }
  }

  if (typeof root.wsOn === 'function') {
    root.wsOn('veh', applyVeh);
  }
})();
