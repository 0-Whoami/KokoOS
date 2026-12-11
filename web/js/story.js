/**
 * @file web/js/story.js
 * @brief Minimalist 5-scene environmental choreography for KokoOS.
 *
 * Drives the inertia-damped scroll camera (`0.0 .. 4.0`), optical ripple surface,
 * tactile physics pebbles, edge-to-edge boot horizon scrubber, lock-free signal flow,
 * and Quick-Start drawer without hijacking native scroll.
 */

import { initThemeToggle } from "./theme.js";
import { initPhysicsCore } from "./physics-core.js";
import { initDrawer, copyText } from "./drawer.js";

/** @brief Compile-time configuration metadata for the 4 tactile shards in Scene 1. */
const SHARD_DEFS = Object.freeze([
  { key: "MAX_DYNAMIC_TASKS", onVal: "4", offVal: "0" },
  { key: "MAX_FILES", onVal: "16", offVal: "0" },
  { key: "HAS_MPU", onVal: "1", offVal: "0" },
  { key: "ENABLE_PRINTF_64", onVal: "1", offVal: "0" },
]);

/** @brief Four deterministic milestones along the Scene 2 boot horizon. */
const BOOT_MILESTONES = Object.freeze([
  {
    progress: 0,
    caption: "Silicon wakes, clears static pools, and brings up clocks and SysTick.",
    tag: ".init_1",
    file: "init/main.c · sys/init.h",
    code: `static int board_clock_init(void) {
    /* Configure SysTick at TICK_HZ and NVIC priorities */
    return 0;
}
INIT_ARCH(board_clock_init);`,
  },
  {
    progress: 1 / 3,
    caption: "Drivers initialize hardware and register static device records with zero heap.",
    tag: ".devices",
    file: "drivers/tty.c · sys/device.h",
    code: `DEVICE_DEFINE_SIMPLE("tty0", tty_read, tty_write);
INIT_DRIVER(tty_hw_init);`,
  },
  {
    progress: 2 / 3,
    caption: "Apps expose exact static control blocks and stacks packed by the linker.",
    tag: ".apps",
    file: "usr/include/sys/app.h",
    code: `APP_DEFINE("watch_ui", ui_main,
           APP_ROLE_DAEMON | APP_ROLE_APP,
           /*priority=*/2, /*stack_bytes=*/2048);`,
  },
  {
    progress: 1,
    caption: "Static daemon tasks launch and the preemptive scheduler strikes its first tick.",
    tag: "sched_start()",
    file: "init/main.c",
    code: `for (const app_entry_t *e = __start_apps; e < __stop_apps; ++e) {
    if (e->roles & (APP_ROLE_DAEMON | APP_ROLE_ONESHOT))
        sched_task_create_static(e->tcb, e->stack, e->stack_size,
                                 boot_entry_runner, (void *)e, e->priority);
}
sched_start();`,
  },
]);

/** @brief Optional zero-copy IPC previews for Scene 3 ("Peek C23 / C++23"). */
const FLOW_SNIPPETS = Object.freeze({
  c23: `#include <sys/ipc.h>

MSG_CHANNEL_DEFINE(sensor_bus, imu_sample_t, 16);
static sensor_bus bus = MSG_CHANNEL_INIT;

/* Producer */
msg_try_send(&bus, sample);

/* Consumer */
imu_sample_t out;
if (msg_try_recv(&bus, &out) == 0) { /* zero-lock */ }`,
  cpp23: `#include <sys/app.hpp>

static os::SpscQueue<imu_sample_t, 16> bus;
static os::EventFlags ready;

// Producer
if (bus.push(sample)) ready.set(1u);

// Consumer
imu_sample_t out;
if (bus.pop(out)) { /* deterministic */ }`,
});

/** @brief SVG path markup for Play and Pause icons in Scene 2 Auto-Play. */
const PLAY_PATH =
  "m5 2v11h1v-1h1v-1h1v-1h1v-1h1v-1h1v-1h-1v-1h-1v-1h-1v-1h-1v-1h-1v-1h-1v-1z";
const PAUSE_MARKUP =
  '<rect x="5" y="2" width="2" height="12" fill="currentColor"/><rect x="9" y="2" width="2" height="12" fill="currentColor"/>';

/**
 * @brief Safely invoke a method on the physics core controller if present.
 * @param {object | null | undefined} core Physics controller instance.
 * @param {string} method Method name.
 * @param {...unknown} args Arguments forwarded to the method.
 */
function callCore(core, method, ...args) {
  if (core && typeof core[method] === "function") {
    core[method](...args);
  }
}

/**
 * @brief Clamp a numeric value to `[min, max]`.
 * @param {number} value Input number.
 * @param {number} min Minimum bound.
 * @param {number} max Maximum bound.
 * @return {number} Clamped value.
 */
function clamp(value, min, max) {
  return Math.max(min, Math.min(max, value));
}

