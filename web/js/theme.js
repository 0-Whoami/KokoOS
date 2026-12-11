/**
 * @file web/js/theme.js
 * @brief Zero-flash persisted theme manager for Obsidian (dark) and Blueprint (light).
 *
 * Persists user preference under `localStorage["kokoos-theme"]`, applies
 * `document.documentElement.dataset.theme`, and dispatches `koko:themechange`
 * on `window` with `{ detail: { theme } }`.
 */

/** @brief Storage key used in localStorage. */
export const THEME_STORAGE_KEY = "kokoos-theme";

/** @brief Supported theme identifiers. */
export const THEMES = Object.freeze({
  OBSIDIAN: "obsidian",
  BLUEPRINT: "blueprint",
});

/**
 * @brief Normalize an arbitrary string to a supported theme identifier.
 * @param {string | null | undefined} value Candidate theme string.
 * @return {"obsidian" | "blueprint"} Validated theme name.
 */
function normalizeTheme(value) {
  return value === THEMES.BLUEPRINT ? THEMES.BLUEPRINT : THEMES.OBSIDIAN;
}

/**
 * @brief Read persisted theme preference safely from localStorage.
 * @return {"obsidian" | "blueprint"} Stored theme or default `"obsidian"`.
 */
function readStoredTheme() {
  try {
    return normalizeTheme(window.localStorage.getItem(THEME_STORAGE_KEY));
  } catch {
    return THEMES.OBSIDIAN;
  }
}

/**
 * @brief Persist theme preference safely to localStorage.
 * @param {"obsidian" | "blueprint"} theme Theme to persist.
 */
function writeStoredTheme(theme) {
  try {
    window.localStorage.setItem(THEME_STORAGE_KEY, theme);
  } catch {
    /* Ignore storage errors in restricted contexts. */
  }
}

/**
 * @brief Return the currently active theme on the document root.
 * @return {"obsidian" | "blueprint"} Active theme identifier.
 */
export function getTheme() {
  return normalizeTheme(document.documentElement.dataset.theme);
}

/**
 * @brief Apply a theme to `<html>`, persist it, and notify listeners.
 * @param {"obsidian" | "blueprint"} nextTheme Target theme name.
 * @param {{ persist?: boolean, notify?: boolean }} [options] Optional behavior flags.
 * @return {"obsidian" | "blueprint"} Applied theme identifier.
 */
export function setTheme(nextTheme, options = {}) {
  const { persist = true, notify = true } = options;
  const theme = normalizeTheme(nextTheme);

  document.documentElement.dataset.theme = theme;

  if (persist) {
    writeStoredTheme(theme);
  }

  if (notify) {
    window.dispatchEvent(
      new CustomEvent("koko:themechange", {
        detail: { theme },
      }),
    );
  }

  return theme;
}

/**
 * @brief Toggle between Obsidian and Blueprint themes.
 * @return {"obsidian" | "blueprint"} Newly active theme identifier.
 */
export function toggleTheme() {
  const current = getTheme();
  const next = current === THEMES.OBSIDIAN ? THEMES.BLUEPRINT : THEMES.OBSIDIAN;
  return setTheme(next);
}

/**
 * @brief Synchronize a toggle button's ARIA state and optional label text.
 * @param {HTMLElement} buttonEl Theme toggle button element.
 * @param {"obsidian" | "blueprint"} theme Active theme name.
 */
function syncButtonState(buttonEl, theme) {
  const isBlueprint = theme === THEMES.BLUEPRINT;
  buttonEl.setAttribute("aria-pressed", String(isBlueprint));
  buttonEl.setAttribute(
    "aria-label",
    isBlueprint ? "Switch to Obsidian dark theme" : "Switch to Blueprint light theme",
  );
  buttonEl.dataset.themeState = theme;

  const labelEl = buttonEl.querySelector("[data-theme-label]");
  if (labelEl) {
    labelEl.textContent = isBlueprint ? "Blueprint" : "Obsidian";
  }
}

/**
 * @brief Bind a theme toggle button to live theme switching.
 * @param {HTMLElement | null} buttonEl Button element that triggers theme toggling.
 * @return {() => void} Cleanup function that detaches listeners.
 */
export function initThemeToggle(buttonEl) {
  if (!buttonEl) {
    return () => {};
  }

  syncButtonState(buttonEl, getTheme());

  const handleClick = () => {
    const next = toggleTheme();
    syncButtonState(buttonEl, next);
  };

  const handleThemeChange = (event) => {
    const rawTheme = event && event.detail ? event.detail.theme : getTheme();
    const next = normalizeTheme(rawTheme);
    syncButtonState(buttonEl, next);
  };

  buttonEl.addEventListener("click", handleClick);
  window.addEventListener("koko:themechange", handleThemeChange);

  return () => {
    buttonEl.removeEventListener("click", handleClick);
    window.removeEventListener("koko:themechange", handleThemeChange);
  };
}

/* Apply persisted theme immediately on module evaluation to minimize FOUC. */
setTheme(readStoredTheme(), { persist: false, notify: false });
