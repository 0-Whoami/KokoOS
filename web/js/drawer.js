/**
 * @file web/js/drawer.js
 * @brief Accessible frosted-glass Quick-Start modal drawer ("Get KokoOS") and clipboard helper.
 */

/**
 * @brief Copy plain text to the system clipboard with a fallback textarea path.
 * @param {string} text Text to copy.
 * @return {Promise<boolean>} True if copy succeeded.
 */
export async function copyText(text) {
  if (navigator.clipboard && typeof navigator.clipboard.writeText === "function") {
    try {
      await navigator.clipboard.writeText(text);
      return true;
    } catch {
      /* Fall back to selection-based copy below. */
    }
  }

  const probe = document.createElement("textarea");
  probe.value = text;
  probe.setAttribute("readonly", "");
  probe.style.position = "fixed";
  probe.style.opacity = "0";
  document.body.appendChild(probe);
  probe.select();

  let copied = false;
  try {
    copied = document.execCommand("copy");
  } catch {
    copied = false;
  }
  document.body.removeChild(probe);
  return copied;
}

/**
 * @brief Initialize the Quick-Start "Get KokoOS" modal drawer, tabs, and copy buttons.
 *
 * @param {{
 *   drawerEl?: HTMLElement | null,
 *   onOpen?: () => void,
 * }} [options] Optional drawer configuration and lifecycle callbacks.
 * @return {{
 *   open: (triggerEl?: HTMLElement | null) => void,
 *   close: () => void,
 *   destroy: () => void,
 * }} Drawer controller.
 */
