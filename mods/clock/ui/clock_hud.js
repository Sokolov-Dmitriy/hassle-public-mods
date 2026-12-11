// sokolovds.clock - on-screen clock with milliseconds (Hassle Workshop page script).
// The host runs it with `root` in scope; the plugin appends the call
// arguments: (enabled, fontSize, style, position, hideWithHud).
(function (enabled, fontSize, style, position, hideWithHud) {
  if (!root) return;

  var MOD_ID = 'sokolovds.clock';
  var STYLE_HASSLE = 0;
  var STYLE_WORKSHOP = 1;
  var STYLE_RESELLER = 2;
  var POS_BOTTOM_CENTER = 0;
  var POS_UNDER_MAP = 1;
  var MIN_SIZE = 12;
  var MAX_SIZE = 30;
  var DEFAULT_SIZE = 15;
  var TICK_MS = 25;
  var SLOW_TICKS = 10; // 10 * 25 ms = 250 ms: HUD visibility, minimap geometry, placement
  var LIFT_ATTR = 'data-ws-mod-lift';
  var MAP_FALLBACK = 0;
  var MAP_RADMIR = 1; // minimap at the bottom left
  var MAP_HASSLE = 2; // minimap at the top left

  var STYLE_CLASSES = ['wsclk-hassle', 'wsclk-workshop', 'wsclk-reseller'];
  // Size-dependent metrics per style, as a fraction of the font size.
  // Colors, weights and shadows live in clock_hud.css.
  var STYLE_METRICS = [
    { padY: 0.33, padX: 0.93, icon: 0, iconGap: 0, msScale: 0 },          // hassle: no icon, same-size ms
    { padY: 0.42, padX: 1.00, icon: 0.96, iconGap: 0.44, msScale: 0.72 }, // workshop: clock icon
    { padY: 0.36, padX: 0.92, icon: 0.38, iconGap: 0.50, msScale: 0.78 }  // reseller: orange dot
  ];

  function limit(x, lo, hi) { return x < lo ? lo : (x > hi ? hi : x); }
  function clampSize(x) { return limit(Math.round(x) || DEFAULT_SIZE, MIN_SIZE, MAX_SIZE); }
  function normStyle(x) {
    x = Math.round(x);
    return (x === STYLE_WORKSHOP || x === STYLE_RESELLER) ? x : STYLE_HASSLE;
  }
  function normPos(x) { return Math.round(x) === POS_UNDER_MAP ? POS_UNDER_MAP : POS_BOTTOM_CENTER; }
  function pad(n, width) {
    var s = '' + n;
    while (s.length < width) s = '0' + s;
    return s;
  }
  function px(n) { return n + 'px'; }

  // Same page evaluated again (Hud reopened): just apply the new settings.
  if (root.__sokolovdsClockReady && root.querySelector && root.querySelector('#sokolovds-clock')) {
    try {
      if (window.sokolovdsClockSet) window.sokolovdsClockSet(enabled, fontSize, style, position, hideWithHud);
    } catch (e) {}
    return;
  }

  // A previous instance on a reloaded page: undo its minimap lift and stop its timer.
  if (window.__sokolovdsClockResetLift) {
    try { window.__sokolovdsClockResetLift(); } catch (e) {}
  }
  if (window.__sokolovdsClockIv) {
    try { clearInterval(window.__sokolovdsClockIv); } catch (e) {}
    window.__sokolovdsClockIv = 0;
  }

  root.__sokolovdsClockReady = 1;
  root.style.cssText = 'position:fixed;left:0;top:0;width:100%;height:100%;z-index:90000;pointer-events:none;';

  var clock = root.querySelector ? root.querySelector('#sokolovds-clock') : null;
  if (!clock) return;
  var frame = root.querySelector('#sokolovds-clock-frame');
  var body = root.querySelector('#sokolovds-clock-body');
  var icon = root.querySelector('#sokolovds-clock-ico');
  var hmsEl = root.querySelector('#sokolovds-clock-hms');
  var msEl = root.querySelector('#sokolovds-clock-ms');
  if (!frame || !body || !icon || !hmsEl || !msEl) return;

  var settings = {
    enabled: !!enabled,
    size: clampSize(fontSize),
    style: normStyle(style),
    pos: normPos(position),
    hideWithHud: hideWithHud === undefined ? true : !!hideWithHud
  };
  var state = { shown: false, lastHms: '', slowTick: 0, needSlow: true, frameW: 0, frameH: 0, map: null };
  var lift = { el: null, base: 0, amount: 0, vh: 0, savedBottom: '' };
  var timer = 0;

  // ---- Minimap lift (Radmir HUD) ------------------------------------------
  // Radmir HUD places the minimap with `position:absolute; bottom:4.68vh`. In the
  // "under map" mode the clock sits at the bottom edge, so the minimap is raised
  // through its inline `bottom`. The node is tagged with LIFT_ATTR, a foreign
  // inline `bottom` is never overwritten and only our own value is restored.

  function isOwnLift(el) {
    if (!el || el !== lift.el) return false;
    var bottom = parseFloat(el.style.bottom); // numeric: Gameface may normalize '123px'
    return !isNaN(bottom) && Math.abs(bottom - (lift.base + lift.amount)) < 0.5;
  }

  function forgetLift() {
    if (lift.el) {
      try {
        if (lift.el.getAttribute(LIFT_ATTR) === MOD_ID) lift.el.removeAttribute(LIFT_ATTR);
      } catch (e) {}
    }
    lift.el = null;
    lift.base = 0;
    lift.amount = 0;
    lift.vh = 0;
    lift.savedBottom = '';
  }

  function resetLift() {
    if (!lift.el) return;
    try {
      if (isOwnLift(lift.el)) lift.el.style.bottom = lift.savedBottom;
    } catch (e) {}
    forgetLift();
  }

  function applyLift(wrap, amount, vh) {
    // Another node, or the resolution changed (the game offset is in vh): start over.
    if (lift.el && (lift.el !== wrap || lift.vh !== vh)) resetLift();
    // The game or another mod changed `bottom` after us: hand it over, never restore over it.
    if (lift.el === wrap && !isOwnLift(wrap)) forgetLift();
    // Lift only if the inline `bottom` is ours or free.
    if (amount <= 0 || (lift.el !== wrap && wrap.style.bottom)) {
      if (lift.el === wrap) resetLift();
      return;
    }
    if (lift.el !== wrap) {
      var base = parseFloat(getComputedStyle(wrap).bottom);
      if (isNaN(base)) base = Math.round(vh * 0.0468);
      lift.el = wrap;
      lift.base = base;
      lift.vh = vh;
      lift.savedBottom = wrap.style.bottom || '';
      try { wrap.setAttribute(LIFT_ATTR, MOD_ID); } catch (e) {}
    }
    lift.amount = amount;
    if (!isOwnLift(wrap)) wrap.style.bottom = px(lift.base + amount);
  }

  // ---- Minimap geometry (read-only) ---------------------------------------

  function measureMap() {
    try {
      var hud = interface('Hud');
      var el = hud && hud.$el;
      if (el && el.querySelector) {
        var radmirWrap = el.querySelector('.hud-radmir-radar');
        var radmir = el.querySelector('.hud-radmir-radar__radar');
        var r = (radmir && radmir.getBoundingClientRect) ? radmir.getBoundingClientRect() : null;
        if (r && r.width > 20 && r.height > 20) {
          var ownAmount = isOwnLift(radmirWrap) ? lift.amount : 0;
          state.map = {
            kind: MAP_RADMIR, wrap: radmirWrap,
            cx: r.left + r.width * 0.5, naturalBottom: r.bottom + ownAmount, height: r.height
          };
          return;
        }
        var hassle = el.querySelector('.hud-hassle-radar__map');
        var h = (hassle && hassle.getBoundingClientRect) ? hassle.getBoundingClientRect() : null;
        if (h && h.width > 20 && h.height > 20) {
          var cx = h.left + h.width * 0.5;
          var inner = hassle.querySelector('.hud-hassle-map');
          var ir = (inner && inner.getBoundingClientRect) ? inner.getBoundingClientRect() : null;
          if (ir && ir.width > 20) cx = ir.left + ir.width * 0.5;
          state.map = { kind: MAP_HASSLE, wrap: null, cx: cx, naturalBottom: h.bottom, height: h.height };
          return;
        }
      }
    } catch (e) {}
    if (!state.map) {
      var vh = window.innerHeight || 1080; // Radmir HUD layout estimate
      state.map = { kind: MAP_FALLBACK, wrap: null, cx: vh * 0.1955, naturalBottom: vh * 0.9532, height: vh * 0.213 };
    }
  }

  // ---- Placement ----------------------------------------------------------

  function setPosition(left, top, bottom) {
    clock.style.left = left;
    clock.style.top = top;
    clock.style.bottom = bottom;
    clock.style.transform = 'translateX(-50%)';
  }

  function place() {
    if (settings.pos === POS_BOTTOM_CENTER) {
      resetLift();
      setPosition('50%', 'auto', '16px');
      return;
    }
    measureMap();
    var map = state.map;
    var w = clock.offsetWidth || 120;
    var h = clock.offsetHeight || 28;
    var vw = window.innerWidth || 1920;
    var vh = window.innerHeight || 1080;
    var half = Math.round(w * 0.5);
    var minCx = half + 8;
    var cx = Math.round(limit(map.cx, minCx, Math.max(minCx, vw - half - 8)));

    if (map.kind === MAP_HASSLE) {
      // Hassle HUD: the minimap is at the top, the clock goes right under it.
      resetLift();
      var top = Math.round(map.naturalBottom + 8);
      if (top + h > vh - 6) top = Math.max(6, Math.round(vh - h - 6));
      setPosition(px(cx), px(top), 'auto');
      return;
    }

    setPosition(px(cx), 'auto', '14px');
    if (map.kind !== MAP_RADMIR || !map.wrap) {
      resetLift();
      return;
    }
    // Raise the minimap until its visible bottom (the radar border reaches ~9% below
    // the radar) is 10px above the clock.
    var clockTop = vh - 14 - h;
    var visibleBottom = map.naturalBottom + map.height * 0.09;
    applyLift(map.wrap, Math.max(0, Math.ceil(visibleBottom - (clockTop - 10))), vh);
  }

  // ---- Look ---------------------------------------------------------------

  function workshopIcon(size) {
    return '<svg width="' + size + '" height="' + size + '" viewBox="0 0 24 24" fill="none" stroke="#00D9E8"' +
      ' stroke-width="2" stroke-linecap="round" stroke-linejoin="round">' +
      '<circle cx="12" cy="12" r="9.5"/><path d="M12 6.5 L12 12 L15.5 14.5"/></svg>';
  }

  // Workshop style: beveled frame drawn as an SVG polygon around the plate.
  function syncFrame() {
    if (settings.style !== STYLE_WORKSHOP) return;
    var w = clock.offsetWidth;
    var h = clock.offsetHeight;
    if (w < 10 || h < 10) return;
    if (Math.abs(w - state.frameW) <= 1 && Math.abs(h - state.frameH) <= 1) return;
    state.frameW = w;
    state.frameH = h;
    var c = Math.max(6, Math.round(h * 0.24)); // bevel size
    var points = [
      c + ',0.5', (w - c) + ',0.5', (w - 0.5) + ',' + c, (w - 0.5) + ',' + (h - c),
      (w - c) + ',' + (h - 0.5), c + ',' + (h - 0.5), '0.5,' + (h - c), '0.5,' + c
    ].join(' ');
    frame.setAttribute('width', String(w));
    frame.setAttribute('height', String(h));
    frame.setAttribute('viewBox', '0 0 ' + w + ' ' + h);
    frame.innerHTML = '<polygon points="' + points + '" fill="rgba(11,16,22,0.78)"' +
      ' stroke="rgba(88,185,204,0.58)" stroke-width="1"/>';
  }

  function applyStyle() {
    var size = settings.size;
    var m = STYLE_METRICS[settings.style];
    clock.className = STYLE_CLASSES[settings.style];
    body.style.padding = px(Math.round(size * m.padY)) + ' ' + px(Math.round(size * m.padX));
    hmsEl.style.fontSize = px(size);
    var msSize = m.msScale ? Math.max(10, Math.round(size * m.msScale)) : size;
    msEl.style.fontSize = px(msSize);
    msEl.style.minWidth = m.msScale ? px(Math.round(msSize * 1.95)) : '0';
    if (m.icon) {
      var iconSize = Math.max(6, Math.round(size * m.icon));
      icon.style.width = px(iconSize);
      icon.style.height = px(iconSize);
      icon.style.marginRight = px(Math.round(size * m.iconGap));
      icon.innerHTML = settings.style === STYLE_WORKSHOP ? workshopIcon(iconSize) : '';
    } else {
      icon.innerHTML = '';
    }
    state.frameW = 0;
    state.frameH = 0;
    state.lastHms = '';
    state.needSlow = true;
    if (clock.style.display !== 'none') {
      syncFrame();
      place();
    }
  }

  // ---- Visibility ---------------------------------------------------------

  function isVisible(node) {
    if (!node || node.nodeType !== 1) return false;
    for (var n = node; n && n.nodeType === 1; n = n.parentNode) {
      var cs = getComputedStyle(n);
      if (cs.display === 'none' || cs.visibility === 'hidden' || cs.opacity === '0') return false;
    }
    return true;
  }

  // The clock follows the game HUD and its minimap: no Hud component (game menu,
  // loading), HUD hidden (F7) or minimap hidden -> no clock. Vue state is checked
  // first; the DOM is only read.
  function isHudVisible() {
    try {
      var hud = interface('Hud');
      var el = hud && hud.$el;
      if (!isVisible(el)) return false;
      if (hud.radar && hud.radar.show === false) return false;
      var map = el.querySelector
        ? el.querySelector('.hud-radmir-radar__map,.hud-hassle-radar__map,.hud-radmir-radar__radar')
        : null;
      return isVisible(map);
    } catch (e) {
      return false;
    }
  }

  // ---- Lifecycle ----------------------------------------------------------

  function stop() {
    resetLift();
    if (window.__sokolovdsClockResetLift === resetLift) window.__sokolovdsClockResetLift = null;
    if (timer) {
      clearInterval(timer);
      if (window.__sokolovdsClockIv === timer) window.__sokolovdsClockIv = 0;
      timer = 0;
    }
  }

  function tick() {
    if (clock.isConnected === false) {
      stop();
      return;
    }
    // Every tick only updates the text; heavier checks run every SLOW_TICKS.
    var slow = state.needSlow || (++state.slowTick >= SLOW_TICKS);
    if (slow) {
      state.needSlow = false;
      state.slowTick = 0;
      if (document.body && !document.body.contains(clock)) {
        stop();
        return;
      }
      var show = settings.enabled && (!settings.hideWithHud || isHudVisible());
      clock.style.display = show ? 'flex' : 'none';
      if (show && !state.shown) {
        state.lastHms = '';
        state.frameW = 0;
        state.frameH = 0;
      }
      state.shown = show;
      if (!show) {
        resetLift();
        return;
      }
    }
    if (!state.shown) return;

    var now = new Date();
    var hms = pad(now.getHours(), 2) + ':' + pad(now.getMinutes(), 2) + ':' + pad(now.getSeconds(), 2);
    var ms = '.' + pad(now.getMilliseconds(), 3);
    if (msEl.textContent !== ms) msEl.textContent = ms;
    if (hms !== state.lastHms) {
      state.lastHms = hms;
      hmsEl.textContent = hms;
      syncFrame();
    }
    if (slow && settings.pos === POS_UNDER_MAP) place();
  }

  // Hooks used by the plugin (ClockSetScript / ClockResetLiftScript).
  window.__sokolovdsClockResetLift = resetLift;
  window.sokolovdsClockSet = function (on, size, st, pos, hide) {
    settings.enabled = !!on;
    settings.size = clampSize(size);
    settings.style = normStyle(st);
    settings.pos = normPos(pos);
    if (hide !== undefined) settings.hideWithHud = !!hide;
    applyStyle();
    tick();
  };

  applyStyle();
  tick();
  timer = setInterval(tick, TICK_MS);
  window.__sokolovdsClockIv = timer;
})
