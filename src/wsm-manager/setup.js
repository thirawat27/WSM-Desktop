"use strict";
// First-time setup. The user picks a runtime, presses Install (which is also the acceptance of
// Apple's license, stated right above the button) and watches progress.
// Every technical step (download, disks, installer, macOS first boot) happens out of sight.
const API = location.origin;
const pane = document.getElementById("pane");
const steps = ["welcome", "review", "install"];
const S = { step: "welcome", runtime: "full", accepted: false, env: null, timer: null, shown: 0 };
const reduceMotion = matchMedia("(prefers-reduced-motion: reduce)").matches;

async function api(path, opts) { const r = await fetch(API + path, opts); try { return await r.json(); } catch { return {}; } }
const gb = (b) => (b / 1e9).toFixed(1).replace(/\.0$/, "") + " GB";
const CHECK = `<svg viewBox="0 0 12 12"><path d="M2.5 6.5l2.2 2.2 4.8-5"/></svg>`;

// Marks the steps passed and the current one.
function syncRail(step) {
  const list = document.getElementById("steps");
  const cur = steps.indexOf(step);
  list.querySelectorAll("li").forEach((li) => {
    const i = steps.indexOf(li.dataset.step);
    li.classList.toggle("done", i < cur || step === "done");
    if (i === cur) li.setAttribute("aria-current", "step"); else li.removeAttribute("aria-current");
  });
}

async function go(step) {
  S.step = step;
  syncRail(step);
  await VIEWS[step]();
  pane.classList.remove("in"); void pane.offsetWidth; pane.classList.add("in");
  const h = pane.querySelector("h2"); if (h) { h.tabIndex = -1; h.focus({ preventScroll: true }); }
}

function foot(...buttons) {
  const f = document.createElement("div"); f.className = "foot";
  for (const [label, fn, primary, disabled] of buttons) {
    const b = document.createElement("button"); b.className = "btn" + (primary ? " primary" : " quiet");
    b.dataset.icon = { "Get started": "next", Install: "download", Back: "back", "Check again": "refresh", "Try again": "refresh", "Save diagnostic report": "report", "Open WSM": "next" }[label] || "check"; b.textContent = label; b.onclick = fn; b.disabled = !!disabled; f.appendChild(b);
  }
  pane.appendChild(f); return f;
}