export function initDrawer(options = {}) {
  const drawerEl =
    options.drawerEl || document.getElementById("quickstart-drawer");

  if (!drawerEl) {
    return {
      open: () => {},
      close: () => {},
      destroy: () => {},
    };
  }

  const panelEl = drawerEl.querySelector(".drawer-panel");
  const openButtons = Array.from(document.querySelectorAll("[data-open-drawer]"));
  const closeButtons = Array.from(drawerEl.querySelectorAll("[data-close-drawer]"));
  const tabButtons = Array.from(drawerEl.querySelectorAll("[data-drawer-tab]"));
  const tabPanels = tabButtons
    .map((btn) => document.getElementById(btn.getAttribute("aria-controls") || ""))
    .filter(Boolean);
  const copyButtons = Array.from(drawerEl.querySelectorAll("[data-copy-target]"));

  let lastTrigger = null;
  let isOpen = false;
  const copyTimers = new WeakMap();

  const selectTab = (index) => {
    if (tabButtons.length === 0) {
      return;
    }
    const safeIdx = ((index % tabButtons.length) + tabButtons.length) % tabButtons.length;
    tabButtons.forEach((btn, idx) => {
      const active = idx === safeIdx;
      btn.setAttribute("aria-selected", String(active));
      btn.tabIndex = active ? 0 : -1;
    });
    tabPanels.forEach((panel, idx) => {
      panel.hidden = idx !== safeIdx;
    });
  };

  const open = (triggerEl = null) => {
    if (isOpen) {
      return;
    }
    lastTrigger =
      triggerEl ||
      (document.activeElement instanceof HTMLElement ? document.activeElement : null);
    isOpen = true;
    drawerEl.hidden = false;
    drawerEl.dataset.open = "true";
    document.body.style.overflow = "hidden";

    if (typeof options.onOpen === "function") {
      options.onOpen();
    }

    if (panelEl && typeof panelEl.focus === "function") {
      panelEl.focus({ preventScroll: true });
    }
  };

  const close = () => {
    if (!isOpen) {
      return;
    }
    isOpen = false;
    drawerEl.dataset.open = "false";
    drawerEl.hidden = true;
    document.body.style.overflow = "";

    if (lastTrigger && typeof lastTrigger.focus === "function") {
      lastTrigger.focus({ preventScroll: true });
    }
    lastTrigger = null;
  };

  const handleOpenClick = (event) => {
    const target = event.currentTarget instanceof HTMLElement ? event.currentTarget : null;
    open(target);
  };

  const handleBackdropClick = (event) => {
    if (event.target === drawerEl) {
      close();
    }
  };

  const handleKeyDown = (event) => {
    if (!isOpen) {
      return;
    }
    if (event.key === "Escape") {
      event.preventDefault();
      close();
      return;
    }

    if (event.key === "Tab" && panelEl) {
      const focusables = Array.from(
        panelEl.querySelectorAll(
          'a[href], button:not([disabled]), [tabindex]:not([tabindex="-1"])',
        ),
      ).filter((el) => !el.closest("[hidden]"));

      if (focusables.length === 0) {
        return;
      }

      const first = focusables[0];
      const last = focusables[focusables.length - 1];
      if (event.shiftKey && document.activeElement === first) {
        event.preventDefault();
        last.focus();
      } else if (!event.shiftKey && document.activeElement === last) {
        event.preventDefault();
        first.focus();
      }
    }
  };

  const handleTabClick = (event) => {
    const idx = tabButtons.indexOf(event.currentTarget);
    if (idx >= 0) {
      selectTab(idx);
    }
  };

  const handleTabKeyDown = (event) => {
    const currentIdx = tabButtons.indexOf(event.currentTarget);
    if (currentIdx < 0) {
      return;
    }
    if (event.key === "ArrowRight") {
      event.preventDefault();
      const next = (currentIdx + 1) % tabButtons.length;
      selectTab(next);
      tabButtons[next].focus();
    } else if (event.key === "ArrowLeft") {
      event.preventDefault();
      const prev = (currentIdx - 1 + tabButtons.length) % tabButtons.length;
      selectTab(prev);
      tabButtons[prev].focus();
    }
  };

  const handleCopyClick = async (event) => {
    const btn = event.currentTarget;
    if (!(btn instanceof HTMLElement)) {
      return;
    }
    const targetId = btn.dataset.copyTarget;
    const codeEl = targetId ? document.getElementById(targetId) : null;
    const text = codeEl ? codeEl.textContent || "" : "";
    if (!text) {
      return;
    }

    const ok = await copyText(text.trim());
    if (!ok) {
      return;
    }

    const prevTimer = copyTimers.get(btn);
    if (prevTimer) {
      window.clearTimeout(prevTimer);
    }

    btn.dataset.copied = "true";
    btn.textContent = "Copied";
    const timerId = window.setTimeout(() => {
      btn.dataset.copied = "false";
      btn.textContent = "Copy";
    }, 1600);
    copyTimers.set(btn, timerId);
  };

  openButtons.forEach((btn) => btn.addEventListener("click", handleOpenClick));
  closeButtons.forEach((btn) => btn.addEventListener("click", close));
  drawerEl.addEventListener("click", handleBackdropClick);
  document.addEventListener("keydown", handleKeyDown);

  tabButtons.forEach((btn) => {
    btn.addEventListener("click", handleTabClick);
    btn.addEventListener("keydown", handleTabKeyDown);
  });

  copyButtons.forEach((btn) => btn.addEventListener("click", handleCopyClick));
  selectTab(0);

  return {
    open,
    close,
    destroy() {
      openButtons.forEach((btn) => btn.removeEventListener("click", handleOpenClick));
      closeButtons.forEach((btn) => btn.removeEventListener("click", close));
      drawerEl.removeEventListener("click", handleBackdropClick);
      document.removeEventListener("keydown", handleKeyDown);
      tabButtons.forEach((btn) => {
        btn.removeEventListener("click", handleTabClick);
        btn.removeEventListener("keydown", handleTabKeyDown);
      });
      copyButtons.forEach((btn) => {
        const timerId = copyTimers.get(btn);
        if (timerId) {
          window.clearTimeout(timerId);
        }
        btn.removeEventListener("click", handleCopyClick);
      });
      document.body.style.overflow = "";
    },
  };
}