/**
 * @brief Normalize pointer coordinates to `[0, 1]` relative to the canvas viewport.
 * @param {PointerEvent | MouseEvent} event Pointer event.
 * @param {HTMLElement | null} canvasEl Full-viewport canvas element.
 * @return {{ nx: number, ny: number }} Normalized `[0, 1]` coordinates.
 */
function getNormalizedPoint(event, canvasEl) {
  const rect = canvasEl ? canvasEl.getBoundingClientRect() : null;
  const width = rect && rect.width > 0 ? rect.width : window.innerWidth || 1;
  const height = rect && rect.height > 0 ? rect.height : window.innerHeight || 1;
  const left = rect ? rect.left : 0;
  const top = rect ? rect.top : 0;

  return {
    nx: clamp((event.clientX - left) / width, 0, 1),
    ny: clamp((event.clientY - top) / height, 0, 1),
  };
}

/**
 * @brief Toggle an expandable frosted-glass inspect sheet cleanly.
 * @param {HTMLButtonElement | null} buttonEl Trigger pill button.
 * @param {HTMLElement | null} sheetEl Target sheet container.
 * @param {() => void} [onOpen] Optional callback invoked when expanding.
 */
function bindSheetToggle(buttonEl, sheetEl, onOpen) {
  if (!buttonEl || !sheetEl) {
    return;
  }

  buttonEl.addEventListener("click", () => {
    const nextOpen = sheetEl.hidden;
    sheetEl.hidden = !nextOpen;
    buttonEl.setAttribute("aria-expanded", String(nextOpen));
    if (nextOpen && typeof onOpen === "function") {
      onOpen();
    }
  });
}

/**
 * @brief Initialize mobile hamburger navigation drawer behavior.
 * @return {() => void} Callback to close the mobile drawer.
 */
function initMobileMenu() {
  const menuBtn = document.getElementById("mobile-menu-btn");
  const drawer = document.getElementById("mobile-drawer");
  if (!menuBtn || !drawer) {
    return () => {};
  }

  const setOpen = (open) => {
    drawer.dataset.open = String(open);
    drawer.setAttribute("aria-hidden", String(!open));
    menuBtn.setAttribute("aria-expanded", String(open));
  };

  menuBtn.addEventListener("click", () => {
    setOpen(drawer.dataset.open !== "true");
  });

  drawer.querySelectorAll("a, button").forEach((el) => {
    el.addEventListener("click", () => setOpen(false));
  });

  document.addEventListener("keydown", (event) => {
    if (event.key === "Escape" && drawer.dataset.open === "true") {
      setOpen(false);
    }
  });

  return () => setOpen(false);
}

/**
 * @brief Reflect page scroll position onto `<body>` for minimal header blur.
 */
function initHeaderScrollState() {
  const sync = () => {
    document.body.dataset.scrolled = window.scrollY > 24 ? "true" : "false";
  };
  window.addEventListener("scroll", sync, { passive: true });
  sync();
}

/**
 * @brief Initialize continuous critically-damped inertia camera across the 5 scenes.
 *
 * Maps native `window.scrollY` to `targetProgress` (`0.0 .. 4.0`) without locking or
 * hijacking scroll, drives `physicsCore.setSceneProgress(smoothProgress)`, updates the
 * whisper-minimal 5-dot horizon rail, and supports keyboard Up/Down scene gliding.
 *
 * @param {object} physicsCore Physics simulation controller.
 */
