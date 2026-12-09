// Net Speed Meter website: point the download buttons at the newest installer,
// and animate the illustrative widget.
(function () {
  "use strict";
  var repo = window.NSM_REPO;

  // 1. Latest release: direct installer link and version number.
  if (repo && window.fetch) {
    fetch("https://api.github.com/repos/" + repo + "/releases/latest", {
      headers: { Accept: "application/vnd.github+json" }
    })
      .then(function (r) { return r.ok ? r.json() : null; })
      .then(function (rel) {
        if (!rel || !rel.assets) return;
        var setup = rel.assets.filter(function (a) { return /Setup-.*\.exe$/i.test(a.name); })[0];
        var version = String(rel.tag_name || "").replace(/^v/i, "");
        if (setup) {
          document.querySelectorAll("[data-download]").forEach(function (a) {
            a.href = setup.browser_download_url;
          });
        }
        var kb = setup ? Math.round(setup.size / 1024) : null;
        document.querySelectorAll("[data-version]").forEach(function (el) {
          el.textContent = "Version " + version + (kb ? " · " + kb + " KB" : "") + " · No admin rights needed";
        });
      })
      .catch(function () { /* keep the link to the releases page */ });
  }

  // 2. Demo widget: values drift like real traffic (an illustration, not your speed).
  var reduce = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  if (reduce) return;
  var down = 12.5 * 1024 * 1024, up = 850 * 1024;

  function fmt(bytesPerSec) {
    var v = bytesPerSec / 1024, units = ["KB/s", "MB/s", "GB/s"], i = 0;
    while (v >= 999.5 && i < 2) { v /= 1024; i++; }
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
    down = drift(down, 200 * 1024, 40 * 1024 * 1024);
    up = drift(up, 20 * 1024, 4 * 1024 * 1024);
    [["down", down], ["up", up]].forEach(function (pair) {
      var f = fmt(pair[1]);
      document.querySelectorAll('[data-demo="' + pair[0] + '"]').forEach(function (el) { el.textContent = f[0]; });
      document.querySelectorAll('[data-unit="' + pair[0] + '"]').forEach(function (el) { el.textContent = f[1]; });
    });
  }
  setInterval(tick, 1000);
})();