const VIEWS = {
  welcome() {
    pane.innerHTML = `
      <img class="hero" src="/ui/wsm.png" alt="" />
      <h2>The whole of macOS, at home on Windows</h2>
      <p class="lede">WSM sets up the complete macOS on this PC. Use its whole desktop, or open its apps like any Windows app.</p>
      <dl class="features">
        <div><dt data-icon="window">Your choice of view</dt><dd>The whole Mac desktop, or each Mac app in its own window.</dd></div>
        <div><dt data-icon="grid">Start and taskbar</dt><dd>Mac apps are in the Start menu, and you can pin them.</dd></div>
        <div><dt data-icon="camera">Your devices</dt><dd>Use this PC's camera, files and USB devices in Mac apps.</dd></div>
      </dl>`;
    foot(["Get started", () => go("review"), true]);
  },

  async review() {
    S.env = S.env || await api("/api/setup/plan");
    const e = S.env || {};
    const reuse = e.reuse_installer;
    const lowSpace = typeof e.free_bytes === "number" && e.free_bytes < (e.disk_needed_bytes || 40e9);
    const whpxUnavailable = e.whpx_ready === false;
    const DRIVE_KIND = { nvme: "NVMe SSD (fast)", ssd: "SSD (fast)", hdd: "Hard disk (slow)", usb: "USB drive (slow)" };
    pane.innerHTML = `
      <h2>Ready when you are</h2>
      <p class="lede">${reuse
        ? "Everything needed is already on this PC, so nothing will be downloaded."
        : "macOS is downloaded directly from Apple."}</p>
      <dl class="facts">
        <div class="fact"><dt data-icon="window">macOS</dt><dd>${e.macos_name || "macOS Tahoe"}</dd></div>
        <div class="fact"><dt data-icon="download">Download</dt><dd>${reuse ? "Nothing" : gb(e.download_bytes || 0)}</dd></div>
        <div class="fact"><dt data-icon="resize">Space needed</dt><dd>About ${gb(e.disk_needed_bytes || 40e9)} on ${e.drive || "F:"} during setup, about 20 GB afterwards</dd></div>
        <div class="fact"><dt data-icon="disk">Free space</dt><dd>${e.free_bytes ? gb(e.free_bytes) : "—"}</dd></div>
        ${DRIVE_KIND[e.drive_kind] ? `<div class="fact"><dt data-icon="speed">Drive</dt><dd>${DRIVE_KIND[e.drive_kind]}</dd></div>` : ""}
      </dl>
      <div id="drive-speed"></div>
      <p class="fine" id="storage-path"></p>
      <button class="btn quiet" id="choose-storage" data-icon="folder" type="button">Choose storage location…</button>
      ${e.storage_custom ? `<button class="btn quiet" id="default-storage" data-icon="back" type="button">Use default location</button>` : ""}
      ${reuse ? "" : `<button class="btn quiet" id="choose-installer" data-icon="file" type="button" title="A macOS offline installer WSM downloaded before, on this PC or another one">Use an installer I already have…</button>`}
      <button class="btn quiet" id="open-existing" data-icon="disk" type="button" title="A macOS runtime made by WSM before: moved from another PC or drive, or a backup">Open an existing runtime…</button>
      <p class="lede">Takes about ${e.minutes || 45} minutes. Keep using your PC meanwhile; keep it plugged in and awake.</p>
      <p class="fine">By selecting Install you agree to Apple's
        <a href="https://www.apple.com/legal/sla/" target="_blank" rel="noopener">macOS Software License Agreement</a>.
        WSM downloads macOS directly from Apple and never redistributes it.</p>`;
    document.getElementById("storage-path").textContent = `macOS is stored in: ${e.storage_path || e.drive || "Default location"}`;
    if (e.storage_notice) {
      const box = document.createElement("div"); box.className = "warn";
      box.textContent = e.storage_notice;
      document.getElementById("drive-speed").appendChild(box);
    }
    // Each opens a Windows dialog or moves macOS's place; the page shows the new plan afterwards.
    const action = (id, path, failed, done = async () => { S.env = null; await go("review"); }) => {
      const button = document.getElementById(id);
      if (!button) return;
      button.onclick = async () => {
        const label = button.textContent;
        document.getElementById("storage-error")?.remove();
        button.disabled = true; button.textContent = "Waiting for your choice…";
        let result;
        try { result = await api(path, { method: "POST" }); } catch { result = { error: "WSM's background service isn't responding. Close and reopen WSM." }; }
        if (result.ok) { await done(); return; }
        button.disabled = false; button.textContent = label;
        if (result.cancelled) return;
        const error = document.createElement("p"); error.id = "storage-error"; error.className = "err"; error.setAttribute("role", "alert");
        error.textContent = result.error || failed;
        button.before(error); error.scrollIntoView({ block: "nearest" });
      };
    };
    action("default-storage", "/api/setup/storage/reset", "WSM couldn't change where macOS is stored.");
    action("choose-storage", "/api/setup/storage", "WSM couldn't change where macOS is stored.");
    action("choose-installer", "/api/setup/installer", "WSM couldn't use that installer.");
    // The dashboard then shows it like an installed runtime, already starting.
    action("open-existing", "/api/setup/open-existing", "WSM couldn't open that runtime.", () => { location.href = "/"; });
    if (e.drive_kind === "hdd" || e.drive_kind === "usb") {
      // macOS installs and runs from many small reads and writes: on a hard disk or USB drive
      // setup takes about twice as long and apps open far slower afterwards.
      const box = document.createElement("div"); box.className = "warn";
      const what = e.drive_kind === "usb" ? "a USB drive" : "a hard disk";
      box.textContent = `${e.drive || "This drive"} is ${what}. Setup takes about twice as long on it, and Mac apps open noticeably slower afterwards.` +
        (e.fast_drive ? ` ${e.fast_drive} is ${e.fast_drive_kind === "nvme" ? "an NVMe SSD" : "an SSD"} with ${gb(e.fast_drive_free)} free: choose a folder there with "Choose storage location…" for the fastest setup.`
                      : " An SSD with enough free space makes setup and macOS much faster.");
      document.getElementById("drive-speed").appendChild(box);
    }
    if (e.emulated) {
      const note = document.createElement("div"); note.className = "warn";
      note.textContent = "This PC has an ARM processor. Windows can't run Intel macOS directly on it, so WSM emulates the processor: setup takes several hours and apps run several times slower than on an Intel or AMD PC.";
      pane.appendChild(note);
    }
    if (whpxUnavailable) {
      const warning = document.createElement("div"); warning.className = "err";
      warning.textContent = e.whpx_problem || "Windows Hypervisor Platform is not available. Turn it on in Windows Features and restart Windows. If it still does not work, check virtualization in BIOS/UEFI and ensure the Windows hypervisor can start.";
      pane.appendChild(warning);
    }
    if (lowSpace) {
      const warning = document.createElement("div"); warning.className = "err";
      warning.textContent = `There isn't enough free space on ${e.drive || "this drive"}: setup needs about ${gb(e.disk_needed_bytes || 40e9)} and ${gb(e.free_bytes || 0)} is free. Free some space or choose another storage location.`;
      pane.appendChild(warning);
    }
    foot(["Install", () => { S.accepted = true; startInstall(); }, true, lowSpace || whpxUnavailable],
         ...(whpxUnavailable ? [["Check again", async () => { S.env = null; await go("review"); }]] : []),
         ["Back", () => go("welcome")]);
  },

  install() {
    pane.innerHTML = `
      <h2>Installing macOS</h2>
      <p class="lede">You can close this window. Installation carries on in the background.</p>
      <div class="install">
        <div class="big-ring">
          <svg viewBox="0 0 184 184"><circle class="track" cx="92" cy="92" r="85"/><circle class="fill" id="ring" cx="92" cy="92" r="85"/></svg>
          <div class="num"><div><b id="pct">0%</b><small id="eta">Starting</small></div></div>
        </div>
        <ol class="phases" id="phases">
          ${PHASES.map((p) => `<li data-at="${p.at}"><span class="pi">${CHECK}</span>${p.name}</li>`).join("")}
        </ol>
      </div>
      <div class="detail" id="detail"></div>
      <div id="err"></div>`;
    S.shown = 0;
    poll();
  },

  done() {
    pane.innerHTML = `
      <img class="hero" src="/ui/wsm.png" alt="" />
      <h2>macOS is ready</h2>
      <p class="lede">Open any .dmg, .pkg or .zip, or drop it on WSM. The app gets an icon on your Desktop and in Start.</p>`;
    foot(["Open WSM", () => (location.href = "/"), true]);
  },
};