function initInertiaCamera(physicsCore) {
  const scenes = Array.from(document.querySelectorAll("[data-scene]"));
  const railDots = Array.from(document.querySelectorAll("[data-scene-target]"));
  if (scenes.length === 0) {
    return;
  }

  const motionQuery = window.matchMedia("(prefers-reduced-motion: reduce)");
  let reducedMotion = motionQuery.matches;
  let sceneTops = [];
  let targetProgress = 0;
  let smoothProgress = 0;
  let progressVel = 0;
  let activeSceneIdx = -1;
  let rafId = 0;
  let lastTs = 0;

  const measureScenes = () => {
    sceneTops = scenes.map((el) => el.offsetTop);
  };

  const computeTargetProgress = () => {
    if (sceneTops.length < 2) {
      return 0;
    }
    const y = window.scrollY;
    if (y <= sceneTops[0]) {
      return 0;
    }
    const lastIdx = sceneTops.length - 1;
    if (y >= sceneTops[lastIdx]) {
      return lastIdx;
    }
    for (let i = 0; i < lastIdx; i += 1) {
      const start = sceneTops[i];
      const end = sceneTops[i + 1];
      if (y >= start && y <= end) {
        const span = Math.max(1, end - start);
        return i + (y - start) / span;
      }
    }
    return 0;
  };

  const applyCamera = (progress) => {
    callCore(physicsCore, "setSceneProgress", progress);

    const nearest = clamp(Math.round(progress), 0, scenes.length - 1);
    if (nearest !== activeSceneIdx) {
      activeSceneIdx = nearest;
      railDots.forEach((dot) => {
        const idx = Number(dot.dataset.sceneTarget);
        const isCurrent = idx === nearest;
        dot.classList.toggle("is-active", isCurrent);
        if (isCurrent) {
          dot.setAttribute("aria-current", "true");
        } else {
          dot.removeAttribute("aria-current");
        }
      });
    }

    for (let i = 0; i < scenes.length; i += 1) {
      const dist = clamp(progress - i, -1.25, 1.25);
      const focus = clamp(1 - Math.abs(dist) * 0.85, 0, 1);
      scenes[i].style.setProperty("--scene-dist", dist.toFixed(4));
      scenes[i].style.setProperty("--scene-focus", focus.toFixed(4));
    }
  };

  const stepCamera = (ts) => {
    if (!lastTs) {
      lastTs = ts;
    }
    const dt = Math.min(0.05, Math.max(0.001, (ts - lastTs) * 0.001));
    lastTs = ts;

    if (reducedMotion) {
      smoothProgress = targetProgress;
      progressVel = 0;
      applyCamera(smoothProgress);
      rafId = 0;
      return;
    }

    /* Critically-damped spring chasing targetProgress */
    const omega = 10.5;
    const diff = smoothProgress - targetProgress;
    const accel = -omega * omega * diff - 2 * omega * progressVel;
    progressVel += accel * dt;
    smoothProgress += progressVel * dt;

    if (Math.abs(smoothProgress - targetProgress) < 0.0005 && Math.abs(progressVel) < 0.001) {
      smoothProgress = targetProgress;
      progressVel = 0;
      applyCamera(smoothProgress);
      rafId = 0;
      return;
    }

    applyCamera(smoothProgress);
    rafId = window.requestAnimationFrame(stepCamera);
  };

  const scheduleCamera = () => {
    targetProgress = computeTargetProgress();
    if (reducedMotion) {
      smoothProgress = targetProgress;
      applyCamera(smoothProgress);
      return;
    }
    if (!rafId) {
      lastTs = 0;
      rafId = window.requestAnimationFrame(stepCamera);
    }
  };

  const scrollToScene = (index) => {
    const safeIdx = clamp(index, 0, scenes.length - 1);
    const target = scenes[safeIdx];
    if (target) {
      window.scrollTo({
        top: target.offsetTop,
        behavior: reducedMotion ? "auto" : "smooth",
      });
    }
  };

  railDots.forEach((dot) => {
    dot.addEventListener("click", () => {
      const idx = Number(dot.dataset.sceneTarget);
      if (Number.isFinite(idx)) {
        scrollToScene(idx);
      }
    });
  });

  document.addEventListener("keydown", (event) => {
    if (event.defaultPrevented || event.metaKey || event.ctrlKey || event.altKey) {
      return;
    }
    const tag = event.target instanceof HTMLElement ? event.target.tagName : "";
    if (tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT") {
      return;
    }
    const drawerEl = document.getElementById("quickstart-drawer");
    const drawerOpen = drawerEl ? drawerEl.dataset.open === "true" : false;
    if (drawerOpen) {
      return;
    }

    const baseScene = Math.round(targetProgress);
    if (event.key === "ArrowDown" || event.key === "PageDown") {
      event.preventDefault();
      scrollToScene(baseScene + 1);
    } else if (event.key === "ArrowUp" || event.key === "PageUp") {
      event.preventDefault();
      scrollToScene(baseScene - 1);
    }
  });

  if (typeof ResizeObserver === "function") {
    const ro = new ResizeObserver(() => {
      measureScenes();
      scheduleCamera();
    });
    scenes.forEach((el) => ro.observe(el));
  }

  window.addEventListener("resize", () => {
    measureScenes();
    scheduleCamera();
  }, { passive: true });

  window.addEventListener("scroll", scheduleCamera, { passive: true });

  if (typeof motionQuery.addEventListener === "function") {
    motionQuery.addEventListener("change", (e) => {
      reducedMotion = e.matches;
      scheduleCamera();
    });
  }

  measureScenes();
  targetProgress = computeTargetProgress();
  smoothProgress = targetProgress;
  applyCamera(smoothProgress);
}

/**
 * @brief Initialize Scene 0 ("Awaken"): full-viewport optical ripple & Koko micro-reaction.
 * @param {object} physicsCore Physics simulation controller.
 * @param {HTMLElement | null} canvasEl Physics canvas element.
 */
function initScene0Awaken(physicsCore, canvasEl) {
  const sceneEl = document.getElementById("scene-0");
  const mascotEl = document.getElementById("koko-mascot");
  const hintEl = document.getElementById("scene-0-hint");
  if (!sceneEl) {
    return;
  }

  let reactionTimer = 0;

  const pulseMascot = () => {
    if (!mascotEl) {
      return;
    }
    mascotEl.classList.remove("is-rippling");
    void mascotEl.offsetWidth;
    mascotEl.classList.add("is-rippling");
    if (reactionTimer) {
      window.clearTimeout(reactionTimer);
    }
    reactionTimer = window.setTimeout(() => {
      mascotEl.classList.remove("is-rippling");
    }, 520);
  };

  sceneEl.addEventListener("pointerdown", (event) => {
    const target = event.target instanceof HTMLElement ? event.target : null;
    if (target && target.closest("a")) {
      return;
    }
    const { nx, ny } = getNormalizedPoint(event, canvasEl);
    callCore(physicsCore, "triggerRipple", nx, ny, 1.0);
    pulseMascot();
    if (hintEl) {
      hintEl.dataset.interacted = "true";
    }
  });
}

