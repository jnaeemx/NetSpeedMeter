/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Sk Md Jannatul Naeem
 */
// Net Speed Meter website. Everything here is optional polish: the page and all
// download links work without it. No cookies, no tracking.
// (Version, date, sizes and the download count are written into the pages when
// the site is built: after every release and every few hours.)
//  2. illustrative speed numbers that move like real traffic
//  3. the "Make it fit your taskbar" option preview
//  4. a note and share/copy buttons for visitors on phones, Macs and Linux
//  5. a download bar that appears on phones after scrolling past the hero
//  6. the visitor's own time on the illustrated taskbar clock
(function () {
  "use strict";
  var reduce = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  function $all(sel) { return Array.prototype.slice.call(document.querySelectorAll(sel)); }

  // 2. Illustrative speeds -----------------------------------------------------
  var speed = { down: 12.5 * 1024 * 1024, up: 850 * 1024 };
  // Same rules as the app: KB/MB/GB in steps of 1024, or Kbps/Mbps/Gbps in steps of 1000.
  function fmt(bytesPerSec, bits) {
    var v, i = 0, units;
    if (bits) {
      v = bytesPerSec * 8 / 1000; units = ["Kbps", "Mbps", "Gbps"];
      while (v >= 999.5 && i < 2) { v /= 1000; i++; }
    } else {
      v = bytesPerSec / 1024; units = ["KB/s", "MB/s", "GB/s"];
      while (v >= 999.5 && i < 2) { v /= 1024; i++; }
    }
    var n = i === 0 ? (v < 99.95 ? v.toFixed(1) : v.toFixed(0))
                    : (v < 9.995 ? v.toFixed(2) : v < 99.95 ? v.toFixed(1) : v.toFixed(0));
    return [n, units[i]];
  }
  function render() {
    ["down", "up"].forEach(function (dir) {
      $all('[data-demo="' + dir + '"]').forEach(function (el) {
        el.textContent = fmt(speed[dir], el.getAttribute("data-mode") === "bits")[0];
      });
      $all('[data-unit="' + dir + '"]').forEach(function (el) {
        el.textContent = fmt(speed[dir], el.getAttribute("data-mode") === "bits")[1];
      });
    });
  }
  function drift(v, min, max) {
    v *= 0.75 + Math.random() * 0.5;
    if (Math.random() < 0.08) v = min + Math.random() * (max - min);
    return Math.min(max, Math.max(min, v));
  }
  if (!reduce && document.querySelector("[data-demo]")) {
    setInterval(function () {
      speed.down = drift(speed.down, 200 * 1024, 40 * 1024 * 1024);
      speed.up = drift(speed.up, 20 * 1024, 4 * 1024 * 1024);
      render();
    }, 1000);
  }

  // 3. Option preview ------------------------------------------------------------
  var form = document.getElementById("looks");
  var widget = document.getElementById("preview-widget");
  var preview = document.querySelector(".preview");
  if (form && widget && preview) {
    var apply = function () {
      var v = function (name) { var el = form.querySelector('[name="' + name + '"]:checked'); return el ? el.value : null; };
      var bits = v("units") === "bits";
      widget.querySelectorAll("[data-mode]").forEach(function (el) { el.setAttribute("data-mode", bits ? "bits" : "bytes"); });
      var light = v("theme") === "light";
      preview.setAttribute("data-theme", light ? "light" : "dark");
      widget.classList.toggle("light", light);
      widget.classList.toggle("one-row", v("layout") === "one");
      widget.setAttribute("data-textsize", v("size") || "m");
      var op = form.querySelector('[name="opacity"]');
      widget.style.opacity = String(Number(op.value) / 100);
      var out = form.querySelector("output");
      if (out) out.textContent = op.value + "%";
      render();
    };
    form.addEventListener("change", apply);
    form.addEventListener("input", apply);
    apply();
  }

  // 4. Not on Windows? Offer to send the link to a PC ------------------------------
  var ua = navigator.userAgent || "";
  var uad = navigator.userAgentData;
  var onWindows = (uad && uad.platform) ? uad.platform === "Windows" : /Windows NT/i.test(ua);
  var canonical = document.querySelector('link[rel="canonical"]');
  var home = canonical ? canonical.href.replace(/[^/]*$/, "") : location.href;
  var downloadPage = home.replace(/\/download\/$/, "/") + "download/";

  function share(btn, url, text) {
    var status = btn.parentNode.querySelector(".copied");
    function say(msg) { if (status) { status.textContent = msg; setTimeout(function () { status.textContent = ""; }, 4000); } }
    if (navigator.share) {
      navigator.share({ title: "Net Speed Meter", text: text, url: url }).catch(function () {});
    } else if (navigator.clipboard) {
      navigator.clipboard.writeText(url).then(function () { say("Link copied."); }, function () { say(url); });
    } else {
      say(url);
    }
  }
  $all("[data-share]").forEach(function (btn) {
    var toPc = !!btn.closest(".not-windows");
    if (!navigator.share && !navigator.clipboard) return;
    if (!navigator.share && !toPc) btn.textContent = "Copy link to share";
    if (!navigator.share && toPc) { btn.hidden = true; return; }
    btn.hidden = false;
    btn.addEventListener("click", function () {
      share(btn, toPc ? downloadPage : home,
        toPc ? "Download Net Speed Meter on your Windows PC" : "Net Speed Meter: a free internet speed meter for the Windows taskbar");
    });
  });
  $all("[data-copy]").forEach(function (btn) {
    if (!navigator.clipboard) { btn.hidden = true; return; }
    btn.addEventListener("click", function () {
      var status = btn.parentNode.querySelector(".copied");
      navigator.clipboard.writeText(downloadPage).then(function () { if (status) status.textContent = "Link copied. Open it on your PC."; });
    });
  });
  var note = document.getElementById("not-windows");
  if (note && !onWindows) note.hidden = false;

  // 5. Sticky download bar on phones ------------------------------------------------
  var sticky = document.getElementById("sticky-dl");
  var heroBtn = document.getElementById("hero-download");
  if (sticky && heroBtn && "IntersectionObserver" in window) {
    sticky.hidden = false;
    document.body.classList.add("has-sticky");
    if (!onWindows) {
      var main = sticky.querySelector("[data-sticky-main]");
      main.textContent = "Send to PC";
      main.addEventListener("click", function (e) {
        if (navigator.share) { e.preventDefault(); navigator.share({ title: "Net Speed Meter", url: downloadPage }).catch(function () {}); }
      });
    }
    var finalCta = document.querySelector(".final-cta");
    var heroGone = false, finalSeen = false;
    var update = function () { sticky.classList.toggle("show", heroGone && !finalSeen); };
    new IntersectionObserver(function (es) {
      es.forEach(function (e) {
        if (e.target === heroBtn) heroGone = !e.isIntersecting && e.boundingClientRect.top < 0;
        else finalSeen = e.isIntersecting;
      });
      update();
    }).observe(heroBtn);
    if (finalCta) new IntersectionObserver(function (es) { finalSeen = es[0].isIntersecting; update(); }).observe(finalCta);
  }

  // 6. Taskbar clock shows the visitor's time --------------------------------------
  function clock() {
    var now = new Date();
    $all("[data-clock]").forEach(function (el) {
      var spans = el.querySelectorAll("span");
      if (spans.length < 2) return;
      spans[0].textContent = now.toLocaleTimeString([], { hour: "numeric", minute: "2-digit" });
      spans[1].textContent = now.toLocaleDateString();
    });
  }
  if (document.querySelector("[data-clock]")) { clock(); setInterval(clock, 30000); }

  // 7. Speed and download-time calculator (blog: Mbps vs MB/s) -----------------
  var calc = document.getElementById("speed-calc");
  if (calc) {
    var MiB = 1048576, GiB = 1073741824;
    var el = function (id) { return document.getElementById(id); };
    var num = function (v, d) { return Number(v).toLocaleString("en-US", { maximumFractionDigits: d }); };
    var nice = function (v) { return v >= 100 ? num(v, 0) : v >= 10 ? num(v, 1) : num(v, 2); };
    var dur = function (sec) {
      if (!isFinite(sec)) return "forever";
      if (sec < 60) return num(Math.max(sec, 0.1), 1) + " seconds";
      if (sec < 3600) return num(sec / 60, 1) + " minutes";
      if (sec < 86400) return num(sec / 3600, 1) + " hours";
      return num(sec / 86400, 1) + " days";
    };
    var update = function () {
      var v = Math.max(0, parseFloat(el("calc-speed").value) || 0);
      var unit = el("calc-unit").value;
      var bytesPerSec = unit === "mbps" ? v * 1e6 / 8 : unit === "mibs" ? v * MiB : v * 1024;
      var mbps = bytesPerSec * 8 / 1e6;
      el("calc-speed-out").textContent = nice(mbps) + " Mbps = " + nice(bytesPerSec / MiB) + " MB/s (" +
        nice(bytesPerSec / 1e6) + " MB/s if 1 MB = 1,000,000 bytes) = " + num(bytesPerSec / 1024, 0) + " KB/s";
      var size = Math.max(0, parseFloat(el("calc-size").value) || 0);
      var bytes = size * (el("calc-size-unit").value === "gb" ? GiB : MiB);
      el("calc-time-out").textContent = bytesPerSec > 0
        ? "At " + nice(mbps) + " Mbps, " + num(size, 2) + " " + el("calc-size-unit").value.toUpperCase() +
          " takes at least " + dur(bytes / bytesPerSec) + "."
        : "Enter a speed above 0.";
    };
    calc.addEventListener("input", update);
    calc.addEventListener("change", update);
    update();
  }

  // 8. Blog posts: fold the contents on small screens, and mark the section being read
  var toc = document.querySelector(".post-toc");
  if (toc) {
    if (window.matchMedia && window.matchMedia("(max-width: 1000px)").matches) toc.removeAttribute("open");
    var links = Array.prototype.slice.call(toc.querySelectorAll('a[href^="#"]'));
    var byId = {};
    links.forEach(function (a) { byId[a.getAttribute("href").slice(1)] = a; });
    if ("IntersectionObserver" in window) {
      var visible = {};
      var mark = function () {
        var first = null;
        links.forEach(function (a) { var id = a.getAttribute("href").slice(1); if (!first && visible[id]) first = a; });
        if (!first) return;
        links.forEach(function (a) { a.classList.toggle("current", a === first); if (a === first) a.setAttribute("aria-current", "location"); else a.removeAttribute("aria-current"); });
      };
      var io = new IntersectionObserver(function (es) {
        es.forEach(function (e) { visible[e.target.getAttribute("data-toc")] = e.isIntersecting; });
        mark();
      }, { rootMargin: "-80px 0px -55% 0px" });
      Object.keys(byId).forEach(function (id) {
        var h = document.getElementById(id);
        if (!h) return;
        var box = h.closest("section") || h;
        box.setAttribute("data-toc", id);
        io.observe(box);
      });
    }
  }

  // 9. Charts: a tooltip for each mark, on hover and on keyboard focus
  var marks = document.querySelectorAll("[data-tip]");
  if (marks.length) {
    var tip = document.createElement("div");
    tip.className = "viz-tip";
    tip.setAttribute("aria-hidden", "true");
    document.body.appendChild(tip);
    var place = function (x, y) {
      var w = tip.offsetWidth, h = tip.offsetHeight;
      var left = Math.min(Math.max(8, x - w / 2), window.innerWidth - w - 8);
      var top = y - h - 12;
      if (top < 8) top = y + 18;
      tip.style.left = left + "px";
      tip.style.top = top + "px";
    };
    var current = null;
    var anchor = function (m) {
      var r = (m.querySelector(".hbar-fill") || m).getBoundingClientRect();
      place(r.right, r.top);
    };
    var show = function (m) { current = m; tip.textContent = m.getAttribute("data-tip"); tip.classList.add("on"); };
    var hide = function () { current = null; tip.classList.remove("on"); };
    Array.prototype.forEach.call(marks, function (m) {
      m.addEventListener("pointerenter", function (e) { show(m); place(e.clientX, e.clientY); });
      m.addEventListener("pointermove", function (e) { place(e.clientX, e.clientY); });
      m.addEventListener("pointerleave", function () { if (document.activeElement !== m) hide(); });
      m.addEventListener("focus", function () { show(m); anchor(m); });
      m.addEventListener("blur", hide);
      m.addEventListener("keydown", function (e) { if (e.key === "Escape") hide(); });
    });
    window.addEventListener("scroll", function () {
      if (current && document.activeElement === current) anchor(current); else hide();
    }, { passive: true });
  }
})();
