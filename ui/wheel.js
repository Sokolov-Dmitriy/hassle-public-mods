(function (pageRoot) {
  var wheelRoot = (pageRoot && pageRoot.querySelector)
    ? pageRoot.querySelector('#ws-wheel-root')
    : document.getElementById('ws-wheel-root');
  if (!wheelRoot) return;

  if (window.__wsWheelCleanup) {
    window.__wsWheelCleanup();
  }

  var hostPage = pageRoot || wheelRoot;
  while (hostPage && !hostPage.wsOn) {
    hostPage = hostPage.parentNode;
  }

  var backdropEl = wheelRoot.querySelector('#ws-wheel-backdrop');
  var stageEl = wheelRoot.querySelector('#ws-wheel-stage');
  var sectorsG = wheelRoot.querySelector('#ws-wheel-sectors');
  var dividersG = wheelRoot.querySelector('#ws-wheel-dividers');
  var rimsG = wheelRoot.querySelector('#ws-wheel-rims');
  var itemsEl = wheelRoot.querySelector('#ws-wheel-items');
  var titleEl = wheelRoot.querySelector('#ws-wheel-title');
  var counterEl = wheelRoot.querySelector('#ws-wheel-counter');
  var counterTextEl = wheelRoot.querySelector('#ws-wheel-counter-text');
  var categoryEl = wheelRoot.querySelector('#ws-wheel-category');
  var ammoHudEl = (pageRoot && pageRoot.querySelector)
    ? pageRoot.querySelector('#ws-ammo-hud')
    : document.getElementById('ws-ammo-hud');
  var ammoHudClipEl = ammoHudEl ? ammoHudEl.querySelector('#ws-ammo-hud-clip') : document.getElementById('ws-ammo-hud-clip');
  var ammoHudSepEl = ammoHudEl ? ammoHudEl.querySelector('#ws-ammo-hud-sep') : document.getElementById('ws-ammo-hud-sep');
  var ammoHudTotalEl = ammoHudEl ? ammoHudEl.querySelector('#ws-ammo-hud-total') : document.getElementById('ws-ammo-hud-total');

  var CX = 320;
  var CY = 320;
  var R_IN = 128;
  var R_OUT = 246;
  var R_MID = 186;
  var R_ARC = 246;
  var DEADZONE_PX = 28;
  var SVG_NS = 'http:' + '//www.w3.org/2000/svg';
  var MOD_ID = 'sokolovds.weapon-wheel';
  var HIDE_ATTR = 'data-ws-mod-hide';
  var hiddenNativeNodes = [];

  function isPageDetached() {
    if (!wheelRoot || wheelRoot.isConnected === false) return true;
    if (typeof document !== 'undefined' && document.body &&
        typeof document.body.contains === 'function' &&
        !document.body.contains(wheelRoot)) {
      return true;
    }
    return false;
  }

  function createModEl(tag) {
    var el = document.createElement(tag);
    el.setAttribute('data-ws-mod', MOD_ID);
    return el;
  }

  function createModSvgEl(tag) {
    var el = document.createElementNS(SVG_NS, tag);
    el.setAttribute('data-ws-mod', MOD_ID);
    return el;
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

  function restoreNativeNode(el, rec) {
    if (!el) return;
    var hideOwner = el.getAttribute ? el.getAttribute(HIDE_ATTR) : null;
    var modOwner = el.getAttribute ? el.getAttribute('data-ws-mod') : null;
    if ((hideOwner && hideOwner !== MOD_ID) || (modOwner && modOwner !== MOD_ID)) return;
    if (el.style) {
      restoreStyleProp(el, 'opacity', 'opacity', rec ? rec.opacity : '');
      restoreStyleProp(el, 'visibility', 'visibility', rec ? rec.visibility : '');
      restoreStyleProp(el, 'pointerEvents', 'pointer-events', rec ? rec.pointerEvents : '');
      if (rec ? !rec.hadStyleAttr : !el.getAttribute('style')) {
        el.removeAttribute('style');
      }
    }
    if (hideOwner === MOD_ID) {
      el.removeAttribute(HIDE_ATTR);
    }
    if (modOwner === MOD_ID) {
      el.removeAttribute('data-ws-mod');
    }
  }

  function restoreNativeSelector() {
    for (var i = 0; i < hiddenNativeNodes.length; i++) {
      try {
        restoreNativeNode(hiddenNativeNodes[i].el, hiddenNativeNodes[i]);
      } catch (e) {}
    }
    hiddenNativeNodes = [];

    var scanRoots = [];
    var hud = readHudInterface();
    if (hud && hud.$el && hud.$el.querySelectorAll) scanRoots.push(hud.$el);
    if (typeof document !== 'undefined' && document.querySelectorAll) scanRoots.push(document);
    for (var r = 0; r < scanRoots.length; r++) {
      try {
        var strays = scanRoots[r].querySelectorAll('.hud-radmir-weapon-selector');
        for (var s = 0; s < strays.length; s++) {
          var node = strays[s];
          var hideOwner = node.getAttribute ? node.getAttribute(HIDE_ATTR) : null;
          var modOwner = node.getAttribute ? node.getAttribute('data-ws-mod') : null;
          if (hideOwner === MOD_ID || modOwner === MOD_ID) {
            restoreNativeNode(node, null);
          }
        }
      } catch (e) {}
    }
  }

  function syncHideNativeSelector() {
    if (!compactHudEnabled) {
      restoreNativeSelector();
      return;
    }

    var kept = [];
    for (var k = 0; k < hiddenNativeNodes.length; k++) {
      if (hiddenNativeNodes[k].el && hiddenNativeNodes[k].el.isConnected !== false) {
        kept.push(hiddenNativeNodes[k]);
      }
    }
    hiddenNativeNodes = kept;

    var hud = readHudInterface();
    var hudEl = (hud && hud.$el && hud.$el.querySelectorAll) ? hud.$el : document;
    if (!hudEl || !hudEl.querySelectorAll) return;

    var list = hudEl.querySelectorAll('.hud-radmir-weapon-selector');
    for (var i = 0; i < list.length; i++) {
      var el = list[i];
      var hideOwner = el.getAttribute ? el.getAttribute(HIDE_ATTR) : null;
      var modOwner = el.getAttribute ? el.getAttribute('data-ws-mod') : null;
      if ((hideOwner && hideOwner !== MOD_ID) || (modOwner && modOwner !== MOD_ID)) continue;
      if (modOwner === MOD_ID) {
        try { el.removeAttribute('data-ws-mod'); } catch (e) {}
      }

      var known = false;
      for (var j = 0; j < hiddenNativeNodes.length; j++) {
        if (hiddenNativeNodes[j].el === el) {
          known = true;
          break;
        }
      }
      if (!known) {
        hiddenNativeNodes.push({
          el: el,
          hadStyleAttr: !!(el.getAttribute && el.getAttribute('style')),
          opacity: (el.style && el.style.opacity) ? el.style.opacity : '',
          visibility: (el.style && el.style.visibility) ? el.style.visibility : '',
          pointerEvents: (el.style && el.style.pointerEvents) ? el.style.pointerEvents : ''
        });
      }
      if (hideOwner !== MOD_ID) {
        try { el.setAttribute(HIDE_ATTR, MOD_ID); } catch (e) {}
      }
      if (el.style) {
        if (el.style.opacity !== '0') el.style.opacity = '0';
        if (el.style.visibility !== 'hidden') el.style.visibility = 'hidden';
        if (el.style.pointerEvents !== 'none') el.style.pointerEvents = 'none';
      }
    }
  }

  var disposed = false;
  var autoCloseTimer = null;
  var autoCloseMs = 0;
  var fromScrollMode = false;
  var ignoreScrollUntil = 0;
  var hasMouseRef = false;
  var lastMouseX = 0;
  var lastMouseY = 0;
  var detectedSlot0WeaponId = 0;
  var hostReportedSlot0Weapon = false;
  var compactHudEnabled = false;
  var compactHudTimer = null;
  var lastKnownWeapon = -1;
  var lastKnownClip = -1;
  var lastKnownTotal = -1;

  var state = {
    open: false,
    mode: 0,
    scale: 100,
    bgDim: 0,
    accent: '#8CE68C',
    activeSlot: 0,
    hoveredIdx: -1,
    hoveredSlot: -1,
    sectors: []
  };

  function emit(ev, obj) {
    if (hostPage && hostPage.wsEmit) {
      hostPage.wsEmit(ev, obj || {});
    }
  }

  function clearAutoClose() {
    if (autoCloseTimer !== null) {
      clearTimeout(autoCloseTimer);
      autoCloseTimer = null;
    }
  }

  function armAutoClose() {
    clearAutoClose();
    if (!state.open || autoCloseMs <= 0) return;
    autoCloseTimer = setTimeout(function () {
      autoCloseTimer = null;
      if (!state.open) return;
      if (fromScrollMode || state.hoveredSlot < 0) {
        emit('cancel', {});
      } else {
        emit('select', { slot: state.hoveredSlot });
      }
    }, autoCloseMs);
  }

  function findSectorIndexBySlot(slot) {
    for (var i = 0; i < state.sectors.length; i++) {
      if (state.sectors[i].slot === slot) return i;
    }
    return -1;
  }

  function readHudInterface() {
    try {
      if (typeof window.getInterface === 'function') {
        return window.getInterface('Hud');
      }
      if (typeof window.interface === 'function') {
        return window.interface('Hud');
      }
    } catch (err) {}
    return null;
  }

  function readHudInfo() {
    var hud = readHudInterface();
    return (hud && hud.info) ? hud.info : null;
  }

  function positionCompactHud() {
    if (!ammoHudEl) return;
    var vw = window.innerWidth || (document.documentElement && document.documentElement.clientWidth) || 1920;
    var vh = window.innerHeight || (document.documentElement && document.documentElement.clientHeight) || 1080;
    var left = Math.round(vw - 240 - 34);
    var top = Math.round(vh - 44 - 28);
    if (left < 0) left = 0;
    if (top < 0) top = 0;
    ammoHudEl.style.left = left + 'px';
    ammoHudEl.style.top = top + 'px';
  }

  function isNoAmmoWeapon(wid) {
    if (wid <= 0) return true;
    if (wid >= 1 && wid <= 15 && wid !== 9) return true;
    if (wid === 46) return true;
    return false;
  }

  function isSingleAmmoWeapon(wid) {
    if (wid === 9) return true;
    if (wid >= 16 && wid <= 18) return true;
    if (wid >= 35 && wid <= 43) return true;
    return false;
  }

  function renderCompactHud(optWeapon, optClip, optTotal) {
    if (!ammoHudEl) return;
    if (!compactHudEnabled) {
      restoreNativeSelector();
      ammoHudEl.className = 'ww-ammo-hud ws-ammo-hud-hidden';
      return;
    }
    syncHideNativeSelector();
    var hud = readHudInterface();
    var info = (hud && hud.info) ? hud.info : null;
    if (!info || info.show === false || hud.hudIsManuallyHidden === true ||
        (hud.speedometer && hud.speedometer.show === true)) {
      ammoHudEl.className = 'ww-ammo-hud ws-ammo-hud-hidden';
      return;
    }

    if (typeof optWeapon === 'number') {
      lastKnownWeapon = optWeapon;
    } else if (typeof info.weapon === 'number') {
      lastKnownWeapon = info.weapon;
    }
    var wid = lastKnownWeapon;
    if (isNoAmmoWeapon(wid)) {
      ammoHudEl.className = 'ww-ammo-hud ws-ammo-hud-hidden';
      return;
    }

    if (typeof optClip === 'number') {
      lastKnownClip = optClip;
    } else if (typeof info.ammoInClip === 'number') {
      lastKnownClip = info.ammoInClip;
    }
    if (typeof optTotal === 'number') {
      lastKnownTotal = optTotal;
    } else if (typeof info.totalAmmo === 'number') {
      lastKnownTotal = info.totalAmmo;
    }

    var clipVal = (lastKnownClip >= 0) ? lastKnownClip : 0;
    var totalVal = (lastKnownTotal >= 0) ? lastKnownTotal : 0;

    if (isSingleAmmoWeapon(wid)) {
      if (ammoHudClipEl) {
        ammoHudClipEl.textContent = String(totalVal);
        ammoHudClipEl.className = (totalVal <= 1) ? 'ww-ammo-clip ww-ammo-low ws-ammo-hud-low' : 'ww-ammo-clip';
      }
      if (ammoHudSepEl) ammoHudSepEl.style.display = 'none';
      if (ammoHudTotalEl) ammoHudTotalEl.style.display = 'none';
    } else {
      var meta = getHudWeaponMeta(wid, true);
      var lowThresh = (meta.clipSize > 0) ? Math.max(1, Math.floor(meta.clipSize * 0.25)) : 0;
      var isLow = (clipVal <= 0) || (lowThresh > 0 && clipVal <= lowThresh);
      if (ammoHudClipEl) {
        ammoHudClipEl.textContent = String(clipVal);
        ammoHudClipEl.className = isLow ? 'ww-ammo-clip ww-ammo-low ws-ammo-hud-low' : 'ww-ammo-clip';
      }
      if (ammoHudSepEl) ammoHudSepEl.style.display = '';
      if (ammoHudTotalEl) {
        ammoHudTotalEl.style.display = '';
        ammoHudTotalEl.textContent = String(totalVal);
      }
    }

    positionCompactHud();
    ammoHudEl.className = 'ww-ammo-hud';
  }

  function setCompactHudEnabled(en) {
    compactHudEnabled = !!en;
    if (compactHudEnabled) {
      syncHideNativeSelector();
      if (compactHudTimer === null) {
        compactHudTimer = setInterval(function () {
          if (checkDetachedCleanup()) return;
          renderCompactHud();
        }, 350);
      }
      renderCompactHud();
    } else {
      restoreNativeSelector();
      if (compactHudTimer !== null) {
        clearInterval(compactHudTimer);
        compactHudTimer = null;
      }
      if (ammoHudEl) {
        ammoHudEl.className = 'ww-ammo-hud ws-ammo-hud-hidden';
      }
    }
  }

  function syncSlot0FromHud() {
    var info = readHudInfo();
    if (info && typeof info.weapon === 'number' && state.activeSlot === 0) {
      detectedSlot0WeaponId = (info.weapon > 0) ? info.weapon : 0;
    }
  }

  function resolveEffectiveWeaponId(sec) {
    if (!sec) return 0;
    if (sec.slot === 0) {
      if (typeof sec.weaponId === 'number' && sec.weaponId > 0) {
        hostReportedSlot0Weapon = true;
        detectedSlot0WeaponId = sec.weaponId;
        return sec.weaponId;
      }
      if (hostReportedSlot0Weapon) {
        return 0;
      }
      return detectedSlot0WeaponId;
    }
    return sec.weaponId;
  }

  function centerStage() {
    if (!stageEl) return;
    var vw = window.innerWidth || (document.documentElement && document.documentElement.clientWidth) || 1920;
    var vh = window.innerHeight || (document.documentElement && document.documentElement.clientHeight) || 1080;
    var left = Math.round((vw - 640) * 0.5);
    var top = Math.round((vh - 640) * 0.5);
    if (left < 0) left = 0;
    if (top < 0) top = 0;
    stageEl.style.left = left + 'px';
    stageEl.style.top = top + 'px';
  }

  function getHudWeaponMeta(weaponId, isActive) {
    var res = {
      name: '',
      caliber: '',
      clipSize: 0,
      hasLiveAmmo: false,
      ammoInClip: -1,
      totalAmmo: -1
    };
    try {
      var info = readHudInfo();
      if (!info) return res;
      if (Array.isArray(info.weapons)) {
        for (var i = 0; i < info.weapons.length; i++) {
          var w = info.weapons[i];
          if (w && w.id === weaponId) {
            if (typeof w.name === 'string' && w.name) res.name = w.name;
            if (typeof w.caliber === 'string' && w.caliber) res.caliber = w.caliber;
            if (typeof w.clipSize === 'number' && w.clipSize > 0) res.clipSize = w.clipSize;
            break;
          }
        }
      }
      if (isActive && info.weapon === weaponId) {
        if (typeof info.totalAmmo === 'number' && info.totalAmmo >= 0) {
          res.totalAmmo = info.totalAmmo;
          res.hasLiveAmmo = true;
        }
        if (typeof info.ammoInClip === 'number' && info.ammoInClip >= 0) {
          res.ammoInClip = info.ammoInClip;
        }
      }
    } catch (err) {}
    return res;
  }

  function hexToRgba(hex, alpha) {
    if (typeof hex !== 'string' || hex.length !== 7 || hex.charAt(0) !== '#') {
      return 'rgba(140, 230, 140, ' + alpha + ')';
    }
    var r = parseInt(hex.substr(1, 2), 16);
    var g = parseInt(hex.substr(3, 2), 16);
    var b = parseInt(hex.substr(5, 2), 16);
    if (isNaN(r) || isNaN(g) || isNaN(b)) {
      return 'rgba(140, 230, 140, ' + alpha + ')';
    }
    return 'rgba(' + r + ',' + g + ',' + b + ',' + alpha + ')';
  }

  function polar(cx, cy, r, angle) {
    return {
      x: cx + r * Math.cos(angle),
      y: cy + r * Math.sin(angle)
    };
  }

  function sectorPath(a0, a1, rIn, rOut) {
    var p0 = polar(CX, CY, rOut, a0);
    var p1 = polar(CX, CY, rOut, a1);
    var p2 = polar(CX, CY, rIn, a1);
    var p3 = polar(CX, CY, rIn, a0);
    var largeArc = (a1 - a0) > Math.PI ? 1 : 0;
    return (
      'M ' + p0.x.toFixed(2) + ' ' + p0.y.toFixed(2) +
      ' A ' + rOut + ' ' + rOut + ' 0 ' + largeArc + ' 1 ' + p1.x.toFixed(2) + ' ' + p1.y.toFixed(2) +
      ' L ' + p2.x.toFixed(2) + ' ' + p2.y.toFixed(2) +
      ' A ' + rIn + ' ' + rIn + ' 0 ' + largeArc + ' 0 ' + p3.x.toFixed(2) + ' ' + p3.y.toFixed(2) +
      ' Z'
    );
  }

  function arcPath(a0, a1, r) {
    var p0 = polar(CX, CY, r, a0);
    var p1 = polar(CX, CY, r, a1);
    var largeArc = (a1 - a0) > Math.PI ? 1 : 0;
    return (
      'M ' + p0.x.toFixed(2) + ' ' + p0.y.toFixed(2) +
      ' A ' + r + ' ' + r + ' 0 ' + largeArc + ' 1 ' + p1.x.toFixed(2) + ' ' + p1.y.toFixed(2)
    );
  }

  function clearNode(node) {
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

  function makeFistSvg() {
    var s = createModSvgEl('svg');
    s.setAttribute('viewBox', '0 0 64 64');
    s.setAttribute('width', '50');
    s.setAttribute('height', '50');
    s.setAttribute('fill', 'none');

    var body = createModSvgEl('path');
    body.setAttribute('d', 'M14 31c0-6 2-13 6-16 2-1.5 5-.5 6 1.5 2-2.5 6-2 7.5.5 2-2 6-1.5 7.5 1 2.5-1 5.5 1 6 4l1 12c.5 5-2 10-6 13-3 2.3-4.5 4.5-4.5 8.5H23c0-3.8-2-6.5-5-9.5-3-3-4-7.5-4-15z');
    body.setAttribute('fill', '#9CA3AF');
    body.setAttribute('stroke', '#111316');
    body.setAttribute('stroke-width', '3.2');
    body.setAttribute('stroke-linejoin', 'round');
    s.appendChild(body);

    var fingers = createModSvgEl('path');
    fingers.setAttribute('d', 'M22 18v11M29 15.5v13M36.5 16.5v12.5M44 20v11M18 32c5-2.5 14-2 19 1.5');
    fingers.setAttribute('stroke', '#111316');
    fingers.setAttribute('stroke-width', '2.6');
    fingers.setAttribute('stroke-linecap', 'round');
    fingers.setAttribute('stroke-linejoin', 'round');
    s.appendChild(fingers);

    var thumb = createModSvgEl('path');
    thumb.setAttribute('d', 'M16 33c3-4 10-5 15-2 3 1.8 4.5 5 2 7.5-2.5 2.5-9 1.5-13 0');
    thumb.setAttribute('fill', '#B4BCC4');
    thumb.setAttribute('stroke', '#111316');
    thumb.setAttribute('stroke-width', '2.6');
    thumb.setAttribute('stroke-linecap', 'round');
    thumb.setAttribute('stroke-linejoin', 'round');
    s.appendChild(thumb);
    return s;
  }

  function makeFallbackGunSvg() {
    var s = createModSvgEl('svg');
    s.setAttribute('viewBox', '0 0 64 36');
    s.setAttribute('width', '74');
    s.setAttribute('height', '42');
    s.setAttribute('fill', 'none');
    var p = createModSvgEl('path');
    p.setAttribute('d', 'M8 11h42l6 4-6 3H36l-3 12h-7l2-12H16l-4 7H7l1-14z');
    p.setAttribute('fill', '#B8C0C8');
    p.setAttribute('stroke', '#111316');
    p.setAttribute('stroke-width', '2.6');
    p.setAttribute('stroke-linejoin', 'round');
    s.appendChild(p);
    return s;
  }

  function updateCenterHub() {
    syncSlot0FromHud();
    var idx = state.hoveredIdx;
    var sec = (idx >= 0 && idx < state.sectors.length) ? state.sectors[idx] : null;
    if (!sec) {
      for (var i = 0; i < state.sectors.length; i++) {
        if (state.sectors[i].active) {
          sec = state.sectors[i];
          break;
        }
      }
    }

    var totalAvail = 0;
    var secPos = 0;
    for (var j = 0; j < state.sectors.length; j++) {
      if (state.sectors[j].available) {
        totalAvail++;
        if (sec && state.sectors[j] === sec) {
          secPos = totalAvail;
        }
      }
    }

    if (!sec) {
      if (titleEl) titleEl.textContent = 'Кулаки';
      if (categoryEl) categoryEl.textContent = '';
      if (counterEl) counterEl.style.visibility = 'hidden';
      return;
    }

    if (!sec.available) {
      if (titleEl) titleEl.textContent = 'Пусто';
      if (categoryEl) categoryEl.textContent = sec.category || '';
      if (counterEl) counterEl.style.visibility = 'hidden';
      return;
    }

    var effectiveWid = resolveEffectiveWeaponId(sec);
    var hudMeta = getHudWeaponMeta(effectiveWid, !!sec.active);
    var dispName = '';
    var dispSub = '';
    if (effectiveWid === 0) {
      dispName = 'Кулаки';
      dispSub = '';
    } else if (effectiveWid === 1) {
      dispName = hudMeta.name || 'Кастет';
      dispSub = 'Ближний бой';
    } else {
      dispName = hudMeta.name || sec.label || '';
      dispSub = hudMeta.caliber || sec.caliber || sec.category || '';
    }

    if (titleEl) titleEl.textContent = dispName;
    if (categoryEl) categoryEl.textContent = dispSub;
    if (counterEl) {
      counterEl.style.visibility = 'visible';
      if (counterTextEl) {
        counterTextEl.textContent = secPos + ' / ' + totalAvail;
      }
    }
  }

  function renderWheel() {
    if (!sectorsG || !dividersG || !rimsG || !itemsEl) return;
    syncSlot0FromHud();
    centerStage();
    clearNode(sectorsG);
    clearNode(dividersG);
    clearNode(rimsG);
    clearNode(itemsEl);

    if (backdropEl) {
      backdropEl.style.backgroundColor = 'rgba(0, 0, 0, ' + (state.bgDim / 100).toFixed(2) + ')';
    }
    if (stageEl) {
      var k = state.scale / 100;
      stageEl.style.transform = 'scale(' + k.toFixed(2) + ')';
    }

    var n = state.sectors.length;
    if (n === 0) {
      updateCenterHub();
      return;
    }

    var twoPi = Math.PI * 2;
    var span = twoPi / n;
    var activeArcs = [];

    for (var i = 0; i < n; i++) {
      var sec = state.sectors[i];
      var mid = -Math.PI * 0.5 + i * span;
      var a0 = mid - span * 0.5;
      var a1 = mid + span * 0.5;
      var isHover = (i === state.hoveredIdx && sec.available);
      var isActive = !!sec.active;

      var basePath = createModSvgEl('path');
      basePath.setAttribute('d', sectorPath(a0, a1, R_IN, R_OUT));
      if (!sec.available) {
        basePath.setAttribute('class', 'ww-sector ww-sector-empty');
        basePath.setAttribute('fill', 'rgba(18, 20, 22, 0.40)');
      } else if (isHover) {
        basePath.setAttribute('class', 'ww-sector ww-sector-hover');
        basePath.setAttribute('fill', 'rgba(255, 255, 255, 0.25)');
      } else if (isActive) {
        basePath.setAttribute('class', 'ww-sector ww-sector-active');
        basePath.setAttribute('fill', 'rgba(10, 12, 14, 0.62)');
      } else {
        basePath.setAttribute('class', 'ww-sector ww-sector-idle');
        basePath.setAttribute('fill', 'rgba(18, 20, 22, 0.55)');
      }
      sectorsG.appendChild(basePath);

      if (isHover) {
        var tintPath = createModSvgEl('path');
        tintPath.setAttribute('class', 'ww-sector-tint');
        tintPath.setAttribute('d', sectorPath(a0, a1, R_IN, R_OUT));
        tintPath.setAttribute('fill', hexToRgba(state.accent, 0.26));
        sectorsG.appendChild(tintPath);
      }

      if (isHover || isActive) {
        activeArcs.push({ a0: a0, a1: a1, hover: isHover });
      }

      var dIn = polar(CX, CY, R_IN, a0);
      var dOut = polar(CX, CY, R_OUT, a0);
      var div = createModSvgEl('line');
      div.setAttribute('class', 'ww-divider');
      div.setAttribute('x1', dIn.x.toFixed(2));
      div.setAttribute('y1', dIn.y.toFixed(2));
      div.setAttribute('x2', dOut.x.toFixed(2));
      div.setAttribute('y2', dOut.y.toFixed(2));
      div.setAttribute('stroke', 'rgba(255, 255, 255, 0.34)');
      div.setAttribute('stroke-width', '1.5');
      dividersG.appendChild(div);

      if (sec.available) {
        var effectiveWid = resolveEffectiveWeaponId(sec);
        var hudMeta = getHudWeaponMeta(effectiveWid, isActive);
        var pos = polar(CX, CY, R_MID, mid);
        var isFistSlot = (sec.slot === 0);
        var dispMain = (hudMeta.hasLiveAmmo && hudMeta.totalAmmo >= 0)
          ? hudMeta.totalAmmo
          : ((typeof sec.ammoMain === 'number' && sec.ammoMain >= 0) ? sec.ammoMain : -1);
        var dispClip = (hudMeta.hasLiveAmmo && hudMeta.ammoInClip >= 0)
          ? hudMeta.ammoInClip
          : ((typeof sec.ammoClip === 'number' && sec.ammoClip > 0)
              ? sec.ammoClip
              : (hudMeta.clipSize > 0 ? hudMeta.clipSize : -1));
        if (!hudMeta.hasLiveAmmo && dispMain >= 0 && dispClip > dispMain) {
          dispClip = dispMain;
        }
        var hasAmmo = (dispMain >= 0 && !isFistSlot);
        var isSmall = (effectiveWid === 0 || effectiveWid === 1);
        var imgSize = isSmall ? 56 : 210;
        var yOff = hasAmmo ? -10 : 0;

        var img = createModEl('img');
        img.className = isSmall ? 'ws-wheel-icon-small ww-icon-small' : 'ws-wheel-icon-wide ww-icon-wide';
        img.style.left = (pos.x - imgSize * 0.5).toFixed(1) + 'px';
        img.style.top = (pos.y - imgSize * 0.5 + yOff).toFixed(1) + 'px';
        img.src = '/images/hud/weapon-selector/' + effectiveWid + '.png';
        (function (imgEl, containerEl, wid, isFist, cxPos, cyPos, yDelta) {
          imgEl.onerror = function () {
            if (!imgEl.getAttribute('data-fb')) {
              imgEl.setAttribute('data-fb', '1');
              imgEl.className = 'ws-wheel-icon-small ww-icon-small';
              imgEl.style.left = (cxPos - 28).toFixed(1) + 'px';
              imgEl.style.top = (cyPos - 28 + yDelta).toFixed(1) + 'px';
              imgEl.src = '/images/hud/' + wid + '.png';
              return;
            }
            if (imgEl.parentNode) imgEl.parentNode.removeChild(imgEl);
            var fb = createModEl('div');
            fb.className = 'ws-wheel-fist ww-fist';
            fb.style.left = (cxPos - 27).toFixed(1) + 'px';
            fb.style.top = (cyPos - 27 + yDelta).toFixed(1) + 'px';
            fb.appendChild(isFist ? makeFistSvg() : makeFallbackGunSvg());
            containerEl.appendChild(fb);
          };
        })(img, itemsEl, effectiveWid, isFistSlot, pos.x, pos.y, yOff);
        itemsEl.appendChild(img);

        if (hasAmmo) {
          var ammo = createModEl('div');
          ammo.className = 'ws-wheel-item-ammo ww-item-ammo';
          ammo.style.left = (pos.x - 60).toFixed(1) + 'px';
          ammo.style.top = (pos.y + 24).toFixed(1) + 'px';
          var mainSpan = createModEl('span');
          mainSpan.className = 'ws-ammo-main ww-item-ammo-main';
          mainSpan.textContent = String(dispMain);
          ammo.appendChild(mainSpan);
          if (dispClip > 0) {
            var clipSpan = createModEl('span');
            clipSpan.className = 'ws-ammo-clip ww-item-ammo-clip';
            clipSpan.textContent = '/ ' + String(dispClip);
            ammo.appendChild(clipSpan);
          }
          itemsEl.appendChild(ammo);
        }
      }
    }

    var innerRing = createModSvgEl('circle');
    innerRing.setAttribute('class', 'ww-ring-inner');
    innerRing.setAttribute('cx', String(CX));
    innerRing.setAttribute('cy', String(CY));
    innerRing.setAttribute('r', String(R_IN));
    innerRing.setAttribute('fill', 'none');
    innerRing.setAttribute('stroke', 'rgba(255, 255, 255, 0.16)');
    innerRing.setAttribute('stroke-width', '1.2');
    rimsG.appendChild(innerRing);

    var outerRing = createModSvgEl('circle');
    outerRing.setAttribute('class', 'ww-ring-outer');
    outerRing.setAttribute('cx', String(CX));
    outerRing.setAttribute('cy', String(CY));
    outerRing.setAttribute('r', String(R_OUT));
    outerRing.setAttribute('fill', 'none');
    outerRing.setAttribute('stroke', 'rgba(0, 0, 0, 0.72)');
    outerRing.setAttribute('stroke-width', '2.5');
    rimsG.appendChild(outerRing);

    for (var kIdx = 0; kIdx < activeArcs.length; kIdx++) {
      var aInfo = activeArcs[kIdx];
      var arc = createModSvgEl('path');
      arc.setAttribute('class', aInfo.hover ? 'ww-arc ww-arc-hover' : 'ww-arc ww-arc-active');
      arc.setAttribute('d', arcPath(aInfo.a0, aInfo.a1, R_ARC));
      arc.setAttribute('fill', 'none');
      arc.setAttribute('stroke', state.accent);
      arc.setAttribute('stroke-width', aInfo.hover ? '5' : '4.2');
      rimsG.appendChild(arc);
    }

    updateCenterHub();
  }

  function pickIndexAtPoint(clientX, clientY) {
    var n = state.sectors.length;
    if (!stageEl || n === 0) return -1;
    var rect = stageEl.getBoundingClientRect();
    var cx = rect.left + rect.width * 0.5;
    var cy = rect.top + rect.height * 0.5;
    var dx = clientX - cx;
    var dy = clientY - cy;
    var dead = DEADZONE_PX * (state.scale / 100);
    if (dx * dx + dy * dy < dead * dead) return -1;

    var rel = Math.atan2(dy, dx) + Math.PI * 0.5;
    var twoPi = Math.PI * 2;
    while (rel < 0) rel += twoPi;
    while (rel >= twoPi) rel -= twoPi;

    var span = twoPi / n;
    var shifted = rel + span * 0.5;
    if (shifted >= twoPi) shifted -= twoPi;
    var idx = Math.floor(shifted / span);
    if (idx < 0) idx = 0;
    if (idx >= n) idx = n - 1;
    return idx;
  }

  function stepAvailableSector(dir) {
    var n = state.sectors.length;
    if (n === 0) return;
    var start = state.hoveredIdx;
    if (start < 0) {
      start = findSectorIndexBySlot(state.activeSlot);
    }
    if (start < 0) start = 0;

    for (var step = 1; step <= n; step++) {
      var cand = (start + dir * step) % n;
      if (cand < 0) cand += n;
      if (state.sectors[cand].available) {
        if (cand !== state.hoveredIdx || state.sectors[cand].slot !== state.hoveredSlot) {
          state.hoveredIdx = cand;
          state.hoveredSlot = state.sectors[cand].slot;
          emit('hover', { slot: state.hoveredSlot });
          renderWheel();
        }
        armAutoClose();
        return;
      }
    }
  }

  function updateHoverFromMouse(clientX, clientY) {
    if (!state.open) return;
    var idx = pickIndexAtPoint(clientX, clientY);
    var slot = -1;
    if (idx >= 0 && idx < state.sectors.length && state.sectors[idx].available) {
      slot = state.sectors[idx].slot;
    }
    if (idx !== state.hoveredIdx || slot !== state.hoveredSlot) {
      state.hoveredIdx = idx;
      state.hoveredSlot = slot;
      emit('hover', { slot: slot });
      renderWheel();
    }
    armAutoClose();
  }

  function onMouseMove(e) {
    if (checkDetachedCleanup()) return;
    if (!state.open || fromScrollMode) return;
    if (!hasMouseRef) {
      hasMouseRef = true;
      lastMouseX = e.clientX;
      lastMouseY = e.clientY;
      return;
    }
    var mdx = e.clientX - lastMouseX;
    var mdy = e.clientY - lastMouseY;
    if (mdx * mdx + mdy * mdy < 16) return;
    lastMouseX = e.clientX;
    lastMouseY = e.clientY;
    updateHoverFromMouse(e.clientX, e.clientY);
  }

  function onMouseDown(e) {
    if (checkDetachedCleanup()) return;
    if (!state.open || fromScrollMode) return;
    if (e.button === 0) {
      updateHoverFromMouse(e.clientX, e.clientY);
      if (state.hoveredSlot >= 0) {
        emit('select', { slot: state.hoveredSlot });
      }
      e.preventDefault();
      e.stopPropagation();
    } else if (e.button === 2) {
      emit('cancel', {});
      e.preventDefault();
      e.stopPropagation();
    }
  }

  function onWheel(e) {
    if (checkDetachedCleanup()) return;
    if (!state.open || fromScrollMode) return;
    var delta = e.deltaY || 0;
    if (delta === 0) delta = -(e.wheelDelta || 0);
    if (delta !== 0) {
      stepAvailableSector(delta > 0 ? 1 : -1);
    } else {
      armAutoClose();
    }
    e.preventDefault();
    e.stopPropagation();
  }

  function onContextMenu(e) {
    if (checkDetachedCleanup()) return;
    if (!state.open || fromScrollMode) return;
    e.preventDefault();
    e.stopPropagation();
  }

  function onGameWeaponScroll() {
    if (checkDetachedCleanup() || disposed) return;
    if (compactHudEnabled) {
      syncHideNativeSelector();
    }
    if (Date.now() < ignoreScrollUntil) return;
    if (!state.open) {
      emit('scroll_open', {});
    } else {
      emit('scroll_refresh', {});
      armAutoClose();
    }
  }

  function onResize() {
    if (checkDetachedCleanup()) return;
    centerStage();
    if (compactHudEnabled) {
      positionCompactHud();
    }
  }

  function onEngineActiveWeapon(w) {
    if (checkDetachedCleanup()) return;
    if (!disposed && compactHudEnabled) {
      renderCompactHud(w);
    }
  }

  function onEngineAmmoChanged(clip, total) {
    if (checkDetachedCleanup()) return;
    if (!disposed && compactHudEnabled) {
      renderCompactHud(undefined, clip, total);
    }
  }

  function onEngineSlotsChanged() {
    if (checkDetachedCleanup()) return;
    if (!disposed && compactHudEnabled) {
      renderCompactHud();
    }
  }

  document.addEventListener('mousemove', onMouseMove);
  document.addEventListener('mousedown', onMouseDown);
  document.addEventListener('wheel', onWheel);
  document.addEventListener('contextmenu', onContextMenu);
  window.addEventListener('resize', onResize);
  centerStage();
  positionCompactHud();

  var engineHandle = null;
  var engineActiveHandle = null;
  var engineAmmoHandle = null;
  var engineSlotsHandle = null;
  if (window.engine && typeof window.engine.on === 'function') {
    engineHandle = window.engine.on('WeaponSelectorOpened', onGameWeaponScroll);
    engineActiveHandle = window.engine.on('SetActiveWeapon', onEngineActiveWeapon);
    engineAmmoHandle = window.engine.on('AmmoChanged', onEngineAmmoChanged);
    engineSlotsHandle = window.engine.on('WeaponSlotsChanged', onEngineSlotsChanged);
  }

  var unsubState = hostPage && hostPage.wsOn ? hostPage.wsOn('state', function (data) {
    if (!data || typeof data !== 'object') return;
    if (typeof data.mode === 'number') state.mode = data.mode;
    if (typeof data.scale === 'number') state.scale = data.scale;
    if (typeof data.bgDim === 'number') state.bgDim = data.bgDim;
    if (typeof data.accent === 'string') state.accent = data.accent;
    if (typeof data.activeSlot === 'number') state.activeSlot = data.activeSlot;
    if (typeof data.compactHud === 'boolean') {
      setCompactHudEnabled(data.compactHud);
    }
    if (Array.isArray(data.sectors)) state.sectors = data.sectors;
    renderWheel();
  }) : null;

  var unsubPrefs = hostPage && hostPage.wsOn ? hostPage.wsOn('prefs', function (data) {
    if (!data || typeof data !== 'object') return;
    if (typeof data.compactHud === 'boolean') {
      setCompactHudEnabled(data.compactHud);
    }
  }) : null;

  var unsubOpen = hostPage && hostPage.wsOn ? hostPage.wsOn('open', function (data) {
    state.open = true;
    fromScrollMode = !!(data && data.fromScroll);
    autoCloseMs = (data && typeof data.autoCloseMs === 'number') ? data.autoCloseMs : 0;
    hasMouseRef = false;
    state.hoveredSlot = state.activeSlot;
    state.hoveredIdx = findSectorIndexBySlot(state.activeSlot);
    wheelRoot.className = 'ww-root';
    renderWheel();
    armAutoClose();
  }) : null;

  var unsubScrollTick = hostPage && hostPage.wsOn ? hostPage.wsOn('scroll_tick', function (data) {
    if (!state.open) return;
    if (data && typeof data.autoCloseMs === 'number') {
      autoCloseMs = data.autoCloseMs;
    }
    state.hoveredSlot = state.activeSlot;
    state.hoveredIdx = findSectorIndexBySlot(state.activeSlot);
    renderWheel();
    armAutoClose();
  }) : null;

  var unsubClose = hostPage && hostPage.wsOn ? hostPage.wsOn('close', function () {
    clearAutoClose();
    state.open = false;
    fromScrollMode = false;
    autoCloseMs = 0;
    state.hoveredIdx = -1;
    state.hoveredSlot = -1;
    ignoreScrollUntil = Date.now() + 500;
    wheelRoot.className = 'ww-root ws-wheel-hidden';
  }) : null;

  function clearEngineSub(handle, eventName, fn) {
    if (handle && typeof handle.clear === 'function') {
      handle.clear();
    } else if (window.engine && typeof window.engine.off === 'function') {
      window.engine.off(eventName, fn);
    }
  }

  function cleanup() {
    if (disposed) return;
    disposed = true;
    clearAutoClose();
    setCompactHudEnabled(false);
    document.removeEventListener('mousemove', onMouseMove);
    document.removeEventListener('mousedown', onMouseDown);
    document.removeEventListener('wheel', onWheel);
    document.removeEventListener('contextmenu', onContextMenu);
    window.removeEventListener('resize', onResize);
    clearEngineSub(engineHandle, 'WeaponSelectorOpened', onGameWeaponScroll);
    clearEngineSub(engineActiveHandle, 'SetActiveWeapon', onEngineActiveWeapon);
    clearEngineSub(engineAmmoHandle, 'AmmoChanged', onEngineAmmoChanged);
    clearEngineSub(engineSlotsHandle, 'WeaponSlotsChanged', onEngineSlotsChanged);
    engineHandle = null;
    engineActiveHandle = null;
    engineAmmoHandle = null;
    engineSlotsHandle = null;
    if (unsubState) unsubState();
    if (unsubPrefs) unsubPrefs();
    if (unsubOpen) unsubOpen();
    if (unsubScrollTick) unsubScrollTick();
    if (unsubClose) unsubClose();
    if (window.__wsWheelCleanup === cleanup) {
      window.__wsWheelCleanup = null;
    }
  }

  function checkDetachedCleanup() {
    if (disposed || !isPageDetached()) return false;
    cleanup();
    return true;
  }

  window.__wsWheelCleanup = cleanup;
})(typeof root !== 'undefined' ? root : null);
