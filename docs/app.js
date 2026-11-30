(() => {
  const THEMES = [
    { id: 0,  name: "Modern Dark Fluent",   kind: "bar" },
    { id: 1,  name: "Volume2 Classic Bar",  kind: "segs" },
    { id: 2,  name: "Volume2 Vertical Tower", kind: "vert" },
    { id: 3,  name: "Windows 11 Flyout",    kind: "bar" },
    { id: 4,  name: "Windows 10 Metro",     kind: "metro" },
    { id: 5,  name: "Minimal Compact Pill", kind: "pill" },
    { id: 6,  name: "Neon Cyan HUD",        kind: "bar", fixed: "#06B6D4" },
    { id: 7,  name: "Glass Blue",           kind: "bar" },
    { id: 8,  name: "Amber Studio LED",     kind: "segs", fixed: "#F59E0B" },
    { id: 9,  name: "Web3 Cyber Orb",       kind: "orb" },
    { id: 10, name: "Aurora Mesh Glass",    kind: "grad" },
    { id: 11, name: "Spectrum Equalizer",   kind: "eq" },
    { id: 12, name: "Dynamic Island Pill",  kind: "island" },
    { id: 13, name: "Cyberpunk Terminal",   kind: "cyber", fixed: "#F43F5E" },
    { id: 14, name: "Dot Matrix Mono",      kind: "dots", fixed: "#E11D48" },
    { id: 15, name: "Plasma Wave HUD",      kind: "wave" },
    { id: 16, name: "Cyber Radar Dial",     kind: "radar", fixed: "#22D3EE" },
    { id: 17, name: "Synthwave Sunset",     kind: "grad", fixed: "#EC4899" },
    { id: 18, name: "Floating Mini Arc",    kind: "arc" },
    { id: 19, name: "Holo Prism Bar",       kind: "grad" },
    { id: 20, name: "Matrix Rain HUD",      kind: "segs", fixed: "#22C55E" },
    { id: 21, name: "Frosted Light Glass",  kind: "light" },
    { id: 22, name: "Stealth Carbon Blade", kind: "island" },
    { id: 23, name: "8-Bit Pixel Meter",    kind: "segs", fixed: "#FACC15" },
  ];

  const state = {
    themeId: 9, // Default preview highlight: Web3 Cyber Orb
    volume: 68,
    muted: false,
    accent: "#38BDF8",
  };

  let hideOsdTimer = null;

  function roundRect(ctx, x, y, w, h, r) {
    const rad = Math.min(r, w / 2, h / 2);
    ctx.beginPath();
    ctx.moveTo(x + rad, y);
    ctx.arcTo(x + w, y, x + w, y + h, rad);
    ctx.arcTo(x + w, y + h, x, y + h, rad);
    ctx.arcTo(x, y + h, x, y, rad);
    ctx.arcTo(x, y, x + w, y, rad);
    ctx.closePath();
  }

  function drawOsd(ctx, w, h, theme, volPct, muted, accentHex) {
    ctx.clearRect(0, 0, w, h);
    const eff = muted ? 0 : volPct / 100;
    const acc = muted ? "#EF4444" : (theme.fixed || accentHex);
    const pctText = muted ? "MUTE" : `${volPct}%`;

    // Circular / Vertical / Arc silhouettes fit neatly inside preview canvas
    if (theme.kind === "orb" || theme.kind === "radar") {
      const sz = Math.min(w, h) - 10;
      const cx = w / 2;
      const cy = h / 2;
      const r = sz * 0.44;
      ctx.fillStyle = theme.kind === "radar" ? "#071820" : "#101528";
      ctx.beginPath();
      ctx.arc(cx, cy, r, 0, Math.PI * 2);
      ctx.fill();
      ctx.strokeStyle = acc;
      ctx.lineWidth = 1.6;
      ctx.stroke();

      const start = theme.kind === "radar" ? -Math.PI / 2 : Math.PI * 0.75;
      const sweep = theme.kind === "radar" ? Math.PI * 2 : Math.PI * 1.5;
      ctx.lineCap = "round";
      ctx.lineWidth = 6;
      ctx.strokeStyle = "rgba(148,163,184,0.28)";
      ctx.beginPath();
      ctx.arc(cx, cy, r - 9, start, start + sweep);
      ctx.stroke();

      if (eff > 0.01) {
        ctx.strokeStyle = acc;
        ctx.beginPath();
        ctx.arc(cx, cy, r - 9, start, start + sweep * eff);
        ctx.stroke();
      }
      ctx.fillStyle = "#F1F5F9";
      ctx.font = "bold 16px Segoe UI, sans-serif";
      ctx.textAlign = "center";
      ctx.textBaseline = "middle";
      ctx.fillText(pctText, cx, cy - 2);
      return;
    }

    if (theme.kind === "arc") {
      const bw = Math.min(w - 28, 178);
      const bh = Math.min(h - 10, 90);
      const bx = (w - bw) / 2;
      const by = (h - bh) / 2;
      roundRect(ctx, bx, by, bw, bh, 14);
      ctx.fillStyle = "#0E1424";
      ctx.fill();
      ctx.strokeStyle = "#818CF8";
      ctx.lineWidth = 1.4;
      ctx.stroke();

      const ar = Math.min(bw * 0.34, bh * 0.62);
      const cx = w / 2;
      const cy = by + bh * 0.66;
      ctx.lineCap = "round";
      ctx.lineWidth = 6;
      ctx.strokeStyle = "rgba(255,255,255,0.2)";
      ctx.beginPath();
      ctx.arc(cx, cy, ar, Math.PI, Math.PI * 2);
      ctx.stroke();
      if (eff > 0.01) {
        ctx.strokeStyle = acc;
        ctx.beginPath();
        ctx.arc(cx, cy, ar, Math.PI, Math.PI + Math.PI * eff);
        ctx.stroke();
      }
      ctx.fillStyle = "#F1F5F9";
      ctx.font = "bold 14px Segoe UI, sans-serif";
      ctx.textAlign = "center";
      ctx.fillText(pctText, cx, cy + 12);
      return;
    }

    if (theme.kind === "vert") {
      const bw = 46;
      const bh = h - 10;
      const bx = (w - bw) / 2;
      const by = 5;
      roundRect(ctx, bx, by, bw, bh, 10);
      ctx.fillStyle = "#0E1422";
      ctx.fill();
      ctx.strokeStyle = "rgba(255,255,255,0.25)";
      ctx.stroke();

      ctx.fillStyle = acc;
      ctx.font = "bold 10px Segoe UI, sans-serif";
      ctx.textAlign = "center";
      ctx.fillText(pctText, w / 2, by + 14);

      const trH = bh - 28;
      roundRect(ctx, w / 2 - 4, by + 20, 8, trH, 4);
      ctx.fillStyle = "rgba(255,255,255,0.2)";
      ctx.fill();
      if (eff > 0.01) {
        const fh = Math.max(8, trH * eff);
        roundRect(ctx, w / 2 - 4, by + 20 + (trH - fh), 8, fh, 4);
        ctx.fillStyle = acc;
        ctx.fill();
      }
      return;
    }

    // Horizontal Cards
    const padX = 12;
    const isLight = theme.kind === "light";
    const isSlim = theme.kind === "pill" || theme.kind === "island";
    const bh = isSlim ? Math.min(48, h - 18) : Math.min(72, h - 14);
    const bw = w - 20;
    const bx = 10;
    const by = (h - bh) / 2;
    const rad = theme.kind === "metro" ? 2 : isSlim ? bh / 2 : 12;

    roundRect(ctx, bx, by, bw, bh, rad);
    if (isLight) {
      ctx.fillStyle = "#E9EFF9";
    } else if (theme.kind === "island") {
      ctx.fillStyle = "#06080D";
    } else if (theme.kind === "grad") {
      const g = ctx.createLinearGradient(bx, by, bx + bw, by);
      g.addColorStop(0, "#0F172A");
      g.addColorStop(1, "#22143A");
      ctx.fillStyle = g;
    } else {
      ctx.fillStyle = "#101624";
    }
    ctx.fill();
    ctx.strokeStyle = isLight ? "#FFFFFF" : acc;
    ctx.globalAlpha = isLight ? 0.9 : 0.7;
    ctx.lineWidth = 1.4;
    ctx.stroke();
    ctx.globalAlpha = 1;

    if (isSlim) {
      const trW = bw - 68;
      roundRect(ctx, bx + 14, by + bh / 2 - 4, trW, 8, 4);
      ctx.fillStyle = "rgba(255,255,255,0.22)";
      ctx.fill();
      if (eff > 0.01) {
        roundRect(ctx, bx + 14, by + bh / 2 - 4, Math.max(8, trW * eff), 8, 4);
        ctx.fillStyle = acc;
        ctx.fill();
      }
      ctx.fillStyle = acc;
      ctx.font = "bold 12px Segoe UI, sans-serif";
      ctx.textAlign = "right";
      ctx.textBaseline = "middle";
      ctx.fillText(pctText, bx + bw - 12, by + bh / 2);
      return;
    }

    // Header row
    ctx.fillStyle = isLight ? "#0F172A" : "#F1F5F9";
    ctx.font = "bold 11px Segoe UI, sans-serif";
    ctx.textAlign = "left";
    ctx.textBaseline = "top";
    ctx.fillText("Master Volume", bx + padX, by + 12);

    ctx.fillStyle = acc;
    ctx.font = "bold 13px Segoe UI, sans-serif";
    ctx.textAlign = "right";
    ctx.fillText(pctText, bx + bw - padX, by + 10);

    const barX = bx + padX;
    const barW = bw - padX * 2;
    const barY = by + bh - 22;

    if (theme.kind === "eq" || theme.kind === "wave") {
      const cols = theme.kind === "wave" ? 16 : 12;
      const gap = 3;
      const cw = (barW - gap * (cols - 1)) / cols;
      const onCols = Math.round(eff * cols);
      for (let i = 0; i < cols; i++) {
        const ratio = theme.kind === "wave"
          ? 0.35 + 0.65 * Math.abs(Math.sin(i * 0.55 + 0.6))
          : 0.28 + 0.72 * ((i + 1) / cols);
        const ch = 22 * ratio;
        ctx.fillStyle = i < onCols ? acc : "rgba(255,255,255,0.2)";
        roundRect(ctx, barX + i * (cw + gap), by + bh - 12 - ch, cw, ch, 2);
        ctx.fill();
      }
    } else if (theme.kind === "dots") {
      const cols = 16;
      const onCols = Math.round(eff * cols);
      const step = barW / cols;
      for (let c = 0; c < cols; c++) {
        for (let r = 0; r < 3; r++) {
          ctx.fillStyle = c < onCols ? (c === onCols - 1 ? acc : "#F8FAFC") : "rgba(255,255,255,0.2)";
          ctx.beginPath();
          ctx.arc(barX + c * step + 4, barY - 6 + r * 7, 2.3, 0, Math.PI * 2);
          ctx.fill();
        }
      }
    } else if (theme.kind === "segs" || theme.kind === "cyber") {
      const segs = 16;
      const gap = 2.5;
      const sw = (barW - gap * (segs - 1)) / segs;
      const on = Math.round(eff * segs);
      for (let i = 0; i < segs; i++) {
        ctx.fillStyle = i < on ? acc : (isLight ? "rgba(15,23,42,0.18)" : "rgba(255,255,255,0.2)");
        ctx.fillRect(barX + i * (sw + gap), barY, sw, 10);
      }
    } else {
      roundRect(ctx, barX, barY, barW, 9, theme.kind === "metro" ? 1 : 4.5);
      ctx.fillStyle = isLight ? "rgba(15,23,42,0.18)" : "rgba(255,255,255,0.2)";
      ctx.fill();
      if (eff > 0.01) {
        roundRect(ctx, barX, barY, Math.max(9, barW * eff), 9, theme.kind === "metro" ? 1 : 4.5);
        ctx.fillStyle = acc;
        ctx.fill();
      }
    }
  }

  function renderGallery() {
    const grid = document.getElementById("gallery-grid");
    if (!grid) return;
    grid.innerHTML = "";
    THEMES.forEach((t) => {
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "gallery-card" + (state.themeId === t.id ? " selected" : "");
      const cv = document.createElement("canvas");
      cv.width = 240;
      cv.height = 104;
      drawOsd(cv.getContext("2d"), cv.width, cv.height, t, state.volume, state.muted, state.accent);

      const foot = document.createElement("div");
      foot.className = "gallery-card-foot";
      const nm = document.createElement("span");
      nm.textContent = t.name;
      foot.appendChild(nm);
      if (state.themeId === t.id) {
        const pill = document.createElement("span");
        pill.className = "active-pill";
        pill.textContent = "ACTIVE";
        foot.appendChild(pill);
      }

      btn.appendChild(cv);
      btn.appendChild(foot);
      btn.addEventListener("click", () => {
        state.themeId = t.id;
        renderGallery();
        popLiveOsd();
      });
      grid.appendChild(btn);
    });
  }

  function popLiveOsd() {
    const wrap = document.getElementById("live-osd-popup");
    const cv = document.getElementById("live-osd-canvas");
    if (!wrap || !cv) return;
    const theme = THEMES.find((x) => x.id === state.themeId) || THEMES[0];
    drawOsd(cv.getContext("2d"), cv.width, cv.height, theme, state.volume, state.muted, state.accent);
    wrap.hidden = false;
    wrap.style.opacity = "1";
    clearTimeout(hideOsdTimer);
    hideOsdTimer = setTimeout(() => {
      wrap.style.opacity = "0";
      setTimeout(() => {
        wrap.hidden = true;
      }, 180);
    }, 1500);
  }

  function syncVolumeUI(vol, muted) {
    state.volume = Math.max(0, Math.min(100, vol));
    state.muted = muted;
    const txt = state.muted ? "MUTE" : `${state.volume}%`;
    const mVol = document.getElementById("sim-master-vol");
    const gVol = document.getElementById("gallery-vol");
    if (mVol) mVol.value = state.volume;
    if (gVol) gVol.value = state.volume;
    const mPct = document.getElementById("sim-master-pct");
    const gLbl = document.getElementById("gallery-vol-lbl");
    const dTxt = document.getElementById("desk-vol-txt");
    const tTray = document.getElementById("taskbar-vol-tray");
    if (mPct) mPct.textContent = txt;
    if (gLbl) gLbl.textContent = `${state.volume}%`;
    if (dTxt) dTxt.textContent = txt;
    if (tTray) tTray.textContent = state.muted ? "🔇 MUTE" : `🔊 ${state.volume}%`;
    const mBtn = document.getElementById("sim-master-mute");
    const gBtn = document.getElementById("gallery-mute-btn");
    if (mBtn) mBtn.textContent = state.muted ? "Unmute" : "Mute";
    if (gBtn) gBtn.textContent = state.muted ? "Unmute" : "Mute";
    renderGallery();
  }

  // Sidebar tab switching
  document.querySelectorAll(".side-tab").forEach((btn) => {
    btn.addEventListener("click", () => {
      const target = btn.getAttribute("data-tab");
      document.querySelectorAll(".side-tab").forEach((b) => b.classList.remove("active"));
      document.querySelectorAll(".tab-panel").forEach((p) => p.classList.remove("active"));
      btn.classList.add("active");
      const panel = document.querySelector(`.tab-panel[data-panel="${target}"]`);
      if (panel) panel.classList.add("active");
    });
  });

  // Sliders & Buttons
  document.getElementById("sim-master-vol")?.addEventListener("input", (e) => {
    syncVolumeUI(Number(e.target.value), false);
    popLiveOsd();
  });
  document.getElementById("gallery-vol")?.addEventListener("input", (e) => {
    syncVolumeUI(Number(e.target.value), state.muted);
  });
  document.getElementById("sim-master-mute")?.addEventListener("click", () => {
    syncVolumeUI(state.volume, !state.muted);
    popLiveOsd();
  });
  document.getElementById("gallery-mute-btn")?.addEventListener("click", () => {
    syncVolumeUI(state.volume, !state.muted);
    popLiveOsd();
  });
  document.getElementById("sim-pop-osd")?.addEventListener("click", popLiveOsd);

  // Accent swatches
  document.querySelectorAll(".accent-dot").forEach((dot) => {
    dot.addEventListener("click", () => {
      document.querySelectorAll(".accent-dot").forEach((d) => d.classList.remove("active"));
      dot.classList.add("active");
      state.accent = dot.getAttribute("data-rgb") || "#38BDF8";
      renderGallery();
      popLiveOsd();
    });
  });

  // Scroll Playground
  const mockZone = document.getElementById("mock-zone");
  const mockScreen = document.getElementById("mock-screen");
  mockZone?.addEventListener("wheel", (e) => {
    e.preventDefault();
    const step = e.deltaY < 0 ? 4 : -4;
    syncVolumeUI(state.volume + step, false);
    popLiveOsd();
  }, { passive: false });

  document.querySelectorAll(".sim-edge-btn").forEach((b) => {
    b.addEventListener("click", () => {
      const edge = b.getAttribute("data-sim-edge") || "bottom";
      document.querySelectorAll(".sim-edge-btn").forEach((x) => x.classList.remove("active"));
      b.classList.add("active");
      if (mockScreen) {
        mockScreen.className = `mock-screen edge-${edge}`;
      }
    });
  });

  document.getElementById("sim-vol-up")?.addEventListener("click", () => {
    syncVolumeUI(state.volume + 6, false);
    popLiveOsd();
  });
  document.getElementById("sim-vol-down")?.addEventListener("click", () => {
    syncVolumeUI(state.volume - 6, false);
    popLiveOsd();
  });

  // Fetch latest GitHub Release tag cleanly without breaking static SEO links
  fetch("https://api.github.com/repos/arman-khan-bd/volume-3/releases/latest")
    .then((r) => (r.ok ? r.json() : null))
    .then((rel) => {
      if (!rel || !rel.tag_name) return;
      const tag = rel.tag_name;
      const ver = tag.replace(/^v/, "");
      const badge = document.getElementById("version-badge");
      if (badge) badge.textContent = `${tag} • Pure C++20 Win32 • 2–4 MB RAM`;
      const setupUrl = `https://github.com/arman-khan-bd/volume-3/releases/download/${tag}/Volume.3_${ver}_x64-setup.exe`;
      const portUrl = `https://github.com/arman-khan-bd/volume-3/releases/download/${tag}/Volume-3-portable-x64.exe`;
      const zipUrl = `https://github.com/arman-khan-bd/volume-3/releases/download/${tag}/Volume.3_${ver}_x64_portable.zip`;
      const sumsUrl = `https://github.com/arman-khan-bd/volume-3/releases/download/${tag}/SHA256SUMS.txt`;
      ["btn-download-setup", "dl-card-setup"].forEach((id) => {
        const el = document.getElementById(id);
        if (el) el.href = setupUrl;
      });
      ["btn-download-portable", "dl-card-portable"].forEach((id) => {
        const el = document.getElementById(id);
        if (el) el.href = portUrl;
      });
      const z = document.getElementById("dl-card-zip");
      const s = document.getElementById("dl-card-sums");
      if (z) z.href = zipUrl;
      if (s) s.href = sumsUrl;
    })
    .catch(() => {});

  renderGallery();
})();