/**
 * @brief Initialize Scene 1 ("Shed Weight"): tactile flickable frosted-glass pebbles.
 * @param {object} physicsCore Physics simulation controller.
 * @param {HTMLElement | null} canvasEl Physics canvas element.
 */
function initScene1Pebbles(physicsCore, canvasEl) {
  const sceneEl = document.getElementById("scene-1");
  const fieldEl = document.getElementById("pebble-field");
  const pebbleEls = Array.from(document.querySelectorAll("[data-pebble-key]"));
  const statusEl = document.getElementById("shed-status");
  const restoreBtn = document.getElementById("shed-restore");
  const inspectBtn = document.getElementById("shed-inspect-btn");
  const inspectSheet = document.getElementById("shed-inspect-sheet");
  const configCodeEl = document.getElementById("shed-config-code");
  const makeCmdEl = document.getElementById("shed-make-cmd");

  if (!sceneEl || !fieldEl || pebbleEls.length === 0) {
    return;
  }

  const reducedMotion = window.matchMedia("(prefers-reduced-motion: reduce)").matches;

  const states = pebbleEls.map((el, idx) => ({
    el,
    key: el.dataset.pebbleKey || "",
    idx,
    shed: false,
    dragging: false,
    dragX: 0,
    dragY: 0,
    rx: 0,
    ry: 0,
    phase: idx * 1.45,
    ignoreClickUntil: 0,
  }));

  let pointerClientX = -9999;
  let pointerClientY = -9999;
  let fieldHovered = false;
  let sceneVisible = false;
  let animRaf = 0;

  const syncTelemetry = () => {
    const activeCount = states.filter((s) => !s.shed).length;
    callCore(physicsCore, "setMassRatio", activeCount / states.length);

    if (statusEl) {
      if (activeCount === 0) {
        statusEl.textContent = "Pure core · 0 B unused";
        statusEl.dataset.pure = "true";
      } else {
        statusEl.textContent =
          activeCount === 1 ? "1 layer active" : `${activeCount} layers active`;
        statusEl.dataset.pure = "false";
      }
    }

    if (restoreBtn) {
      restoreBtn.hidden = activeCount === states.length;
    }

    if (configCodeEl && makeCmdEl) {
      const lines = [];
      const overrides = [];
      states.forEach((s) => {
        const def = SHARD_DEFS.find((d) => d.key === s.key);
        if (!def) {
          return;
        }
        const val = s.shed ? def.offVal : def.onVal;
        lines.push(`#define ${def.key.padEnd(18, " ")} ${val}`);
        if (s.shed) {
          overrides.push(`${def.key}=0`);
        }
      });
      configCodeEl.textContent = lines.join("\n");
      makeCmdEl.textContent =
        overrides.length > 0 ? `make run ${overrides.join(" ")}` : "make run";
    }
  };

  const shedPebble = (state, vx, vy, clientX, clientY) => {
    if (state.shed) {
      return;
    }
    state.shed = true;
    state.dragging = false;
    state.el.classList.remove("is-dragging");

    /* Compute launch vector: use flick direction or radial outward push */
    let dirX = vx;
    let dirY = vy;
    const speed = Math.hypot(dirX, dirY);
    if (speed < 0.15) {
      const fRect = fieldEl.getBoundingClientRect();
      const pRect = state.el.getBoundingClientRect();
      dirX = pRect.left + pRect.width * 0.5 - (fRect.left + fRect.width * 0.5);
      dirY = pRect.top + pRect.height * 0.5 - (fRect.top + fRect.height * 0.5);
    }
    const norm = Math.hypot(dirX, dirY) || 1;
    const launchDist = 170;
    const targetX = state.dragX + (dirX / norm) * launchDist;
    const targetY = state.dragY + (dirY / norm) * launchDist;

    state.el.style.setProperty("--fx", `${targetX.toFixed(1)}px`);
    state.el.style.setProperty("--fy", `${targetY.toFixed(1)}px`);
    state.el.style.setProperty("--rot", `${clamp((dirX / norm) * 18, -20, 20).toFixed(1)}deg`);
    state.el.style.setProperty("--scale", "0.55");
    state.el.dataset.shed = "true";
    state.el.disabled = true;

    const pt = getNormalizedPoint({ clientX, clientY }, canvasEl);
    callCore(physicsCore, "triggerRipple", pt.nx, pt.ny, 0.95);
    syncTelemetry();
  };

  const restoreAll = () => {
    states.forEach((s) => {
      s.shed = false;
      s.dragging = false;
      s.dragX = 0;
      s.dragY = 0;
      s.el.dataset.shed = "false";
      s.el.disabled = false;
      s.el.style.setProperty("--fx", "0px");
      s.el.style.setProperty("--fy", "0px");
      s.el.style.setProperty("--rot", "0deg");
      s.el.style.setProperty("--scale", "1");
    });
    callCore(physicsCore, "triggerRipple", 0.5, 0.5, 0.55);
    syncTelemetry();
  };

  /* Bind drag/flick and click interactions per pebble */
  states.forEach((state) => {
    let startX = 0;
    let startY = 0;
    let lastX = 0;
    let lastY = 0;
    let lastTime = 0;
    let vx = 0;
    let vy = 0;
    let moved = false;
    let activePointerId = -1;

    state.el.addEventListener("pointerdown", (event) => {
      if (state.shed || event.button > 0) {
        return;
      }
      activePointerId = event.pointerId;
      state.dragging = true;
      state.el.classList.add("is-dragging");
      state.el.setPointerCapture(event.pointerId);

      startX = event.clientX;
      startY = event.clientY;
      lastX = event.clientX;
      lastY = event.clientY;
      lastTime = performance.now();
      vx = 0;
      vy = 0;
      moved = false;
    });

    state.el.addEventListener("pointermove", (event) => {
      if (!state.dragging || event.pointerId !== activePointerId) {
        return;
      }
      const now = performance.now();
      const dt = Math.max(4, now - lastTime);
      vx = (event.clientX - lastX) / dt;
      vy = (event.clientY - lastY) / dt;
      lastX = event.clientX;
      lastY = event.clientY;
      lastTime = now;

      state.dragX = event.clientX - startX;
      state.dragY = event.clientY - startY;
      if (Math.hypot(state.dragX, state.dragY) > 6) {
        moved = true;
      }

      state.el.style.setProperty("--fx", `${state.dragX.toFixed(1)}px`);
      state.el.style.setProperty("--fy", `${state.dragY.toFixed(1)}px`);
      state.el.style.setProperty("--rot", `${clamp(state.dragX * 0.08, -14, 14).toFixed(1)}deg`);
      state.el.style.setProperty("--scale", "1.04");
    });

    const releasePointer = (event) => {
      if (!state.dragging || event.pointerId !== activePointerId) {
        return;
      }
      state.dragging = false;
      state.el.classList.remove("is-dragging");
      if (state.el.hasPointerCapture(event.pointerId)) {
        state.el.releasePointerCapture(event.pointerId);
      }

      const dist = Math.hypot(state.dragX, state.dragY);
      const speed = Math.hypot(vx, vy);
      state.ignoreClickUntil = performance.now() + 260;

      if (!moved || dist > 26 || speed > 0.35) {
        shedPebble(state, vx, vy, event.clientX, event.clientY);
      } else {
        /* Gentle spring back into orbit */
        state.dragX = 0;
        state.dragY = 0;
        state.el.style.setProperty("--fx", "0px");
        state.el.style.setProperty("--fy", "0px");
        state.el.style.setProperty("--rot", "0deg");
        state.el.style.setProperty("--scale", "1");
      }
    };

    state.el.addEventListener("pointerup", releasePointer);
    state.el.addEventListener("pointercancel", releasePointer);

    /* Keyboard activation (Enter / Space) */
    state.el.addEventListener("click", (event) => {
      if (performance.now() < state.ignoreClickUntil) {
        return;
      }
      if (event.detail === 0) {
        const rect = state.el.getBoundingClientRect();
        shedPebble(
          state,
          0,
          0,
          rect.left + rect.width * 0.5,
          rect.top + rect.height * 0.5,
        );
      }
    });
  });

  fieldEl.addEventListener("pointermove", (event) => {
    pointerClientX = event.clientX;
    pointerClientY = event.clientY;
    fieldHovered = true;
  }, { passive: true });

  fieldEl.addEventListener("pointerleave", () => {
    fieldHovered = false;
  });

  const stepAmbientFloat = (ts) => {
    if (!sceneVisible || reducedMotion) {
      animRaf = 0;
      return;
    }

    const t = ts * 0.001;
    for (let i = 0; i < states.length; i += 1) {
      const s = states[i];
      if (s.shed || s.dragging) {
        continue;
      }

      const bobX = Math.sin(t * 0.9 + s.phase) * 7;
      const bobY = Math.cos(t * 1.15 + s.phase * 1.3) * 8;

      let repX = 0;
      let repY = 0;
      if (fieldHovered) {
        const r = s.el.getBoundingClientRect();
        const cx = r.left + r.width * 0.5;
        const cy = r.top + r.height * 0.5;
        const dx = cx - pointerClientX;
        const dy = cy - pointerClientY;
        const d = Math.hypot(dx, dy);
        if (d > 1 && d < 180) {
          const push = ((180 - d) / 180) * 18;
          repX = (dx / d) * push;
          repY = (dy / d) * push;
        }
      }

      s.rx += (bobX + repX - s.rx) * 0.12;
      s.ry += (bobY + repY - s.ry) * 0.12;
      s.el.style.setProperty("--rx", `${s.rx.toFixed(1)}px`);
      s.el.style.setProperty("--ry", `${s.ry.toFixed(1)}px`);
    }

    animRaf = window.requestAnimationFrame(stepAmbientFloat);
  };

  if (typeof IntersectionObserver === "function" && !reducedMotion) {
    const io = new IntersectionObserver(
      (entries) => {
        sceneVisible = Boolean(entries[0] && entries[0].isIntersecting);
        if (sceneVisible && !animRaf) {
          animRaf = window.requestAnimationFrame(stepAmbientFloat);
        }
      },
      { threshold: 0.05 },
    );
    io.observe(sceneEl);
  }

  if (restoreBtn) {
    restoreBtn.addEventListener("click", restoreAll);
  }
  bindSheetToggle(inspectBtn, inspectSheet);
  syncTelemetry();
}

