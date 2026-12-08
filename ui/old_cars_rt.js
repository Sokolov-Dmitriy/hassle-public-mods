(function() {
  var PREV = window.__wsOldCars;
  if (PREV && PREV.destroy) {
    try { PREV.destroy(); } catch (e) {}
  }

  var C = {
    v: 1,
    namesOn: 0,
    logosOn: 0,
    ready: 0,
    list: [],
    logoEls: [],
    logos: {},
    logoChunks: {},
    L: {},
    P: [],
    W: {},
    AL: [],
    AM: [],
    ID: {},
    M: {},
    B: {},
    alts: [],
    RE: null,
    WR: null,
    TR: /^[ \t\r\n\u00A0]+|[ \t\r\n\u00A0]+$/g,
    X: /(^|\s)(radmir-chat|chat-|messages-|message-container|message__|report-chat|rh-|hws-)/,
    timer: 0,
    logoScanQueued: 0,
    patching: 0,
    dirtyNodes: [],
    dirtyFull: 0,
    flushQueued: 0
  };
  window.__wsOldCars = C;

  try {
    var ls = window.localStorage && window.localStorage.getItem('wsOldCars.L');
    if (ls) {
      var lo = JSON.parse(ls);
      for (var lk in lo) {
        if (lo.hasOwnProperty(lk) && typeof lo[lk] === 'string') {
          C.L[lk] = lo[lk];
        }
      }
    }
  } catch (e) {}

  var WC = '0-9A-Za-z_\\u00C0-\\u024F\\u0400-\\u04FF';
  C.WR = new RegExp('[' + WC + ']');

  function esc(x) {
    return x.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');
  }

  function rebuildTables(cfg) {
    C.P = cfg.P || [];
    C.W = cfg.W || {};
    C.AL = cfg.AL || [];
    C.AM = cfg.AM || [];
    C.ID = cfg.ID || {};
    C.M = {};
    C.B = {};
    C.alts = [];
    var i;
    for (i = 0; i < C.P.length; i++) {
      C.M[C.P[i][0]] = C.P[i][1];
      C.alts.push(esc(C.P[i][0]));
    }
    for (i = 0; i < C.AL.length; i++) {
      if (!C.M.hasOwnProperty(C.AL[i][0])) {
        C.B['#' + C.AL[i][0]] = C.AL[i][1];
      }
      C.alts.push(esc(C.AL[i][0]));
    }
    C.RE = C.alts.length
      ? new RegExp('(^|[^' + WC + '])(' + C.alts.join('|') + ')(?![' + WC + '])', 'g')
      : null;
  }

  function save() {
    try {
      if (window.localStorage) {
        window.localStorage.setItem('wsOldCars.L', JSON.stringify(C.L));
      }
    } catch (e) {}
  }

  function learn(k, v, noSave) {
    if (C.L[k] === v) return false;
    C.L[k] = v;
    if (!noSave) save();
    return true;
  }

  function conv1(s) {
    var t = s.replace(C.TR, '');
    if (t && C.W.hasOwnProperty('#' + t)) {
      var a = s.indexOf(t);
      return s.slice(0, a) + C.W['#' + t] + s.slice(a + t.length);
    }
    if (!C.RE) return s;
    C.RE.lastIndex = 0;
    if (!C.RE.test(s)) return s;
    return s.replace(C.RE, function(m, a, b, off, str) {
      if (C.M.hasOwnProperty(b)) return a + C.M[b];
      var e = off + m.length;
      var rest = str.slice(e);
      if (!/^ +[0-9A-Za-z\u0410-\u042F\u0401]/.test(rest)) return m;
      var pre = str.slice(0, off + a.length).replace(/ +$/, '');
      if (/[A-Za-z]$/.test(pre)) return m;
      return a + C.B['#' + b];
    });
  }

  function p2(s) {
    var hit = false;
    var q;
    for (q = 0; q < C.AM.length; q++) {
      if (s.indexOf(C.AM[q][0]) >= 0) {
        hit = true;
        break;
      }
    }
    if (!hit) return s;

    var o = '';
    var i = 0;
    var n = s.length;
    while (i < n) {
      var done = false;
      if (i === 0 || !C.WR.test(s.charAt(i - 1))) {
        for (q = 0; q < C.AM.length; q++) {
          var A = C.AM[q][0];
          var L = A.length;
          if (s.substr(i, L) !== A || s.charAt(i + L) !== ' ') continue;
          var j = i + L + 1;
          var k = j;
          var real = '';
          while (k < n && k - j <= 48 && '(<\n);,|{}[]'.indexOf(s.charAt(k)) < 0) k++;
          if (k < n && k - j <= 48 && s.charAt(k) === '(') {
            var d = k + 1;
            while (d < n && s.charCodeAt(d) >= 48 && s.charCodeAt(d) <= 57) d++;
            if (d > k + 1 && d - k - 1 <= 6 && s.charAt(d) === ')') {
              var rb = C.ID['#' + parseInt(s.slice(k + 1, d), 10)];
              if (rb && C.AM[q][1].indexOf(rb) >= 0) {
                real = rb;
                var md = s.slice(j, k).replace(C.TR, '');
                if (md) learn(A + ' ' + md, rb, 0);
              }
            }
          }
          if (!real) {
            var best = 0;
            var pre = A + ' ';
            for (var key in C.L) {
              if (!C.L.hasOwnProperty(key)) continue;
              if (
                key.length > best &&
                key.substr(0, pre.length) === pre &&
                s.substr(i, key.length) === key &&
                !C.WR.test(s.charAt(i + key.length))
              ) {
                best = key.length;
                real = C.L[key];
              }
            }
          }
          if (real) {
            o += real;
            i += L;
            done = true;
          }
          break;
        }
      }
      if (!done) {
        o += s.charAt(i);
        i++;
      }
    }
    return o;
  }

  function conv(s) {
    return p2(conv1(s));
  }

  function bad(e) {
    if (!e || e.nodeType !== 1) return false;
    var tn = e.tagName;
    if (tn === 'INPUT' || tn === 'TEXTAREA' || tn === 'SCRIPT' || tn === 'STYLE') return true;
    if (e.id === 'hws-root') return true;
    if (e.getAttribute &&
        (e.getAttribute('data-ws-page') !== null || e.getAttribute('data-ws-mod') !== null)) {
      return true;
    }
    var c = e.className;
    return typeof c === 'string' && c !== '' && C.X.test(c);
  }

  function out(n) {
    for (var e = n.parentNode; e && e.nodeType === 1; e = e.parentNode) {
      if (bad(e)) return true;
    }
    return false;
  }

  function inAllowedBody(n) {
    if (!n || !document.body) return false;
    var e = n.nodeType === 1 ? n : n.parentNode;
    while (e) {
      if (e === document.body) return true;
      if (e.nodeType !== 1 || bad(e)) return false;
      e = e.parentNode;
    }
    return false;
  }

  function setElAttr(el, name, val) {
    var fn = window.__wsOldCarsOrigSetAttr;
    if (fn) fn.call(el, name, val);
    else el.setAttribute(name, val);
  }

  function resolveLogoSrc(el, url) {
    if (!C.ready || C.patching || !C.logosOn || !el || !url || typeof url !== 'string') return '';
    if (url.indexOf('data:') === 0) return '';
    if (bad(el) || out(el)) return '';
    var key = extractSvgKey(url);
    return key ? C.logos[key] : '';
  }

  function fixText(n) {
    var s = n.nodeValue;
    if (!s || s.length < 2) return;
    var r = conv(s);
    if (r === s) return;
    if (n.__ocOrig === undefined) n.__ocOrig = s;
    n.__ocCur = r;
    n.nodeValue = r;
    if (!n.__ocTracked) {
      n.__ocTracked = 1;
      C.list.push(n);
    }
    if (C.list.length > 4000) C.prune();
  }

  function extractSvgKey(url) {
    if (!url || typeof url !== 'string') return '';
    if (url.indexOf('data:') === 0) return '';
    var clean = url.split('?')[0].split('#')[0];
    var slash = clean.lastIndexOf('/');
    var bslash = clean.lastIndexOf('\\');
    var idx = slash > bslash ? slash : bslash;
    var base = idx >= 0 ? clean.slice(idx + 1) : clean;
    try { base = decodeURIComponent(base); } catch (e) {}
    base = base.toLowerCase();
    if (!base || base.slice(-4) !== '.svg') return '';
    if (C.logos.hasOwnProperty(base)) return base;
    var stripped = base.replace(/-[0-9a-f]{6,12}\.svg$/, '.svg');
    if (stripped !== base && C.logos.hasOwnProperty(stripped)) return stripped;
    return '';
  }

  function trackLogoEl(el) {
    for (var i = 0; i < C.logoEls.length; i++) {
      if (C.logoEls[i] === el) return;
    }
    C.logoEls.push(el);
    if (C.logoEls.length > 2000) {
      var kept = [];
      for (var j = 0; j < C.logoEls.length; j++) {
        if (C.logoEls[j].parentNode) kept.push(C.logoEls[j]);
      }
      C.logoEls = kept.slice(-1200);
    }
  }

  function fixLogoEl(el) {
    if (!C.logosOn || !el || el.nodeType !== 1) return;
    if (el.tagName === 'IMG') {
      var curSrc = el.getAttribute('src') || '';
      var key = extractSvgKey(curSrc);
      if (key) {
        if (el.getAttribute('data-oc-orig-src') === null) {
          setElAttr(el, 'data-oc-orig-src', curSrc);
        }
        setElAttr(el, 'src', C.logos[key]);
        trackLogoEl(el);
        return;
      }
      var origSrc = el.getAttribute('data-oc-orig-src');
      if (origSrc && curSrc.indexOf('data:image/svg+xml;base64,') !== 0) {
        var key2 = extractSvgKey(origSrc);
        if (key2 && curSrc === origSrc) {
          setElAttr(el, 'src', C.logos[key2]);
          trackLogoEl(el);
        } else {
          var key3 = extractSvgKey(curSrc);
          if (!key3) el.removeAttribute('data-oc-orig-src');
        }
      }
    }

    var bg = el.style && el.style.backgroundImage ? el.style.backgroundImage : '';
    if (bg && bg.indexOf('url(') >= 0 && bg.indexOf('data:image/svg+xml') < 0) {
      var m = bg.match(/url\(\s*["']?([^"')]+)["']?\s*\)/i);
      if (m && m[1]) {
        var bkey = extractSvgKey(m[1]);
        if (bkey) {
          if (el.getAttribute('data-oc-orig-bg') === null) {
            setElAttr(el, 'data-oc-orig-bg', bg);
          }
          el.style.backgroundImage = 'url("' + C.logos[bkey] + '")';
          trackLogoEl(el);
        }
      }
    }
  }

  function walk(e, doText, doLogos) {
    if (!e || e.nodeType !== 1 || bad(e)) return;
    if (doLogos) fixLogoEl(e);
    for (var c = e.firstChild; c; c = c.nextSibling) {
      if (c.nodeType === 3) {
        if (doText) fixText(c);
      } else if (c.nodeType === 1 && !bad(c)) {
        walk(c, doText, doLogos);
      }
    }
  }

  C.conv = conv;
  C.extractSvgKey = extractSvgKey;

  C.prune = function() {
    var k = [];
    for (var i = 0; i < C.list.length; i++) {
      var x = C.list[i];
      if (x && x.parentNode && x.nodeValue === x.__ocCur) {
        k.push(x);
      } else if (x) {
        try {
          delete x.__ocOrig;
          delete x.__ocCur;
          delete x.__ocTracked;
        } catch (e) {}
      }
    }
    C.list = k;
  };

  C.restoreNames = function() {
    C.patching++;
    try {
      for (var i = 0; i < C.list.length; i++) {
        var x = C.list[i];
        if (!x) continue;
        if (x.__ocOrig !== undefined && x.nodeValue === x.__ocCur) {
          x.nodeValue = x.__ocOrig;
        }
        try {
          delete x.__ocOrig;
          delete x.__ocCur;
          delete x.__ocTracked;
        } catch (e) {}
      }
      C.list = [];
    } finally {
      C.patching--;
    }
  };

  C.restoreLogos = function() {
    C.patching++;
    try {
      for (var i = 0; i < C.logoEls.length; i++) {
        var el = C.logoEls[i];
        if (!el) continue;
        var origSrc = el.getAttribute && el.getAttribute('data-oc-orig-src');
        if (origSrc !== null && origSrc !== undefined) {
          setElAttr(el, 'src', origSrc);
          el.removeAttribute('data-oc-orig-src');
        }
        var origBg = el.getAttribute && el.getAttribute('data-oc-orig-bg');
        if (origBg !== null && origBg !== undefined) {
          if (el.style) el.style.backgroundImage = origBg;
          el.removeAttribute('data-oc-orig-bg');
        }
      }
      C.logoEls = [];
    } finally {
      C.patching--;
    }
  };

  C.scan = function() {
    if (!C.ready || (!C.namesOn && !C.logosOn) || !document.body) return;
    C.patching++;
    try {
      walk(document.body, C.namesOn, C.logosOn);
    } finally {
      C.patching--;
    }
  };

  C.scanLogos = function() {
    if (!C.ready || !C.logosOn || !document.body) return;
    C.patching++;
    try {
      walk(document.body, false, true);
    } finally {
      C.patching--;
    }
  };

  C.initData = function(cfg) {
    if (!cfg) return;
    C.patching++;
    try {
      rebuildTables(cfg);
      if (cfg.L0) {
        for (var k in cfg.L0) {
          if (cfg.L0.hasOwnProperty(k)) C.L[k] = cfg.L0[k];
        }
      }
      C.ready = 1;
      C.namesOn = cfg.namesOn ? 1 : 0;
      C.logosOn = cfg.logosOn ? 1 : 0;
      if (!C.namesOn) C.restoreNames();
      if (!C.logosOn) C.restoreLogos();
      C.scan();
    } finally {
      C.patching--;
    }
  };

  C.addL = function(o) {
    if (!o) return;
    var ch = false;
    for (var k in o) {
      if (o.hasOwnProperty(k) && learn(k, o[k], 1)) ch = true;
    }
    if (ch) {
      save();
      try { C.scan(); } catch (e) {}
    }
  };

  C.logoChunk = function(name, idx, total, b64) {
    if (!name || typeof total !== 'number' || total <= 0) return;
    var key = String(name).toLowerCase();
    if (total === 1 && idx === 0) {
      C.logos[key] = 'data:image/svg+xml;base64,' + (b64 || '');
      delete C.logoChunks[key];
    } else {
      var arr = C.logoChunks[key];
      if (!arr || arr.length !== total) {
        arr = [];
        for (var i = 0; i < total; i++) arr.push(null);
        C.logoChunks[key] = arr;
      }
      arr[idx] = b64 || '';
      var done = true;
      for (var j = 0; j < total; j++) {
        if (arr[j] === null) { done = false; break; }
      }
      if (!done) return;
      C.logos[key] = 'data:image/svg+xml;base64,' + arr.join('');
      delete C.logoChunks[key];
    }
    if (C.logosOn && !C.logoScanQueued) {
      C.logoScanQueued = 1;
      setTimeout(function() {
        C.logoScanQueued = 0;
        try { C.scanLogos(); } catch (e) {}
      }, 60);
    }
  };

  function flush() {
    C.flushQueued = 0;
    if (window.__wsOldCars !== C || !C.ready || (!C.namesOn && !C.logosOn)) {
      C.dirtyNodes = [];
      C.dirtyFull = 0;
      return;
    }
    var full = C.dirtyFull;
    var nodes = C.dirtyNodes;
    C.dirtyFull = 0;
    C.dirtyNodes = [];
    C.patching++;
    try {
      if (full) {
        if (document.body) walk(document.body, C.namesOn, C.logosOn);
      } else {
        for (var i = 0; i < nodes.length; i++) {
          var n = nodes[i];
          if (!n) continue;
          if (n.nodeType === 3) {
            if (C.namesOn && inAllowedBody(n)) fixText(n);
          } else if (n.nodeType === 1) {
            if (inAllowedBody(n)) walk(n, C.namesOn, C.logosOn);
          }
        }
      }
    } catch (e) {}
    C.patching--;
  }

  function scheduleFlush() {
    if (C.flushQueued) return;
    C.flushQueued = 1;
    if (typeof Promise === 'function') {
      Promise.resolve().then(flush);
    } else if (typeof requestAnimationFrame === 'function') {
      requestAnimationFrame(flush);
    } else {
      setTimeout(flush, 0);
    }
  }

  function queueNode(n) {
    if (!n || C.dirtyFull) return;
    if (C.dirtyNodes.length >= 256) {
      C.dirtyFull = 1;
      C.dirtyNodes = [];
    } else {
      C.dirtyNodes.push(n);
    }
    scheduleFlush();
  }

  C._hookActive = function() {
    return C.ready && !C.patching;
  };
  C._resolveLogoSrc = resolveLogoSrc;
  C._trackLogo = trackLogoEl;
  C._queue = queueNode;

  C.setNames = function(on) {
    on = on ? 1 : 0;
    if (on === C.namesOn) return;
    C.namesOn = on;
    C.patching++;
    try {
      if (on) C.scan();
      else C.restoreNames();
    } catch (e) {}
    C.patching--;
  };

  C.setLogos = function(on) {
    on = on ? 1 : 0;
    if (on === C.logosOn) return;
    C.logosOn = on;
    C.patching++;
    try {
      if (on) C.scanLogos();
      else C.restoreLogos();
    } catch (e) {}
    C.patching--;
  };

  C.destroy = function() {
    C.ready = 0;
    C.dirtyNodes = [];
    C.dirtyFull = 0;
    C.flushQueued = 0;
    if (C.timer) {
      clearInterval(C.timer);
      C.timer = 0;
    }
    C.namesOn = 0;
    C.logosOn = 0;
    C.patching++;
    try {
      try { C.restoreNames(); } catch (e) {}
      try { C.restoreLogos(); } catch (e) {}
    } finally {
      C.patching--;
    }
    if (window.__wsOldCars === C) {
      try { delete window.__wsOldCars; } catch (e) { window.__wsOldCars = undefined; }
    }
  };

  function installHooks() {
    if (window.__wsOldCarsHooksInstalled) return;
    window.__wsOldCarsHooksInstalled = 1;

    try {
      if (typeof Element !== 'undefined' && Element.prototype && Element.prototype.setAttribute) {
        var origSet = Element.prototype.setAttribute;
        window.__wsOldCarsOrigSetAttr = origSet;
        Element.prototype.setAttribute = function(name, value) {
          var oc = window.__wsOldCars;
          if (oc && oc._hookActive() && typeof name === 'string') {
            var lname = name.toLowerCase();
            if (lname === 'src' && this && this.tagName && String(this.tagName).toUpperCase() === 'IMG') {
              var raw = String(value);
              var rep = oc._resolveLogoSrc(this, raw);
              if (rep) {
                origSet.call(this, 'data-oc-orig-src', raw);
                oc._trackLogo(this);
                return origSet.call(this, name, rep);
              } else if (this.hasAttribute && this.hasAttribute('data-oc-orig-src')) {
                this.removeAttribute('data-oc-orig-src');
              }
            } else if (lname === 'style' && oc.logosOn && typeof value === 'string' && value.toLowerCase().indexOf('.svg') >= 0) {
              oc._queue(this);
            }
          }
          return origSet.call(this, name, value);
        };
      }
    } catch (e) {}

    try {
      if (typeof HTMLImageElement !== 'undefined' && HTMLImageElement.prototype && Object.getOwnPropertyDescriptor) {
        var imgDesc = Object.getOwnPropertyDescriptor(HTMLImageElement.prototype, 'src');
        if (imgDesc && imgDesc.configurable && imgDesc.set && imgDesc.get) {
          Object.defineProperty(HTMLImageElement.prototype, 'src', {
            configurable: true,
            enumerable: imgDesc.enumerable,
            get: function() { return imgDesc.get.call(this); },
            set: function(value) {
              var oc = window.__wsOldCars;
              if (oc && oc._hookActive() && typeof value === 'string') {
                var rep = oc._resolveLogoSrc(this, value);
                if (rep) {
                  var setFn = window.__wsOldCarsOrigSetAttr;
                  if (setFn) setFn.call(this, 'data-oc-orig-src', value);
                  else this.setAttribute('data-oc-orig-src', value);
                  oc._trackLogo(this);
                  return imgDesc.set.call(this, rep);
                } else if (this.hasAttribute && this.hasAttribute('data-oc-orig-src')) {
                  this.removeAttribute('data-oc-orig-src');
                }
              }
              return imgDesc.set.call(this, value);
            }
          });
        }
      }
    } catch (e) {}

    function wrapInsert(method) {
      try {
        if (typeof Node === 'undefined' || !Node.prototype) return;
        var orig = Node.prototype[method];
        if (typeof orig !== 'function') return;
        Node.prototype[method] = function() {
          var res = orig.apply(this, arguments);
          var child = arguments[0];
          var oc = window.__wsOldCars;
          if (oc && oc._hookActive() && (oc.namesOn || oc.logosOn) && child) {
            if (child.nodeType === 11) oc._queue(this);
            else if (child.nodeType === 1 || child.nodeType === 3) oc._queue(child);
          }
          return res;
        };
      } catch (e) {}
    }

    wrapInsert('appendChild');
    wrapInsert('insertBefore');
    wrapInsert('replaceChild');

    function wrapTextProp(proto, prop) {
      try {
        if (!proto || !Object.getOwnPropertyDescriptor) return;
        var d = Object.getOwnPropertyDescriptor(proto, prop);
        if (!d || !d.configurable || !d.set || !d.get) return;
        Object.defineProperty(proto, prop, {
          configurable: true,
          enumerable: d.enumerable,
          get: function() { return d.get.call(this); },
          set: function(v) {
            var r = d.set.call(this, v);
            var oc = window.__wsOldCars;
            if (oc && oc._hookActive() && oc.namesOn) {
              oc._queue(this);
            }
            return r;
          }
        });
      } catch (e) {}
    }

    if (typeof CharacterData !== 'undefined') wrapTextProp(CharacterData.prototype, 'data');
    if (typeof Node !== 'undefined') {
      wrapTextProp(Node.prototype, 'nodeValue');
      wrapTextProp(Node.prototype, 'textContent');
    }
  }

  installHooks();
  C.timer = setInterval(function() {
    try { C.scan(); } catch (e) {}
  }, 2000);
})();
