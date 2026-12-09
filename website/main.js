// Net Speed Meter website: show the newest version and file size, and animate
// the illustrative widgets. Download links already point to the newest files
// (GitHub's /releases/latest/download/ links), so they work without this script.
(function () {
  "use strict";
  var repo = window.NSM_REPO;

  // 1. Latest release: version number and installer size.
  if (repo && window.fetch) {
    fetch("https://api.github.com/repos/" + repo + "/releases/latest", {
      headers: { Accept: "application/vnd.github+json" }
    })
      .then(function (r) { return r.ok ? r.json() : null; })
      .then(function (rel) {
        if (!rel || !rel.tag_name) return;
        var version = String(rel.tag_name).replace(/^v/i, "").replace(/^(\d+\.\d+)\.0$/, "$1");   // v1.2.0 -> 1.2
        var setup = (rel.assets || []).filter(function (a) { return /^NetSpeedMeter-Setup.*\.exe$/i.test(a.name); })[0];
        var kb = setup ? Math.round(setup.size / 1024) : null;
        document.querySelectorAll("[data-version]").forEach(function (el) {
          el.textContent = "Version v" + version + (kb ? " · " + kb + " KB" : "") +
            " · No admin rights needed · Windows 11 / 10 (64-bit)";
        });
        document.querySelectorAll("[data-version-only]").forEach(function (el) { el.textContent = "v" + version; });
      })
      .catch(function () { /* keep the built-in text */ });
  }

  // 2. Demo widgets: values drift like real traffic (an illustration, not your speed).
  var reduce = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  if (reduce || !document.querySelector("[data-demo]")) return;
  var speed = { down: 12.5 * 1024 * 1024, up: 850 * 1024 };

  // Same rules as the app: KB/MB/GB with 1024 steps, or Kbps/Mbps/Gbps with 1000 steps.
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
  function drift(v, min, max) {
    v *= 0.75 + Math.random() * 0.5;
    if (Math.random() < 0.08) v = min + Math.random() * (max - min);
    return Math.min(max, Math.max(min, v));
  }
  function tick() {
    speed.down = drift(speed.down, 200 * 1024, 40 * 1024 * 1024);
    speed.up = drift(speed.up, 20 * 1024, 4 * 1024 * 1024);
    ["down", "up"].forEach(function (dir) {
      document.querySelectorAll('[data-demo="' + dir + '"]').forEach(function (el) {
        el.textContent = fmt(speed[dir], el.getAttribute("data-mode") === "bits")[0];
      });
      document.querySelectorAll('[data-unit="' + dir + '"]').forEach(function (el) {
        el.textContent = fmt(speed[dir], el.getAttribute("data-mode") === "bits")[1];
      });
    });
  }
  setInterval(tick, 1000);
})();