/**
 * @brief Initialize Scene 2 ("First Pulse"): edge-to-edge boot horizon scrubber.
 * @param {object} physicsCore Physics simulation controller.
 */
function initScene2Horizon(physicsCore) {
  const trackEl = document.getElementById("horizon-track");
  const milestonesWrap = trackEl ? trackEl.querySelector(".horizon-milestones") : null;
  const fillEl = document.getElementById("horizon-fill");
  const orbEl = document.getElementById("horizon-orb");
  const rangeEl = document.getElementById("boot-scrubber");
  const milestoneBtns = Array.from(document.querySelectorAll("[data-milestone]"));
  const captionEl = document.getElementById("horizon-caption");
  const captionTextEl = document.getElementById("boot-caption-text");
  const captionTagEl = document.getElementById("boot-caption-tag");
  const autoPlayBtn = document.getElementById("boot-autoplay");
  const autoPlayIcon = document.getElementById("boot-autoplay-icon");
  const autoPlayLabel = document.getElementById("boot-autoplay-label");
  const inspectBtn = document.getElementById("boot-inspect-btn");
  const inspectSheet = document.getElementById("boot-inspect-sheet");
  const inspectFileEl = document.getElementById("boot-inspect-file");
  const inspectCodeEl = document.getElementById("boot-inspect-code");

  if (!trackEl || !milestonesWrap || !fillEl || !orbEl) {
    return;
  }

  let bootProgress = 0;
  let playing = false;
  let playRaf = 0;
  let playLastTs = 0;

  const findNearestMilestone = (progress) => {
    let bestIdx = 0;
    let bestDist = Infinity;
    for (let i = 0; i < BOOT_MILESTONES.length; i += 1) {
      const d = Math.abs(progress - BOOT_MILESTONES[i].progress);
      if (d < bestDist) {
        bestDist = d;
        bestIdx = i;
      }
    }
    return bestIdx;
  };

  const renderBootState = (progress) => {
    bootProgress = clamp(progress, 0, 1);
    callCore(physicsCore, "setBootProgress", bootProgress);

    const trackRect = trackEl.getBoundingClientRect();
    const msRect = milestonesWrap.getBoundingClientRect();
    let orbPct = bootProgress * 100;
    if (trackRect.width > 0 && msRect.width > 0) {
      const px = msRect.left - trackRect.left + bootProgress * msRect.width;
      orbPct = clamp((px / trackRect.width) * 100, 0, 100);
    }

    fillEl.style.width = `${orbPct.toFixed(2)}%`;
    orbEl.style.left = `${orbPct.toFixed(2)}%`;

    if (rangeEl) {
      rangeEl.value = String(Math.round(bootProgress * 100));
    }

    const activeIdx = findNearestMilestone(bootProgress);
    const milestone = BOOT_MILESTONES[activeIdx];

    milestoneBtns.forEach((btn, idx) => {
      btn.classList.toggle("is-active", idx === activeIdx);
      btn.classList.toggle("is-passed", bootProgress >= BOOT_MILESTONES[idx].progress - 0.02);
    });

    if (captionTextEl) {
      captionTextEl.textContent = milestone.caption;
    }
    if (captionTagEl) {
      captionTagEl.textContent = milestone.tag;
    }
    if (captionEl) {
      captionEl.style.setProperty("--caption-x", `${(bootProgress * 100).toFixed(2)}%`);
    }
    if (inspectFileEl) {
      inspectFileEl.textContent = milestone.file;
    }
    if (inspectCodeEl) {
      inspectCodeEl.textContent = milestone.code;
    }
  };

  const setAutoPlay = (nextPlaying) => {
    playing = nextPlaying;
    if (autoPlayBtn) {
      autoPlayBtn.setAttribute("aria-pressed", String(playing));
    }
    if (autoPlayLabel) {
      autoPlayLabel.textContent = playing ? "Pause" : "Auto-Play";
    }
    if (autoPlayIcon) {
      autoPlayIcon.innerHTML = playing
        ? PAUSE_MARKUP
        : `<path fill="currentColor" d="${PLAY_PATH}"/>`;
    }

    if (playing) {
      if (bootProgress >= 0.995) {
        bootProgress = 0;
      }
      playLastTs = 0;
      const tickPlay = (ts) => {
        if (!playing) {
          playRaf = 0;
          return;
        }
        if (!playLastTs) {
          playLastTs = ts;
        }
        const dt = Math.min(0.05, Math.max(0.001, (ts - playLastTs) * 0.001));
        playLastTs = ts;
        const next = bootProgress + dt / 5.2;
        if (next >= 1) {
          renderBootState(1);
          setAutoPlay(false);
          return;
        }
        renderBootState(next);
        playRaf = window.requestAnimationFrame(tickPlay);
      };
      playRaf = window.requestAnimationFrame(tickPlay);
    } else if (playRaf) {
      window.cancelAnimationFrame(playRaf);
      playRaf = 0;
    }
  };

  const progressFromClientX = (clientX) => {
    const msRect = milestonesWrap.getBoundingClientRect();
    const width = msRect.width > 0 ? msRect.width : window.innerWidth || 1;
    return clamp((clientX - msRect.left) / width, 0, 1);
  };

  let scrubbing = false;
  let scrubPointerId = -1;

  trackEl.addEventListener("pointerdown", (event) => {
    const target = event.target instanceof HTMLElement ? event.target : null;
    if (target && target.closest("[data-milestone]")) {
      return;
    }
    setAutoPlay(false);
    scrubbing = true;
    scrubPointerId = event.pointerId;
    trackEl.classList.add("is-scrubbing");
    trackEl.setPointerCapture(event.pointerId);
    renderBootState(progressFromClientX(event.clientX));
  });

  trackEl.addEventListener("pointermove", (event) => {
    if (!scrubbing || event.pointerId !== scrubPointerId) {
      return;
    }
    renderBootState(progressFromClientX(event.clientX));
  });

  const stopScrub = (event) => {
    if (!scrubbing || event.pointerId !== scrubPointerId) {
      return;
    }
    scrubbing = false;
    trackEl.classList.remove("is-scrubbing");
    if (trackEl.hasPointerCapture(event.pointerId)) {
      trackEl.releasePointerCapture(event.pointerId);
    }
  };

  trackEl.addEventListener("pointerup", stopScrub);
  trackEl.addEventListener("pointercancel", stopScrub);

  milestoneBtns.forEach((btn, idx) => {
    btn.addEventListener("click", () => {
      setAutoPlay(false);
      renderBootState(BOOT_MILESTONES[idx].progress);
    });
  });

  if (rangeEl) {
    rangeEl.addEventListener("input", () => {
      setAutoPlay(false);
      renderBootState(Number(rangeEl.value) / 100);
    });
  }

  if (autoPlayBtn) {
    autoPlayBtn.addEventListener("click", () => {
      setAutoPlay(!playing);
    });
  }

  bindSheetToggle(inspectBtn, inspectSheet);
  window.addEventListener("resize", () => renderBootState(bootProgress), { passive: true });
  renderBootState(0);
}

