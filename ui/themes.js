(function () {
  var MOD_ID = 'sokolovds.speedometers';
  var FONT = 'Hassle Open Sans, sans-serif';

  function clampVal(v, lo, hi) {
    return v < lo ? lo : (v > hi ? hi : v);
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

  function el(NS, tag, attrs, parent) {
    var n = document.createElementNS(NS, tag);
    n.setAttribute('data-ws-mod', MOD_ID);
    if (attrs) {
      for (var k in attrs) {
        if (Object.prototype.hasOwnProperty.call(attrs, k)) {
          n.setAttribute(k, String(attrs[k]));
        }
      }
    }
    if (parent) parent.appendChild(n);
    return n;
  }

  function svgText(NS, x, y, txt, attrs, parent) {
    var obj = { x: x, y: y, 'font-family': FONT };
    if (attrs) {
      for (var k in attrs) {
        if (Object.prototype.hasOwnProperty.call(attrs, k)) {
          obj[k] = attrs[k];
        }
      }
    }
    var node = el(NS, 'text', obj, parent);
    node.textContent = txt;
    return node;
  }

  function polar(cx, cy, r, deg) {
    var rad = deg * Math.PI / 180;
    return [cx + r * Math.cos(rad), cy + r * Math.sin(rad)];
  }

  function arcPath(cx, cy, r, a0, a1) {
    var p0 = polar(cx, cy, r, a0);
    var p1 = polar(cx, cy, r, a1);
    var sweep = a1 >= a0 ? 1 : 0;
    var large = Math.abs(a1 - a0) > 180 ? 1 : 0;
    return 'M ' + p0[0].toFixed(2) + ' ' + p0[1].toFixed(2) +
           ' A ' + r.toFixed(2) + ' ' + r.toFixed(2) + ' 0 ' + large + ' ' + sweep + ' ' +
           p1[0].toFixed(2) + ' ' + p1[1].toFixed(2);
  }

  function drawRadarFrame(NS, parent, accL, accR, clr, op) {
    el(NS, 'path', {
      d: 'M 453 66 L 747 66 L 747 248 L 453 248 Z',
      fill: 'none', stroke: clr, 'stroke-opacity': op, 'stroke-width': 1.2
    }, parent);
    el(NS, 'path', { d: 'M 453 84 L 453 66 L 474 66', stroke: accL, 'stroke-opacity': 0.85, 'stroke-width': 2 }, parent);
    el(NS, 'path', { d: 'M 453 230 L 453 248 L 474 248', stroke: accL, 'stroke-opacity': 0.45, 'stroke-width': 1.6 }, parent);
    el(NS, 'path', { d: 'M 726 66 L 747 66 L 747 84', stroke: accR, 'stroke-opacity': 0.85, 'stroke-width': 2 }, parent);
    el(NS, 'path', { d: 'M 726 248 L 747 248 L 747 230', stroke: accR, 'stroke-opacity': 0.45, 'stroke-width': 1.6 }, parent);
  }

  function buildTurnPair(NS, parent, xL, xR, y, compact) {
    var ptsL = compact ? '0,5.5 9,0 9,3.5 17,3.5 17,7.5 9,7.5 9,11' : '0,7 11,0 11,4.5 20,4.5 20,9.5 11,9.5 11,14';
    var ptsR = compact ? '17,5.5 8,0 8,3.5 0,3.5 0,7.5 8,7.5 8,11' : '20,7 9,0 9,4.5 0,4.5 0,9.5 9,9.5 9,14';
    var gL = el(NS, 'g', { transform: 'translate(' + xL + ',' + y + ')', opacity: 0.25 }, parent);
    var pL = el(NS, 'polygon', { points: ptsL, fill: '#334155' }, gL);
    var gR = el(NS, 'g', { transform: 'translate(' + xR + ',' + y + ')', opacity: 0.25 }, parent);
    var pR = el(NS, 'polygon', { points: ptsR, fill: '#334155' }, gR);
    return { gL: gL, pL: pL, gR: gR, pR: pR };
  }

  function updateTurnPair(tp, t) {
    var lOn = t.turnLActive;
    var rOn = t.turnRActive;
    tp.pL.setAttribute('fill', lOn ? '#22C55E' : '#334155');
    tp.gL.setAttribute('opacity', lOn ? '1' : '0.25');
    tp.pR.setAttribute('fill', rOn ? '#22C55E' : '#334155');
    tp.gR.setAttribute('opacity', rOn ? '1' : '0.25');
  }

  function buildIcons(NS, parent, x, y, darkBg) {
    var gL = el(NS, 'g', { transform: 'translate(' + x + ',' + y + ')', opacity: 0.2 }, parent);
    el(NS, 'path', { d: 'M 10 2 A 6.5 6.5 0 0 1 10 15 Z', fill: '#22C55E' }, gL);
    el(NS, 'line', { x1: 1, y1: 5, x2: 7, y2: 6.5, stroke: '#22C55E', 'stroke-width': 1.5 }, gL);
    el(NS, 'line', { x1: 1, y1: 8.5, x2: 7, y2: 8.5, stroke: '#22C55E', 'stroke-width': 1.5 }, gL);
    el(NS, 'line', { x1: 1, y1: 12, x2: 7, y2: 10.5, stroke: '#22C55E', 'stroke-width': 1.5 }, gL);

    var gB = el(NS, 'g', { transform: 'translate(' + (x + 26) + ',' + (y - 1) + ')' }, parent);
    var bH = el(NS, 'circle', { cx: 8, cy: 3.5, r: 2.7, fill: '#EF4444' }, gB);
    var bB = el(NS, 'path', { d: 'M 2.5 16 L 4.8 8 L 11.2 8 L 13.5 16 Z', fill: '#EF4444' }, gB);
    el(NS, 'line', { x1: 3, y1: 7.5, x2: 13, y2: 15.5, stroke: darkBg, 'stroke-width': 2 }, gB);

    var gE = el(NS, 'g', { transform: 'translate(' + (x + 52) + ',' + (y + 1) + ')' }, parent);
    var eS = el(NS, 'path', {
      d: 'M 6 1.5 L 13 1.5 M 9.5 1.5 L 9.5 4 M 3.5 4 L 15.5 4 L 17.5 7 L 17.5 12 L 13 12 L 11 14 L 5.5 14 L 3.5 11 Z M 1 6 L 1 11 M 1 8.5 L 3.5 8.5 M 17.5 9.5 L 20 9.5 M 20 7 L 20 12',
      fill: 'none', stroke: '#EF4444', 'stroke-width': 1.45, 'stroke-linejoin': 'round', 'stroke-linecap': 'round'
    }, gE);

    var gK = el(NS, 'g', { transform: 'translate(' + (x + 82) + ',' + y + ')' }, parent);
    var kS = el(NS, 'path', { d: 'M 3.5 6.5 L 3.5 4 A 3 3 0 0 1 9.5 4 L 9.5 6.5', fill: 'none', stroke: '#22C55E', 'stroke-width': 1.5, 'stroke-linecap': 'round' }, gK);
    var kB = el(NS, 'rect', { x: 1.5, y: 6.5, width: 10, height: 8, rx: 1.5, fill: 'none', stroke: '#22C55E', 'stroke-width': 1.5 }, gK);

    var gC = el(NS, 'g', { transform: 'translate(' + (x + 106) + ',' + (y + 2) + ')', opacity: 0.2 }, parent);
    el(NS, 'rect', { x: 2, y: 3, width: 11, height: 7, rx: 1.2, stroke: '#F59E0B', 'stroke-width': 1.3 }, gC);
    el(NS, 'line', { x1: 5, y1: 1, x2: 10, y2: 1, stroke: '#F59E0B', 'stroke-width': 1.3 }, gC);
    el(NS, 'line', { x1: 7.5, y1: 1, x2: 7.5, y2: 3, stroke: '#F59E0B', 'stroke-width': 1.3 }, gC);

    return { gL: gL, gB: gB, bH: bH, bB: bB, eS: eS, kS: kS, kB: kB, gC: gC };
  }

  function updateIcons(ic, t) {
    ic.gL.setAttribute('opacity', t.lights ? '1' : '0.20');
    var bClr = t.belt ? '#22C55E' : '#EF4444';
    ic.bH.setAttribute('fill', bClr);
    ic.bB.setAttribute('fill', bClr);
    ic.gB.setAttribute('opacity', t.belt ? '1' : ((t.speed > 15 && !t.blinkOn) ? '0.35' : '1'));
    ic.eS.setAttribute('stroke', t.engineOn ? '#22C55E' : '#EF4444');
    var lClr = t.doorsLocked ? '#22C55E' : '#F59E0B';
    ic.kS.setAttribute('stroke', lClr);
    ic.kB.setAttribute('stroke', lClr);
    ic.gC.setAttribute('opacity', t.checkEngine ? '1' : '0.20');
  }

  function buildFuelGlyph(NS, parent, x, y, clr) {
    var g = el(NS, 'g', { transform: 'translate(' + x + ',' + y + ')' }, parent);
    el(NS, 'rect', { x: 0, y: 0, width: 7, height: 10, rx: 1, stroke: clr, 'stroke-width': 1.2, fill: 'none' }, g);
    el(NS, 'rect', { x: 1.7, y: 2, width: 3.6, height: 2.8, fill: clr }, g);
    el(NS, 'path', { d: 'M 7 3 L 9.5 4.8 L 9.5 8.5', stroke: clr, 'stroke-width': 1.1, fill: 'none' }, g);
  }

  function buildTempGlyph(NS, parent, x, y, clr) {
    var g = el(NS, 'g', { transform: 'translate(' + x + ',' + y + ')' }, parent);
    el(NS, 'path', { d: 'M 4 0 L 4 8.5 M 4 2.5 L 8 2.5 M 4 5.2 L 8 5.2', stroke: clr, 'stroke-width': 1.2, fill: 'none' }, g);
    el(NS, 'circle', { cx: 4, cy: 10, r: 2, fill: clr }, g);
  }

  function setLinePos(line, p0, p1) {
    line.setAttribute('x1', p0[0].toFixed(1));
    line.setAttribute('y1', p0[1].toFixed(1));
    line.setAttribute('x2', p1[0].toFixed(1));
    line.setAttribute('y2', p1[1].toFixed(1));
  }

  function mercSpeedToFrac(v) {
    var x = clampVal(v, 0, 330);
    if (x <= 120) return (x / 120) * 0.5;
    return 0.5 + ((x - 120) / 210) * 0.5;
  }

  function vagSpeedToFrac(v) {
    var x = clampVal(v, 0, 320);
    if (x <= 120) return (x / 120) * 0.5;
    return 0.5 + ((x - 120) / 200) * 0.5;
  }

  // =========================================================================
  // 1. STANDARD — Чистый нейтральный HUD-кокпит
  // =========================================================================
  var stdTheme = {
    mount: function (svg, NS) {
      clearNode(svg);

      var shell = el(NS, 'path', {
        d: 'M 86 24 Q 112 14 146 14 L 1054 14 Q 1088 14 1114 24 L 1166 86 Q 1184 114 1178 164 L 1152 282 Q 1140 314 1094 318 L 106 318 Q 60 314 48 282 L 22 164 Q 16 114 34 86 Z M 453 66 L 453 248 L 747 248 L 747 66 Z',
        fill: 'url(#stdBg)', 'fill-opacity': 0.85, 'fill-rule': 'evenodd',
        stroke: '#CBD5E1', 'stroke-opacity': 0.25, 'stroke-width': 1.5
      }, svg);
      var sheen = el(NS, 'path', {
        d: 'M 86 24 Q 112 14 146 14 L 1054 14 Q 1088 14 1114 24 L 1156 76 L 44 76 Z M 453 66 L 453 76 L 747 76 L 747 66 Z',
        fill: 'url(#stdSh)', 'fill-rule': 'evenodd', opacity: 1
      }, svg);

      var turns = buildTurnPair(NS, svg, 464, 716, 28, false);
      var timeTxt = svgText(NS, 572, 41, '00:00', { fill: '#F8FAFC', 'font-size': 14.5, 'font-weight': 800, 'text-anchor': 'end' }, svg);
      el(NS, 'line', { x1: 584, y1: 28, x2: 584, y2: 43, stroke: '#475569', 'stroke-width': 1.4 }, svg);
      var ambTxt = svgText(NS, 596, 41, '+16 C', { fill: '#94A3B8', 'font-size': 13.5, 'font-weight': 700, 'text-anchor': 'start' }, svg);
      drawRadarFrame(NS, svg, '#38BDF8', '#38BDF8', '#64748B', 0.34);

      var sCx = 250, sCy = 186, sR = 132, sA0 = 190, sA1 = 350;
      el(NS, 'path', { d: arcPath(sCx, sCy, sR, sA0, sA1), stroke: '#1E293B', 'stroke-width': 8, 'stroke-linecap': 'round' }, svg);
      var spdGlow = el(NS, 'path', { d: '', stroke: '#38BDF8', 'stroke-opacity': 0.25, 'stroke-width': 14, 'stroke-linecap': 'round' }, svg);
      var spdCore = el(NS, 'path', { d: '', stroke: '#7DD3FC', 'stroke-opacity': 0.95, 'stroke-width': 6, 'stroke-linecap': 'round' }, svg);
      var spdTicks = [], spdLbls = [], i;
      for (i = 0; i <= 26; i++) {
        var f = i / 26;
        var ang = sA0 + (sA1 - sA0) * f;
        var maj = (i % 2 === 0);
        var p1 = polar(sCx, sCy, sR + 7, ang), p2 = polar(sCx, sCy, sR + (maj ? 14 : 10), ang);
        var ln = el(NS, 'line', { x1: p1[0].toFixed(1), y1: p1[1].toFixed(1), x2: p2[0].toFixed(1), y2: p2[1].toFixed(1), stroke: '#64748B', 'stroke-width': maj ? 1.8 : 1 }, svg);
        spdTicks.push({ el: ln, f: f, maj: maj });
        if (maj && i % 4 === 0) {
          var lp = polar(sCx, sCy, sR + 25, ang);
          var lt = svgText(NS, lp[0].toFixed(1), (lp[1] + 4).toFixed(1), '' + Math.round(f * 260), { fill: '#94A3B8', 'font-size': 11, 'font-weight': 700, 'text-anchor': 'middle' }, svg);
          spdLbls.push({ el: lt, f: f });
        }
      }
      var spdVal = svgText(NS, 246, 174, '0', { fill: '#FFFFFF', 'font-size': 64, 'font-weight': 800, 'text-anchor': 'middle' }, svg);
      svgText(NS, 246, 196, 'km/h', { fill: '#94A3B8', 'font-size': 13, 'font-weight': 700, 'text-anchor': 'middle' }, svg);

      buildFuelGlyph(NS, svg, 114, 224, '#94A3B8');
      svgText(NS, 132, 234, 'FUEL', { fill: '#94A3B8', 'font-size': 10.5, 'font-weight': 700 }, svg);
      var fuelTxt = svgText(NS, 384, 234, '100%', { fill: '#E2E8F0', 'font-size': 11.5, 'font-weight': 800, 'text-anchor': 'end' }, svg);
      var fuelSegs = [];
      for (i = 0; i < 14; i++) {
        fuelSegs.push(el(NS, 'rect', { x: (114 + i * 19.5).toFixed(1), y: 242, width: 15.5, height: 7, rx: 1.8, fill: '#1E293B' }, svg));
      }

      var rCx = 950, rCy = 186, rR = 132, rA0 = 190, rA1 = 350;
      el(NS, 'path', { d: arcPath(rCx, rCy, rR, rA0, rA1), stroke: '#1E293B', 'stroke-width': 8, 'stroke-linecap': 'round' }, svg);
      el(NS, 'path', { d: arcPath(rCx, rCy, rR, rA0 + (rA1 - rA0) * (6.5 / 8), rA1), stroke: '#EF4444', 'stroke-opacity': 0.85, 'stroke-width': 8, 'stroke-linecap': 'round' }, svg);
      var rpmGlow = el(NS, 'path', { d: '', stroke: '#38BDF8', 'stroke-opacity': 0.25, 'stroke-width': 14, 'stroke-linecap': 'round' }, svg);
      var rpmCore = el(NS, 'path', { d: '', stroke: '#7DD3FC', 'stroke-opacity': 0.95, 'stroke-width': 6, 'stroke-linecap': 'round' }, svg);
      var rpmTicks = [], rpmLbls = [];
      for (i = 0; i <= 16; i++) {
        var rf = i / 16, rang = rA0 + (rA1 - rA0) * rf, rmaj = (i % 2 === 0), rRed = rf >= 6.5 / 8 - 0.001;
        var rp1 = polar(rCx, rCy, rR + 7, rang), rp2 = polar(rCx, rCy, rR + (rmaj ? 14 : 10), rang);
        var rln = el(NS, 'line', { x1: rp1[0].toFixed(1), y1: rp1[1].toFixed(1), x2: rp2[0].toFixed(1), y2: rp2[1].toFixed(1), stroke: rRed ? '#EF4444' : '#64748B', 'stroke-width': rmaj ? 1.8 : 1 }, svg);
        rpmTicks.push({ el: rln, f: rf, maj: rmaj, red: rRed });
        if (rmaj) {
          var rlp = polar(rCx, rCy, rR + 25, rang);
          var rlt = svgText(NS, rlp[0].toFixed(1), (rlp[1] + 4).toFixed(1), '' + (i / 2), { fill: rRed ? '#FCA5A5' : '#94A3B8', 'font-size': 12, 'font-weight': 700, 'text-anchor': 'middle' }, svg);
          rpmLbls.push({ el: rlt, f: rf, red: rRed });
        }
      }
      var gearTxt = svgText(NS, 950, 172, 'P', { fill: '#38BDF8', 'font-size': 56, 'font-weight': 800, 'text-anchor': 'middle' }, svg);
      var rpmSub = svgText(NS, 950, 195, '0.0 x1000 RPM', { fill: '#94A3B8', 'font-size': 12, 'font-weight': 700, 'text-anchor': 'middle' }, svg);

      buildTempGlyph(NS, svg, 816, 223, '#94A3B8');
      svgText(NS, 830, 234, 'TEMP', { fill: '#94A3B8', 'font-size': 10, 'font-weight': 700 }, svg);
      var tempTxt = svgText(NS, 936, 234, '90 C', { fill: '#E2E8F0', 'font-size': 11, 'font-weight': 800, 'text-anchor': 'end' }, svg);
      el(NS, 'rect', { x: 816, y: 242, width: 120, height: 6.5, rx: 2, fill: '#1E293B' }, svg);
      var tempBar = el(NS, 'rect', { x: 816, y: 242, width: 60, height: 6.5, rx: 2, fill: '#38BDF8' }, svg);

      svgText(NS, 964, 234, 'HP', { fill: '#94A3B8', 'font-size': 10, 'font-weight': 700 }, svg);
      var hpTxt = svgText(NS, 1084, 234, '100%', { fill: '#E2E8F0', 'font-size': 11, 'font-weight': 800, 'text-anchor': 'end' }, svg);
      el(NS, 'rect', { x: 964, y: 242, width: 120, height: 6.5, rx: 2, fill: '#1E293B' }, svg);
      var hpBar = el(NS, 'rect', { x: 964, y: 242, width: 120, height: 6.5, rx: 2, fill: '#22C55E' }, svg);

      var odoTxt = svgText(NS, 114, 294, '0 km', { fill: '#F8FAFC', 'font-size': 13.5, 'font-weight': 700 }, svg);
      var icons = buildIcons(NS, svg, 232, 280, '#060A11');
      var washTxt = svgText(NS, 992, 294, 'WASH 100%', { fill: '#CBD5E1', 'font-size': 12.5, 'font-weight': 700 }, svg);

      return {
        shell: shell, sheen: sheen, turns: turns, timeTxt: timeTxt, ambTxt: ambTxt,
        spdGlow: spdGlow, spdCore: spdCore, spdTicks: spdTicks, spdLbls: spdLbls, spdVal: spdVal,
        fuelTxt: fuelTxt, fuelSegs: fuelSegs,
        rpmGlow: rpmGlow, rpmCore: rpmCore, rpmTicks: rpmTicks, rpmLbls: rpmLbls,
        gearTxt: gearTxt, rpmSub: rpmSub, tempTxt: tempTxt, tempBar: tempBar,
        hpTxt: hpTxt, hpBar: hpBar, odoTxt: odoTxt, icons: icons, washTxt: washTxt
      };
    },
    update: function (r, t, vis) {
      r.shell.setAttribute('fill-opacity', vis.bgOp.toFixed(3));
      r.shell.setAttribute('stroke-opacity', (vis.isGlass ? 0.14 + vis.bgOp * 0.22 : vis.bgOp * 0.24).toFixed(3));
      r.sheen.setAttribute('opacity', (vis.isGlass && vis.bgOp > 0.05) ? (0.35 + vis.bgOp * 0.65).toFixed(3) : '0');

      updateTurnPair(r.turns, t);
      r.timeTxt.textContent = t.timeStr;
      r.ambTxt.textContent = t.ambTxt;

      var spdF = clampVal(t.speed / 260, 0, 1);
      var sCur = 190 + 160 * spdF;
      var sD = spdF > 0.005 ? arcPath(250, 186, 132, 190, sCur) : '';
      r.spdGlow.setAttribute('d', sD);
      r.spdCore.setAttribute('d', sD);
      var i;
      for (i = 0; i < r.spdTicks.length; i++) {
        var st = r.spdTicks[i], lit = spdF > 0.005 && st.f <= spdF + 0.004;
        st.el.setAttribute('stroke', lit ? '#E0F2FE' : '#64748B');
        st.el.setAttribute('stroke-opacity', lit ? '0.95' : '0.55');
      }
      for (i = 0; i < r.spdLbls.length; i++) {
        r.spdLbls[i].el.setAttribute('fill', (spdF > 0.005 && r.spdLbls[i].f <= spdF + 0.004) ? '#FFFFFF' : '#94A3B8');
      }
      r.spdVal.textContent = '' + Math.round(t.speed);

      var fLit = Math.round(clampVal(t.fuelPct, 0, 100) / 100 * 14);
      var fuelClr = t.isElectro ? '#22C55E' : '#38BDF8';
      for (i = 0; i < 14; i++) {
        var fon = i < fLit;
        r.fuelSegs[i].setAttribute('fill', fon ? (i < 2 ? '#EF4444' : fuelClr) : '#1E293B');
        r.fuelSegs[i].setAttribute('fill-opacity', fon ? '0.95' : '0.70');
      }
      r.fuelTxt.textContent = t.fuelTxt;
      r.fuelTxt.setAttribute('fill', t.fuelPct <= 15 ? '#EF4444' : '#E2E8F0');

      var rpmF = clampVal(t.rpm / t.maxRpm, 0, 1);
      var rCur = 190 + 160 * rpmF;
      var rD = rpmF > 0.005 ? arcPath(950, 186, 132, 190, rCur) : '';
      var rHot = rpmF >= 0.8125;
      r.rpmGlow.setAttribute('d', rD);
      r.rpmCore.setAttribute('d', rD);
      r.rpmGlow.setAttribute('stroke', rHot ? '#EF4444' : '#38BDF8');
      r.rpmCore.setAttribute('stroke', rHot ? '#FCA5A5' : '#7DD3FC');
      for (i = 0; i < r.rpmTicks.length; i++) {
        var rt = r.rpmTicks[i], rlit = rpmF > 0.005 && rt.f <= rpmF + 0.004;
        rt.el.setAttribute('stroke', rt.red ? '#EF4444' : (rlit ? '#E0F2FE' : '#64748B'));
        rt.el.setAttribute('stroke-opacity', (rlit || rt.red) ? '0.95' : '0.55');
      }
      for (i = 0; i < r.rpmLbls.length; i++) {
        var rl = r.rpmLbls[i];
        rl.el.setAttribute('fill', rl.red ? '#FCA5A5' : ((rpmF > 0.005 && rl.f <= rpmF + 0.004) ? '#FFFFFF' : '#94A3B8'));
      }
      r.gearTxt.textContent = t.gear;
      r.rpmSub.textContent = (t.rpm / 1000).toFixed(1) + ' x1000 RPM';

      r.tempTxt.textContent = t.engTemp + ' C';
      r.tempBar.setAttribute('width', '' + Math.round(120 * clampVal((t.engTemp - 50) / 80, 0, 1)));
      r.tempBar.setAttribute('fill', t.engTemp >= 115 ? '#EF4444' : '#38BDF8');

      r.hpTxt.textContent = t.dmgLabel;
      r.hpTxt.setAttribute('fill', t.hpPct <= 35 ? '#EF4444' : '#E2E8F0');
      r.hpBar.setAttribute('width', '' + Math.round(120 * clampVal(t.hpPct / 100, 0, 1)));
      r.hpBar.setAttribute('fill', t.hpPct <= 35 ? '#EF4444' : (t.hpPct <= 65 ? '#F59E0B' : '#22C55E'));

      r.odoTxt.textContent = t.mileage + ' km';
      updateIcons(r.icons, t);
      r.washTxt.textContent = 'WASH ' + t.cleanPct + '%';
    }
  };

  // =========================================================================
  // 2. MERCEDES-AMG W222 S63 — 1-в-1 по фото
  // =========================================================================
  var mercTheme = {
    mount: function (svg, NS) {
      clearNode(svg);

      var shell = el(NS, 'path', {
        d: 'M 72 16 L 1128 16 Q 1166 16 1166 54 L 1166 286 Q 1166 324 1128 324 L 72 324 Q 34 324 34 286 L 34 54 Q 34 16 72 16 Z M 453 66 L 453 248 L 747 248 L 747 66 Z',
        fill: 'url(#mbBg)', 'fill-opacity': 0.92, 'fill-rule': 'evenodd',
        stroke: 'url(#mbCh)', 'stroke-width': 3.2
      }, svg);
      var rim = el(NS, 'rect', { x: 42, y: 23, width: 1116, height: 294, rx: 32, fill: 'none', stroke: '#94A3B8', 'stroke-opacity': 0.32, 'stroke-width': 1.2 }, svg);
      var sheen = el(NS, 'path', {
        d: 'M 72 16 L 1128 16 Q 1166 16 1166 54 L 1166 86 L 34 86 L 34 54 Q 34 16 72 16 Z M 453 66 L 453 86 L 747 86 L 747 66 Z',
        fill: 'url(#mbSh)', 'fill-rule': 'evenodd', opacity: 0
      }, svg);

      el(NS, 'line', { x1: 392, y1: 44, x2: 808, y2: 44, stroke: '#64748B', 'stroke-opacity': 0.65, 'stroke-width': 1 }, svg);
      el(NS, 'line', { x1: 392, y1: 258, x2: 808, y2: 258, stroke: '#64748B', 'stroke-opacity': 0.65, 'stroke-width': 1 }, svg);

      var turns = buildTurnPair(NS, svg, 466, 717, 28, true);
      var ambTxt = svgText(NS, 600, 38, '+16 C', { fill: '#E2E8F0', 'font-size': 12.5, 'font-weight': 700, 'text-anchor': 'middle' }, svg);

      var topSpd = svgText(NS, 466, 61, '0', { fill: '#FFFFFF', 'font-size': 19, 'font-weight': 800, 'text-anchor': 'start' }, svg);
      svgText(NS, 512, 61, 'km/h', { fill: '#CBD5E1', 'font-size': 12, 'font-weight': 700, 'text-anchor': 'start' }, svg);
      var topGear = svgText(NS, 736, 61, 'P', { fill: '#FFFFFF', 'font-size': 19, 'font-weight': 800, 'text-anchor': 'end' }, svg);
      drawRadarFrame(NS, svg, '#E2E8F0', '#E2E8F0', '#64748B', 0.45);

      function makeNeedle(cx, cy) {
        var g = el(NS, 'g', {}, svg);
        var gl = el(NS, 'line', { stroke: '#EF4444', 'stroke-opacity': 0.34, 'stroke-width': 7.5, 'stroke-linecap': 'round' }, g);
        var sl = el(NS, 'line', { stroke: '#E2E8F0', 'stroke-width': 3.6, 'stroke-linecap': 'round' }, g);
        var rd = el(NS, 'line', { stroke: '#EF4444', 'stroke-width': 2.0, 'stroke-linecap': 'round' }, g);
        el(NS, 'circle', { cx: cx, cy: cy, r: 12, fill: '#111318', stroke: 'url(#mbCh)', 'stroke-width': 2.2 }, g);
        el(NS, 'circle', { cx: cx, cy: cy, r: 4.5, fill: '#EF4444' }, g);
        return { gl: gl, sl: sl, rd: rd, cx: cx, cy: cy };
      }
      function moveNeedle(n, ang) {
        var tip = polar(n.cx, n.cy, 108, ang), tail = polar(n.cx, n.cy, 20, ang + 180);
        setLinePos(n.gl, tail, tip);
        setLinePos(n.sl, tail, tip);
        setLinePos(n.rd, tail, tip);
      }

      function makeCapsule(cx, cy, isFuel) {
        el(NS, 'path', {
          d: 'M ' + (cx - 56) + ' ' + (cy + 14) + ' L ' + (cx - 44) + ' ' + (cy - 10) +
             ' L ' + (cx + 44) + ' ' + (cy - 10) + ' L ' + (cx + 56) + ' ' + (cy + 14) + ' Z',
          fill: 'url(#mbCp)', stroke: 'url(#mbCh)', 'stroke-width': 2
        }, svg);
        if (isFuel) buildFuelGlyph(NS, svg, cx - 34, cy - 3, '#E2E8F0');
        else buildTempGlyph(NS, svg, cx - 33, cy - 4, '#E2E8F0');
        var valT = svgText(NS, cx + 8, cy + 7, isFuel ? '100%' : '90 C', { fill: '#FFFFFF', 'font-size': 13.5, 'font-weight': 800, 'text-anchor': 'middle' }, svg);
        el(NS, 'rect', { x: cx - 34, y: cy + 10, width: 68, height: 2.5, rx: 1, fill: '#334155' }, svg);
        var bar = el(NS, 'rect', { x: cx - 34, y: cy + 10, width: 68, height: 2.5, rx: 1, fill: '#F8FAFC' }, svg);
        return { valT: valT, bar: bar };
      }

      // Левый колодец 0-330
      var sCx = 258, sCy = 168, sR = 128, sA0 = 126, sA1 = 414;
      el(NS, 'circle', { cx: sCx, cy: sCy, r: sR + 6, fill: 'none', stroke: '#DC2626', 'stroke-opacity': 0.45, 'stroke-width': 2.5 }, svg);
      el(NS, 'circle', { cx: sCx, cy: sCy, r: sR, fill: 'url(#mbDl)', stroke: 'url(#mbCh)', 'stroke-width': 6.5 }, svg);
      el(NS, 'circle', { cx: sCx, cy: sCy, r: sR - 8, fill: 'none', stroke: '#94A3B8', 'stroke-opacity': 0.38, 'stroke-width': 1 }, svg);
      el(NS, 'circle', { cx: sCx, cy: sCy, r: sR - 50, fill: 'none', stroke: '#475569', 'stroke-opacity': 0.45, 'stroke-width': 1 }, svg);

      var marks = [0,10,20,30,40,50,60,70,80,90,100,110,120,135,150,165,180,195,210,225,240,255,270,285,300,315,330];
      var majors = { 0:1,20:1,40:1,60:1,80:1,100:1,120:1,150:1,180:1,210:1,240:1,270:1,300:1,330:1 };
      var k;
      for (k = 0; k < marks.length; k++) {
        var val = marks[k], ang = sA0 + (sA1 - sA0) * mercSpeedToFrac(val), maj = !!majors[val];
        var p1 = polar(sCx, sCy, sR - 8, ang), p2 = polar(sCx, sCy, sR - (maj ? 20 : 14), ang);
        el(NS, 'line', { x1: p1[0].toFixed(1), y1: p1[1].toFixed(1), x2: p2[0].toFixed(1), y2: p2[1].toFixed(1), stroke: '#FFFFFF', 'stroke-width': maj ? 2.2 : 1.1, 'stroke-opacity': maj ? 0.95 : 0.65 }, svg);
        if (maj) {
          var lp = polar(sCx, sCy, sR - 34, ang);
          svgText(NS, lp[0].toFixed(1), (lp[1] + 4.5).toFixed(1), '' + val, { fill: '#FFFFFF', 'font-size': 12.5, 'font-weight': 800, 'text-anchor': 'middle' }, svg);
        }
      }
      var gAmg = el(NS, 'g', { transform: 'translate(' + (sCx - 42) + ',' + (sCy - 42) + ')' }, svg);
      for (k = 0; k < 5; k++) {
        el(NS, 'polygon', { points: (k * 5.2) + ',9 ' + (3.5 + k * 5.2) + ',0 ' + (6 + k * 5.2) + ',0 ' + (2.5 + k * 5.2) + ',9', fill: '#FFFFFF' }, gAmg);
      }
      svgText(NS, 31, 9, 'AMG', { fill: '#FFFFFF', 'font-size': 13.5, 'font-weight': 900, 'letter-spacing': '1.6px' }, gAmg);
      svgText(NS, sCx - 38, sCy + 54, 'km/h', { fill: '#CBD5E1', 'font-size': 9.5, 'font-weight': 700, 'text-anchor': 'middle' }, svg);

      var spdNeedle = makeNeedle(sCx, sCy);
      var fuelCap = makeCapsule(sCx, sCy + 114, true);

      // Правый колодец 0-8
      var rCx = 942, rCy = 168, rR = 128, rA0 = 126, rA1 = 414;
      el(NS, 'circle', { cx: rCx, cy: rCy, r: rR + 6, fill: 'none', stroke: '#DC2626', 'stroke-opacity': 0.45, 'stroke-width': 2.5 }, svg);
      el(NS, 'circle', { cx: rCx, cy: rCy, r: rR, fill: 'url(#mbDl)', stroke: 'url(#mbCh)', 'stroke-width': 6.5 }, svg);
      el(NS, 'circle', { cx: rCx, cy: rCy, r: rR - 8, fill: 'none', stroke: '#94A3B8', 'stroke-opacity': 0.38, 'stroke-width': 1 }, svg);
      el(NS, 'circle', { cx: rCx, cy: rCy, r: rR - 50, fill: 'none', stroke: '#475569', 'stroke-opacity': 0.45, 'stroke-width': 1 }, svg);
      el(NS, 'path', { d: arcPath(rCx, rCy, rR - 14, rA0 + (rA1 - rA0) * (6.3 / 8), rA1), stroke: '#DC2626', 'stroke-width': 9, 'stroke-opacity': 0.92 }, svg);
      for (k = 0; k <= 32; k++) {
        var rf = k / 32, rang = rA0 + (rA1 - rA0) * rf, rmaj = (k % 4 === 0), rRed = (k / 4) >= 6.3;
        var rp1 = polar(rCx, rCy, rR - 8, rang), rp2 = polar(rCx, rCy, rR - (rmaj ? 20 : 14), rang);
        el(NS, 'line', { x1: rp1[0].toFixed(1), y1: rp1[1].toFixed(1), x2: rp2[0].toFixed(1), y2: rp2[1].toFixed(1), stroke: rRed ? '#FCA5A5' : '#FFFFFF', 'stroke-width': rmaj ? 2.2 : 1.1, 'stroke-opacity': rmaj ? 0.95 : 0.7 }, svg);
        if (rmaj) {
          var rlp = polar(rCx, rCy, rR - 34, rang);
          svgText(NS, rlp[0].toFixed(1), (rlp[1] + 5).toFixed(1), '' + (k / 4), { fill: rRed ? '#FCA5A5' : '#FFFFFF', 'font-size': 15, 'font-weight': 800, 'text-anchor': 'middle' }, svg);
        }
      }
      svgText(NS, rCx, rCy - 35, 'V8 BITURBO', { fill: '#FFFFFF', 'font-size': 11, 'font-weight': 800, 'letter-spacing': '1.2px', 'text-anchor': 'middle' }, svg);
      svgText(NS, rCx, rCy + 42, 'R  N  P', { fill: '#94A3B8', 'font-size': 10.5, 'font-weight': 700, 'text-anchor': 'middle' }, svg);
      el(NS, 'rect', { x: rCx - 16, y: rCy + 48, width: 18, height: 18, rx: 2, fill: 'none', stroke: '#FFFFFF', 'stroke-width': 1.4 }, svg);
      var dialGear = svgText(NS, rCx - 7, rCy + 61.5, 'P', { fill: '#FFFFFF', 'font-size': 12.5, 'font-weight': 800, 'text-anchor': 'middle' }, svg);
      svgText(NS, rCx + 12, rCy + 61.5, 'M', { fill: '#FFFFFF', 'font-size': 12.5, 'font-weight': 800, 'text-anchor': 'middle' }, svg);
      svgText(NS, rCx + 44, rCy + 52, '1/m' + 'in', { fill: '#CBD5E1', 'font-size': 8.5, 'font-weight': 700, 'text-anchor': 'middle' }, svg);
      svgText(NS, rCx + 44, rCy + 61, 'x1000', { fill: '#CBD5E1', 'font-size': 8.5, 'font-weight': 700, 'text-anchor': 'middle' }, svg);

      var rpmNeedle = makeNeedle(rCx, rCy);
      var tempCap = makeCapsule(rCx, rCy + 114, false);

      var modeTxt = svgText(NS, 456, 279, 'M ON', { fill: '#E2E8F0', 'font-size': 11.5, 'font-weight': 800 }, svg);
      var hpTxt = svgText(NS, 600, 279, 'HP 100%', { fill: '#E2E8F0', 'font-size': 11.5, 'font-weight': 800, 'text-anchor': 'middle' }, svg);
      var washTxt = svgText(NS, 744, 279, 'WASH 100%', { fill: '#CBD5E1', 'font-size': 11.5, 'font-weight': 700, 'text-anchor': 'end' }, svg);
      var icons = buildIcons(NS, svg, 456, 291, '#060709');
      var odoTxt = svgText(NS, 744, 304, '0 km  00:00', { fill: '#94A3B8', 'font-size': 12, 'font-weight': 700, 'text-anchor': 'end' }, svg);

      return {
        shell: shell, rim: rim, sheen: sheen, turns: turns, ambTxt: ambTxt,
        topSpd: topSpd, topGear: topGear, moveNeedle: moveNeedle,
        spdNeedle: spdNeedle, rpmNeedle: rpmNeedle, fuelCap: fuelCap, tempCap: tempCap,
        dialGear: dialGear, modeTxt: modeTxt, hpTxt: hpTxt,
        washTxt: washTxt, icons: icons, odoTxt: odoTxt
      };
    },
    update: function (r, t, vis) {
      r.shell.setAttribute('fill-opacity', vis.bgOp.toFixed(3));
      r.rim.setAttribute('stroke-opacity', (vis.isGlass ? 0.24 + vis.bgOp * 0.22 : vis.bgOp * 0.28).toFixed(3));
      r.sheen.setAttribute('opacity', (vis.isGlass && vis.bgOp > 0.05) ? (0.35 + vis.bgOp * 0.65).toFixed(3) : '0');

      updateTurnPair(r.turns, t);
      r.ambTxt.textContent = t.ambTxt;
      var dispSpd = Math.round(clampVal(t.speed, 0, 330));
      r.topSpd.textContent = '' + dispSpd;
      r.topGear.textContent = t.gear;
      r.dialGear.textContent = t.gear;

      r.moveNeedle(r.spdNeedle, 126 + 288 * mercSpeedToFrac(dispSpd));
      r.moveNeedle(r.rpmNeedle, 126 + 288 * clampVal(t.rpm / t.maxRpm, 0, 1));

      var fLow = t.fuelPct <= 15;
      r.fuelCap.valT.textContent = t.fuelTxt;
      r.fuelCap.valT.setAttribute('fill', fLow ? '#EF4444' : '#FFFFFF');
      r.fuelCap.bar.setAttribute('width', '' + Math.round(68 * clampVal(t.fuelPct / 100, 0, 1)));
      r.fuelCap.bar.setAttribute('fill', fLow ? '#EF4444' : (t.isElectro ? '#22C55E' : '#F8FAFC'));

      var tHot = t.engTemp >= 115;
      r.tempCap.valT.textContent = t.engTemp + ' C';
      r.tempCap.valT.setAttribute('fill', tHot ? '#EF4444' : '#FFFFFF');
      r.tempCap.bar.setAttribute('width', '' + Math.round(68 * clampVal((t.engTemp - 50) / 80, 0, 1)));
      r.tempCap.bar.setAttribute('fill', tHot ? '#EF4444' : '#F8FAFC');

      r.modeTxt.textContent = t.engineOn ? 'M ON' : 'M OFF';
      r.modeTxt.setAttribute('fill', t.engineOn ? '#E2E8F0' : '#FCA5A5');
      r.hpTxt.textContent = 'HP ' + t.dmgLabel;
      r.hpTxt.setAttribute('fill', t.hpPct <= 35 ? '#EF4444' : '#E2E8F0');
      r.washTxt.textContent = 'WASH ' + t.cleanPct + '%';
      updateIcons(r.icons, t);
      r.odoTxt.textContent = t.mileage + ' km  ' + t.timeStr;
    }
  };

  // =========================================================================
  // 3. VAG — VW Active Info Display (тахометр СЛЕВА, спидометр СПРАВА)
  // =========================================================================
  var vagTheme = {
    mount: function (svg, NS) {
      clearNode(svg);

      var shell = el(NS, 'path', {
        d: 'M 72 24 Q 112 12 168 12 L 1032 12 Q 1088 12 1128 24 Q 1172 68 1174 170 Q 1172 272 1128 312 Q 1088 322 1032 322 L 168 322 Q 112 322 72 312 Q 28 272 26 170 Q 28 68 72 24 Z M 453 66 L 453 248 L 747 248 L 747 66 Z',
        fill: 'url(#vagBg)', 'fill-opacity': 0.90, 'fill-rule': 'evenodd',
        stroke: '#94A3B8', 'stroke-opacity': 0.42, 'stroke-width': 1.8
      }, svg);
      var sheen = el(NS, 'path', {
        d: 'M 72 24 Q 112 12 168 12 L 1032 12 Q 1088 12 1128 24 L 1156 80 L 44 80 Z M 453 66 L 453 80 L 747 80 L 747 66 Z',
        fill: 'url(#vagSh)', 'fill-rule': 'evenodd', opacity: 0
      }, svg);

      var haloL = el(NS, 'circle', { cx: 256, cy: 170, r: 142, fill: 'url(#vagHalo)' }, svg);
      var haloR = el(NS, 'circle', { cx: 944, cy: 170, r: 142, fill: 'url(#vagHalo)' }, svg);

      var turns = buildTurnPair(NS, svg, 464, 716, 27, false);
      svgText(NS, 514, 40, 'W', { fill: '#CBD5E1', 'font-size': 12.5, 'font-weight': 800, 'text-anchor': 'middle' }, svg);
      var timeTxt = svgText(NS, 600, 41, '00:00', { fill: '#FFFFFF', 'font-size': 15.5, 'font-weight': 800, 'text-anchor': 'middle' }, svg);
      var ambTxt = svgText(NS, 674, 40, '+16 C', { fill: '#E2E8F0', 'font-size': 13, 'font-weight': 700, 'text-anchor': 'middle' }, svg);
      drawRadarFrame(NS, svg, '#3B82F6', '#3B82F6', '#60A5FA', 0.42);

      function makeShortNeedle(cx, cy) {
        var gl = el(NS, 'line', { stroke: '#EF4444', 'stroke-opacity': 0.42, 'stroke-width': 7, 'stroke-linecap': 'round' }, svg);
        var cr = el(NS, 'line', { stroke: '#FFFFFF', 'stroke-width': 3.2, 'stroke-linecap': 'round' }, svg);
        return { gl: gl, cr: cr, cx: cx, cy: cy };
      }
      function moveShortNeedle(n, ang) {
        var p0 = polar(n.cx, n.cy, 60, ang), p1 = polar(n.cx, n.cy, 118, ang);
        setLinePos(n.gl, p0, p1);
        setLinePos(n.cr, p0, p1);
      }

      function makeSubArc(cx, cy, r, leftLbl, midLbl, rightLbl, redL, redR, isTemp) {
        var aStart = 114, aEnd = 66, k;
        el(NS, 'path', { d: arcPath(cx, cy, r, aStart, aEnd), stroke: '#334155', 'stroke-width': 2.5 }, svg);
        for (k = 0; k <= 8; k++) {
          var a = aStart + (aEnd - aStart) * (k / 8);
          var p1 = polar(cx, cy, r, a), p2 = polar(cx, cy, r - (k % 4 === 0 ? 7 : 4), a);
          var isRed = (redL && k <= 1) || (redR && k >= 7);
          el(NS, 'line', { x1: p1[0].toFixed(1), y1: p1[1].toFixed(1), x2: p2[0].toFixed(1), y2: p2[1].toFixed(1), stroke: isRed ? '#EF4444' : '#E2E8F0', 'stroke-width': k % 4 === 0 ? 1.6 : 1 }, svg);
        }
        var ptr = el(NS, 'line', { stroke: '#EF4444', 'stroke-width': 2.6, 'stroke-linecap': 'round' }, svg);
        var pL = polar(cx, cy, r - 17, aStart - 2), pM = polar(cx, cy, r - 15, 90), pR = polar(cx, cy, r - 17, aEnd + 2);
        svgText(NS, pL[0].toFixed(1), (pL[1] + 2).toFixed(1), leftLbl, { fill: redL ? '#FCA5A5' : '#CBD5E1', 'font-size': 8.5, 'font-weight': 700, 'text-anchor': 'middle' }, svg);
        svgText(NS, pM[0].toFixed(1), (pM[1] + 2).toFixed(1), midLbl, { fill: '#CBD5E1', 'font-size': 8.5, 'font-weight': 700, 'text-anchor': 'middle' }, svg);
        svgText(NS, pR[0].toFixed(1), (pR[1] + 2).toFixed(1), rightLbl, { fill: redR ? '#FCA5A5' : '#CBD5E1', 'font-size': 8.5, 'font-weight': 700, 'text-anchor': 'middle' }, svg);
        if (isTemp) buildTempGlyph(NS, svg, cx + 68, cy + 88, '#CBD5E1');
        else buildFuelGlyph(NS, svg, cx - 78, cy + 89, '#CBD5E1');
        return { ptr: ptr, cx: cx, cy: cy, r: r, aStart: aStart, aEnd: aEnd };
      }
      function moveSubArc(sa, frac) {
        var curA = sa.aStart + (sa.aEnd - sa.aStart) * clampVal(frac, 0, 1);
        setLinePos(sa.ptr, polar(sa.cx, sa.cy, sa.r - 12, curA), polar(sa.cx, sa.cy, sa.r + 1, curA));
      }

      // Левый колодец: Тахометр 0-8
      var lCx = 256, lCy = 170, lR = 128, lA0 = 132, lA1 = 408, i;
      el(NS, 'circle', { cx: lCx, cy: lCy, r: lR, fill: 'url(#vagDl)', stroke: '#3B82F6', 'stroke-opacity': 0.55, 'stroke-width': 2.5 }, svg);
      el(NS, 'circle', { cx: lCx, cy: lCy, r: lR - 3, fill: 'none', stroke: '#E2E8F0', 'stroke-opacity': 0.78, 'stroke-width': 1.2 }, svg);
      el(NS, 'path', { d: arcPath(lCx, lCy, lR - 8, lA0 + (lA1 - lA0) * (6.0 / 8), lA1), stroke: '#EF4444', 'stroke-opacity': 0.85, 'stroke-width': 6 }, svg);
      for (i = 0; i <= 32; i++) {
        var rf = i / 32, ang = lA0 + (lA1 - lA0) * rf, maj = (i % 4 === 0), isRed = (i / 4) >= 6.0;
        var p1 = polar(lCx, lCy, lR - 5, ang), p2 = polar(lCx, lCy, lR - (maj ? 16 : 11), ang);
        el(NS, 'line', { x1: p1[0].toFixed(1), y1: p1[1].toFixed(1), x2: p2[0].toFixed(1), y2: p2[1].toFixed(1), stroke: isRed ? '#FCA5A5' : '#FFFFFF', 'stroke-width': maj ? 2.1 : 1, 'stroke-opacity': maj ? 0.95 : 0.6 }, svg);
        if (maj) {
          var lp = polar(lCx, lCy, lR - 30, ang);
          svgText(NS, lp[0].toFixed(1), (lp[1] + 5).toFixed(1), '' + (i / 4), { fill: isRed ? '#FCA5A5' : '#FFFFFF', 'font-size': 15, 'font-weight': 700, 'text-anchor': 'middle' }, svg);
        }
      }
      svgText(NS, lCx - 66, lCy + 34, '1/m' + 'in', { fill: '#CBD5E1', 'font-size': 8.5, 'font-weight': 700, 'text-anchor': 'middle' }, svg);
      svgText(NS, lCx - 66, lCy + 43, 'x1000', { fill: '#CBD5E1', 'font-size': 8.5, 'font-weight': 700, 'text-anchor': 'middle' }, svg);

      el(NS, 'circle', { cx: lCx, cy: lCy, r: 58, fill: '#080D17', stroke: '#94A3B8', 'stroke-opacity': 0.55, 'stroke-width': 1.2 }, svg);
      el(NS, 'path', { d: arcPath(lCx, lCy, 51, 145, 215), stroke: '#2563EB', 'stroke-width': 6, 'stroke-opacity': 0.78 }, svg);
      el(NS, 'path', { d: arcPath(lCx, lCy, 51, -35, 35), stroke: '#2563EB', 'stroke-width': 6, 'stroke-opacity': 0.78 }, svg);
      svgText(NS, lCx, lCy - 14, 'Состояние', { fill: '#94A3B8', 'font-size': 10, 'font-weight': 600, 'text-anchor': 'middle' }, svg);
      var hpTxt = svgText(NS, lCx, lCy + 11, '100%', { fill: '#FFFFFF', 'font-size': 24, 'font-weight': 800, 'text-anchor': 'middle' }, svg);
      svgText(NS, lCx, lCy + 26, 'HP авто', { fill: '#60A5FA', 'font-size': 9.5, 'font-weight': 700, 'text-anchor': 'middle' }, svg);
      var rpmNeedle = makeShortNeedle(lCx, lCy);
      var gearTxt = svgText(NS, lCx, lCy + 82, 'P', { fill: '#FFFFFF', 'font-size': 21, 'font-weight': 800, 'text-anchor': 'middle' }, svg);
      var tempArc = makeSubArc(lCx, lCy, lR - 4, '50', '90', '130', false, true, true);

      // Правый колодец: Спидометр 0-320
      var rCx = 944, rCy = 170, rR = 128, rA0 = 132, rA1 = 408;
      el(NS, 'circle', { cx: rCx, cy: rCy, r: rR, fill: 'url(#vagDl)', stroke: '#3B82F6', 'stroke-opacity': 0.55, 'stroke-width': 2.5 }, svg);
      el(NS, 'circle', { cx: rCx, cy: rCy, r: rR - 3, fill: 'none', stroke: '#E2E8F0', 'stroke-opacity': 0.78, 'stroke-width': 1.2 }, svg);
      var vMarks = [0,10,20,30,40,50,60,70,80,90,100,110,120,140,160,180,200,230,260,290,320];
      var vMaj = { 0:1,20:1,40:1,60:1,80:1,100:1,120:1,160:1,200:1,260:1,320:1 };
      for (i = 0; i < vMarks.length; i++) {
        var val = vMarks[i], sAng = rA0 + (rA1 - rA0) * vagSpeedToFrac(val), sMaj = !!vMaj[val];
        var sp1 = polar(rCx, rCy, rR - 5, sAng), sp2 = polar(rCx, rCy, rR - (sMaj ? 16 : 11), sAng);
        el(NS, 'line', { x1: sp1[0].toFixed(1), y1: sp1[1].toFixed(1), x2: sp2[0].toFixed(1), y2: sp2[1].toFixed(1), stroke: '#FFFFFF', 'stroke-width': sMaj ? 2.1 : 1, 'stroke-opacity': sMaj ? 0.95 : 0.62 }, svg);
        if (sMaj) {
          var slp = polar(rCx, rCy, rR - 30, sAng);
          svgText(NS, slp[0].toFixed(1), (slp[1] + 4.5).toFixed(1), '' + val, { fill: '#FFFFFF', 'font-size': 12.5, 'font-weight': 700, 'text-anchor': 'middle' }, svg);
        }
      }
      svgText(NS, rCx - 66, rCy + 34, 'km/h', { fill: '#CBD5E1', 'font-size': 9.5, 'font-weight': 700, 'text-anchor': 'middle' }, svg);

      el(NS, 'circle', { cx: rCx, cy: rCy, r: 58, fill: '#080D17', stroke: '#94A3B8', 'stroke-opacity': 0.55, 'stroke-width': 1.2 }, svg);
      el(NS, 'path', { d: arcPath(rCx, rCy, 51, 130, 310), stroke: '#1E293B', 'stroke-width': 4.5, 'stroke-linecap': 'round' }, svg);
      var fuelInnerArc = el(NS, 'path', { d: arcPath(rCx, rCy, 51, 130, 310), stroke: '#3B82F6', 'stroke-width': 4.5, 'stroke-linecap': 'round' }, svg);
      buildFuelGlyph(NS, svg, rCx - 5, rCy - 26, '#94A3B8');
      var fuelTxt = svgText(NS, rCx, rCy + 11, '100%', { fill: '#FFFFFF', 'font-size': 22, 'font-weight': 800, 'text-anchor': 'middle' }, svg);
      svgText(NS, rCx, rCy + 26, 'топливо', { fill: '#94A3B8', 'font-size': 9.5, 'font-weight': 600, 'text-anchor': 'middle' }, svg);
      var spdNeedle = makeShortNeedle(rCx, rCy);
      var spdVal = svgText(NS, rCx + 4, rCy + 82, '0', { fill: '#FFFFFF', 'font-size': 21, 'font-weight': 800, 'text-anchor': 'end' }, svg);
      svgText(NS, rCx + 9, rCy + 82, 'km/h', { fill: '#CBD5E1', 'font-size': 10, 'font-weight': 700, 'text-anchor': 'start' }, svg);
      var fuelArc = makeSubArc(rCx, rCy, rR - 4, '0', '1/2', '1', true, false, false);

      el(NS, 'path', { d: 'M 404 260 L 456 266 L 744 266 L 796 260', stroke: '#3B82F6', 'stroke-opacity': 0.85, 'stroke-width': 1.8 }, svg);
      var odoTxt = svgText(NS, 460, 287, 'trip 0 km', { fill: '#E2E8F0', 'font-size': 12.5, 'font-weight': 700 }, svg);
      var icons = buildIcons(NS, svg, 460, 296, '#060911');
      var washTxt = svgText(NS, 740, 287, 'WASH 100%', { fill: '#60A5FA', 'font-size': 12, 'font-weight': 700, 'text-anchor': 'end' }, svg);
      var tempTxt = svgText(NS, 740, 309, '90 C', { fill: '#94A3B8', 'font-size': 11.5, 'font-weight': 700, 'text-anchor': 'end' }, svg);

      return {
        shell: shell, sheen: sheen, haloL: haloL, haloR: haloR,
        turns: turns, timeTxt: timeTxt, ambTxt: ambTxt,
        hpTxt: hpTxt, rpmNeedle: rpmNeedle, gearTxt: gearTxt, tempArc: tempArc,
        moveShortNeedle: moveShortNeedle, moveSubArc: moveSubArc,
        fuelInnerArc: fuelInnerArc, fuelTxt: fuelTxt, spdNeedle: spdNeedle, spdVal: spdVal, fuelArc: fuelArc,
        odoTxt: odoTxt, icons: icons, washTxt: washTxt, tempTxt: tempTxt
      };
    },
    update: function (r, t, vis) {
      r.shell.setAttribute('fill-opacity', vis.bgOp.toFixed(3));
      r.shell.setAttribute('stroke-opacity', (vis.isGlass ? 0.24 + vis.bgOp * 0.24 : vis.bgOp * 0.30).toFixed(3));
      r.sheen.setAttribute('opacity', (vis.isGlass && vis.bgOp > 0.05) ? (0.35 + vis.bgOp * 0.65).toFixed(3) : '0');
      r.haloL.setAttribute('opacity', vis.bgOp.toFixed(3));
      r.haloR.setAttribute('opacity', vis.bgOp.toFixed(3));

      updateTurnPair(r.turns, t);
      r.timeTxt.textContent = t.timeStr;
      r.ambTxt.textContent = t.ambTxt;

      r.hpTxt.textContent = t.dmgLabel;
      r.hpTxt.setAttribute('fill', t.hpPct <= 35 ? '#EF4444' : '#FFFFFF');
      r.moveShortNeedle(r.rpmNeedle, 132 + 276 * clampVal(t.rpm / t.maxRpm, 0, 1));
      r.gearTxt.textContent = t.gear;
      r.moveSubArc(r.tempArc, (t.engTemp - 50) / 80);

      var dispSpd = Math.round(clampVal(t.speed, 0, 320));
      var fFrac = clampVal(t.fuelPct / 100, 0, 1);
      r.fuelInnerArc.setAttribute('d', fFrac > 0.005 ? arcPath(944, 170, 51, 130, 130 + 180 * fFrac) : '');
      r.fuelInnerArc.setAttribute('stroke', t.fuelPct <= 15 ? '#EF4444' : (t.isElectro ? '#22C55E' : '#3B82F6'));
      r.fuelTxt.textContent = t.fuelTxt;
      r.fuelTxt.setAttribute('fill', t.fuelPct <= 15 ? '#EF4444' : '#FFFFFF');
      r.moveShortNeedle(r.spdNeedle, 132 + 276 * vagSpeedToFrac(dispSpd));
      r.spdVal.textContent = '' + dispSpd;
      r.moveSubArc(r.fuelArc, fFrac);

      r.odoTxt.textContent = 'trip ' + t.mileage + ' km';
      updateIcons(r.icons, t);
      r.washTxt.textContent = 'WASH ' + t.cleanPct + '%';
      r.tempTxt.textContent = t.engTemp + ' C';
    }
  };

  window.__sokolovdsClusterThemes = {
    standard: stdTheme,
    mercedes: mercTheme,
    vag: vagTheme
  };
})();