// The checklist the ring walks through; "at" is the overall percent where each phase starts.
const PHASES = [
  { name: "Preparing this PC", at: 0 },
  { name: "Getting macOS", at: 8 },
  { name: "Installing macOS", at: 30 },
  { name: "First start", at: 75 },
  { name: "Finishing touches", at: 92 },
];

async function startInstall() {
  const r = await api("/api/setup/begin", { method: "POST", body: JSON.stringify({ runtime: S.runtime, license_accepted: S.accepted }) });
  if (r.ok === false && r.error) {
    const box = document.createElement("div"); box.className = "err"; box.textContent = r.error;
    pane.appendChild(box);
    return;
  }
  go("install");
}

// Counts the number up smoothly instead of jumping.
function animatePercent(to) {
  const el = document.getElementById("pct"); if (!el) return;
  const from = S.shown;
  const t0 = performance.now(), dur = reduceMotion ? 0 : 900;
  const step = (t) => {
    if (document.getElementById("ring")?.classList.contains("indeterminate")) return;
    const k = dur ? Math.min(1, (t - t0) / dur) : 1;
    const v = Math.round(from + (to - from) * (1 - Math.pow(1 - k, 3)));
    el.textContent = v + "%";
    if (k < 1) requestAnimationFrame(step);
  };
  requestAnimationFrame(step);
  S.shown = to;
}