/**
 * @brief Initialize Scene 3 ("Lock-Free Flow"): tap/drag current pulses & optional C23/C++23 peek.
 * @param {object} physicsCore Physics simulation controller.
 * @param {HTMLElement | null} canvasEl Physics canvas element.
 */
function initScene3Flow(physicsCore, canvasEl) {
  const sceneEl = document.getElementById("scene-3");
  const ripplesEl = document.getElementById("flow-ripples");
  const counterEl = document.getElementById("flow-counter");
  const peekBtn = document.getElementById("flow-peek-btn");
  const peekSheet = document.getElementById("flow-peek-sheet");
  const peekCodeEl = document.getElementById("flow-peek-code");
  const langTabs = Array.from(document.querySelectorAll("[data-flow-lang]"));

  if (!sceneEl) {
    return;
  }

  let pulseCount = 0;
  let draggingFlow = false;
  let lastMovePulse = 0;

  const spawnDomRipple = (clientX, clientY) => {
    if (!ripplesEl) {
      return;
    }
    const rect = ripplesEl.getBoundingClientRect();
    const ring = document.createElement("span");
    ring.className = "flow-ripple";
    ring.style.left = `${(clientX - rect.left).toFixed(1)}px`;
    ring.style.top = `${(clientY - rect.top).toFixed(1)}px`;
    ripplesEl.appendChild(ring);

    while (ripplesEl.childElementCount > 14) {
      if (ripplesEl.firstElementChild) {
        ripplesEl.firstElementChild.remove();
      }
    }

    ring.addEventListener("animationend", () => ring.remove(), { once: true });
    window.setTimeout(() => {
      if (ring.isConnected) {
        ring.remove();
      }
    }, 950);
  };

  const emitPulse = (event) => {
    const { nx, ny } = getNormalizedPoint(event, canvasEl);
    callCore(physicsCore, "spawnFlowPulse", nx, ny);
    spawnDomRipple(event.clientX, event.clientY);

    pulseCount += 1;
    if (counterEl) {
      counterEl.textContent =
        pulseCount === 1 ? "1 signal sent" : `${pulseCount} signals sent`;
    }
  };

  sceneEl.addEventListener("pointerdown", (event) => {
    const target = event.target instanceof HTMLElement ? event.target : null;
    if (target && target.closest("button, a, .glass-sheet")) {
      return;
    }
    draggingFlow = true;
    lastMovePulse = performance.now();
    emitPulse(event);
  });

  sceneEl.addEventListener("pointermove", (event) => {
    if (!draggingFlow) {
      return;
    }
    const now = performance.now();
    if (now - lastMovePulse < 75) {
      return;
    }
    lastMovePulse = now;
    emitPulse(event);
  }, { passive: true });

  const stopFlowDrag = () => {
    draggingFlow = false;
  };
  window.addEventListener("pointerup", stopFlowDrag, { passive: true });
  window.addEventListener("pointercancel", stopFlowDrag, { passive: true });

  const selectLang = (lang) => {
    langTabs.forEach((tab) => {
      const active = tab.dataset.flowLang === lang;
      tab.setAttribute("aria-selected", String(active));
    });
    if (peekCodeEl && FLOW_SNIPPETS[lang]) {
      peekCodeEl.textContent = FLOW_SNIPPETS[lang];
    }
  };

  langTabs.forEach((tab) => {
    tab.addEventListener("click", () => {
      selectLang(tab.dataset.flowLang || "c23");
    });
  });

  bindSheetToggle(peekBtn, peekSheet);
  selectLang("c23");
}