async function poll() {
  clearTimeout(S.timer);
  const s = await api("/api/setup/progress");
  const ring = document.getElementById("ring"); if (!ring) return;
  const pct = Math.max(1, Math.min(100, Math.round(s.percent || 0)));
  // Download progress belongs to individual files; copy progress is estimated from time.
  // Neither is a truthful percentage of the whole installation.
  const indeterminate = s.state === "downloading" || s.state === "copying";
  ring.classList.toggle("indeterminate", indeterminate);
  ring.style.strokeDashoffset = indeterminate ? "390" : String(534 * (1 - pct / 100));
  if (indeterminate) document.getElementById("pct").textContent = "…";
  else animatePercent(pct);
  document.getElementById("eta").textContent = s.title || "Working";
  document.getElementById("detail").textContent = s.detail || "";
  // Recovery and first-run choices are handled automatically by the runtime.
  const phasePct = s.state === "downloading" ? 8 : s.state === "installing" ? 58 : s.state === "first_boot" ? 93 : s.state === "finishing" ? 97 : pct;
  document.querySelectorAll("#phases li").forEach((li, i, all) => {
    const at = +li.dataset.at, next = i + 1 < all.length ? +all[i + 1].dataset.at : 101;
    li.classList.toggle("done", phasePct >= next || s.state === "ready");
    li.classList.toggle("now", phasePct >= at && phasePct < next && s.state !== "ready");
  });
  const err = document.getElementById("err");
  if (s.state === "failed") {
    err.innerHTML = "";
    const box = document.createElement("div"); box.className = "err"; box.textContent = s.error || "Setup stopped.";
    err.appendChild(box);
    const f = foot(["Try again", async () => { f.remove(); err.innerHTML = ""; await api("/api/setup/begin", { method: "POST", body: JSON.stringify({ runtime: S.runtime, license_accepted: true, retry: true }) }); poll(); }, true],
                   ["Save diagnostic report", async () => { const r = await api("/api/diagnostics/export", { method: "POST" }); box.textContent = r.ok ? "Report saved to " + r.path : "Couldn't save the report."; }]);
    return;
  }
  if (s.state === "ready") { setTimeout(() => go("done"), 700); return; }
  S.timer = setTimeout(poll, 2000);
}

(async () => {
  const s = await api("/api/setup/progress");
  if (s.state && s.state !== "idle" && s.state !== "failed" && s.state !== "ready") { S.accepted = true; go("install"); }
  else go(location.hash === "#done" ? "done" : "welcome");
})();

// Endless animations pause while the window is hidden or in the background: each animated frame
// redraws the whole window on the GPU (#247). One-off ones (a page or tile coming in) always run, or
// the page would stay at their first, invisible frame. Only animations paused here are resumed.
const motionPaused = new Set();
function syncMotion() {
  const still = (document.hidden || !document.hasFocus()) && !document.body.classList.contains("dropping");
  for (const a of document.getAnimations()) {
    if (!a.effect || a.effect.getTiming().iterations !== Infinity) continue;
    if (still && a.playState === "running") { a.pause(); motionPaused.add(a); }
    else if (!still && motionPaused.delete(a)) a.play();
  }
  if (!still) motionPaused.clear();
}
addEventListener("focus", syncMotion); addEventListener("blur", syncMotion);
document.addEventListener("visibilitychange", syncMotion);
setInterval(syncMotion, 2000);   // animations that started since (a new state, a new tile)
syncMotion();