/**
 * @brief Initialize Scene 4 ("Open Horizon"): copyable git clone terminal pill.
 */
function initScene4Horizon() {
  const clonePill = document.getElementById("clone-pill");
  const cloneCmd = document.getElementById("clone-cmd");
  const cloneFeedback = document.getElementById("clone-feedback");
  if (!clonePill || !cloneCmd || !cloneFeedback) {
    return;
  }

  let timer = 0;

  clonePill.addEventListener("click", async () => {
    const text = (cloneCmd.textContent || "").trim();
    if (!text) {
      return;
    }
    const ok = await copyText(text);
    if (!ok) {
      return;
    }
    clonePill.dataset.copied = "true";
    cloneFeedback.textContent = "Copied";
    if (timer) {
      window.clearTimeout(timer);
    }
    timer = window.setTimeout(() => {
      clonePill.dataset.copied = "false";
      cloneFeedback.textContent = "Copy";
    }, 1600);
  });
}

/**
 * @brief Track pointer coordinates across `[data-optical]` surfaces for live specular sheen.
 */
function initOpticalSheen() {
  let pendingX = 0;
  let pendingY = 0;
  let pendingTarget = null;
  let rafId = 0;

  const flush = () => {
    rafId = 0;
    const hit =
      pendingTarget instanceof Element ? pendingTarget.closest("[data-optical]") : null;
    if (!hit) {
      return;
    }

    const targets = [];
    for (
      let el = hit;
      el;
      el = el.parentElement ? el.parentElement.closest("[data-optical]") : null
    ) {
      targets.push({ el, rect: el.getBoundingClientRect() });
    }

    for (let i = 0; i < targets.length; i += 1) {
      const { el, rect } = targets[i];
      if (rect.width <= 0 || rect.height <= 0) {
        continue;
      }
      const lx = clamp(((pendingX - rect.left) / rect.width) * 100, 0, 100);
      const ly = clamp(((pendingY - rect.top) / rect.height) * 100, 0, 100);
      el.style.setProperty("--lx", `${lx.toFixed(1)}%`);
      el.style.setProperty("--ly", `${ly.toFixed(1)}%`);
    }
  };

  document.addEventListener(
    "pointermove",
    (event) => {
      const hit =
        event.target instanceof Element ? event.target.closest("[data-optical]") : null;
      if (!hit) {
        return;
      }
      pendingX = event.clientX;
      pendingY = event.clientY;
      pendingTarget = hit;
      if (!rafId) {
        rafId = window.requestAnimationFrame(flush);
      }
    },
    { passive: true },
  );
}

/**
 * @brief Bootstrap all minimalist environmental story controllers once DOM is ready.
 */
function bootstrap() {
  initThemeToggle(document.getElementById("theme-toggle"));

  const canvasEl = document.getElementById("physics-core");
  const physicsCore = initPhysicsCore(canvasEl);

  const closeMobileMenu = initMobileMenu();
  initDrawer({ onOpen: closeMobileMenu });
  initHeaderScrollState();
  initOpticalSheen();
  initInertiaCamera(physicsCore);
  initScene0Awaken(physicsCore, canvasEl);
  initScene1Pebbles(physicsCore, canvasEl);
  initScene2Horizon(physicsCore);
  initScene3Flow(physicsCore, canvasEl);
  initScene4Horizon();
}

if (document.readyState === "loading") {
  document.addEventListener("DOMContentLoaded", bootstrap, { once: true });
} else {
  bootstrap();
}
