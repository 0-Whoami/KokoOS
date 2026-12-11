/**
 * @file web/js/docs-app.js
 * @brief Interactive controller for the KokoOS documentation reader.
 *
 * Initializes theme switching, mobile navigation drawers, code copy buttons,
 * active-heading TOC spy, and the client-side search command palette.
 */

import { initThemeToggle } from "./theme.js";

/**
 * @brief Escape HTML special characters for safe DOM insertion.
 * @param {string} value Raw text.
 * @return {string} Escaped text.
 */
function escapeHtml(value) {
  return String(value)
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;")
    .replaceAll('"', "&quot;")
    .replaceAll("'", "&#39;");
}

/**
 * @brief Highlight occurrences of query terms inside plain text safely.
 * @param {string} text Source plain text.
 * @param {string[]} terms Lowercase non-empty search tokens.
 * @return {string} Escaped HTML with `<mark>` highlights.
 */
function highlightTerms(text, terms) {
  const escaped = escapeHtml(text);
  if (!terms.length) {
    return escaped;
  }
  const pattern = terms
    .map((t) => escapeHtml(t).replace(/[.*+?^${}()|[\]\\]/g, "\\$&"))
    .filter(Boolean)
    .join("|");
  if (!pattern) {
    return escaped;
  }
  return escaped.replace(new RegExp(`(${pattern})`, "gi"), "<mark>$1</mark>");
}

/**
 * @brief Extract a centered excerpt around the first matching term.
 * @param {string} text Full document plain text.
 * @param {string[]} terms Search tokens.
 * @return {string} Concise snippet string.
 */
function buildSnippet(text, terms) {
  if (!text) {
    return "";
  }
  const lower = text.toLowerCase();
  let bestIdx = -1;
  for (const term of terms) {
    const idx = lower.indexOf(term);
    if (idx !== -1 && (bestIdx === -1 || idx < bestIdx)) {
      bestIdx = idx;
    }
  }
  if (bestIdx === -1) {
    return text.slice(0, 140) + (text.length > 140 ? "..." : "");
  }
  const start = Math.max(0, bestIdx - 48);
  const end = Math.min(text.length, bestIdx + 104);
  const prefix = start > 0 ? "..." : "";
  const suffix = end < text.length ? "..." : "";
  return prefix + text.slice(start, end).trim() + suffix;
}

/**
 * @brief Initialize the HUD header mobile menu drawer.
 */
function initHudMobileMenu() {
  const btn = document.querySelector("[data-hud-menu-btn]");
  const drawer = document.getElementById("hud-mobile-drawer");
  if (!btn || !drawer) {
    return;
  }

  const setOpen = (open) => {
    drawer.dataset.open = open ? "true" : "false";
    drawer.classList.toggle("is-open", open);
    btn.setAttribute("aria-expanded", String(open));
  };

  btn.addEventListener("click", () => {
    const isOpen = drawer.dataset.open === "true";
    setOpen(!isOpen);
  });

  drawer.addEventListener("click", (event) => {
    if (event.target instanceof Element && event.target.closest("a, button")) {
      setOpen(false);
    }
  });

  document.addEventListener("keydown", (event) => {
    if (event.key === "Escape" && drawer.dataset.open === "true") {
      setOpen(false);
    }
  });
}

/**
 * @brief Initialize the mobile documentation chapter sidebar drawer.
 */
function initDocsSidebarDrawer() {
  const sidebar = document.getElementById("docs-sidebar");
  const toggleBtn = document.querySelector("[data-docs-sidebar-toggle]");
  const closeTriggers = document.querySelectorAll("[data-docs-sidebar-close]");
  const backdrop = document.querySelector(".docs-backdrop");
  if (!sidebar || !toggleBtn) {
    return;
  }

  const setOpen = (open) => {
    sidebar.classList.toggle("is-open", open);
    toggleBtn.setAttribute("aria-expanded", String(open));
    if (backdrop) {
      backdrop.hidden = !open;
    }
    document.body.style.overflow = open ? "hidden" : "";
  };

  toggleBtn.addEventListener("click", () => {
    setOpen(!sidebar.classList.contains("is-open"));
  });

  for (const el of closeTriggers) {
    el.addEventListener("click", () => setOpen(false));
  }

  sidebar.addEventListener("click", (event) => {
    if (event.target instanceof Element && event.target.closest("a")) {
      setOpen(false);
    }
  });

  document.addEventListener("keydown", (event) => {
    if (event.key === "Escape" && sidebar.classList.contains("is-open")) {
      setOpen(false);
    }
  });
}

/**
 * @brief Copy text to clipboard using modern Clipboard API with legacy fallback.
 * @param {string} text Text to copy.
 * @return {Promise<void>}
 */
async function copyText(text) {
  if (navigator.clipboard && window.isSecureContext) {
    await navigator.clipboard.writeText(text);
    return;
  }
  const area = document.createElement("textarea");
  area.value = text;
  area.setAttribute("readonly", "");
  area.style.position = "fixed";
  area.style.opacity = "0";
  document.body.appendChild(area);
  area.select();
  document.execCommand("copy");
  area.remove();
}

/**
 * @brief Attach copy-to-clipboard handlers to all rendered code blocks.
 */
function initCodeCopyButtons() {
  const buttons = document.querySelectorAll("[data-copy-code]");
  for (const button of buttons) {
    let resetTimer = 0;
    button.addEventListener("click", async () => {
      const block = button.closest(".code-block");
      const codeEl = block ? block.querySelector("pre code") : null;
      if (!codeEl) {
        return;
      }
      try {
        await copyText(codeEl.textContent || "");
        button.textContent = "Copied";
        button.dataset.copied = "true";
        window.clearTimeout(resetTimer);
        resetTimer = window.setTimeout(() => {
          button.textContent = "Copy";
          delete button.dataset.copied;
        }, 1800);
      } catch {
        button.textContent = "Failed";
      }
    });
  }
}

/**
 * @brief Highlight the currently visible heading in the right-hand TOC.
 */
function initTocSpy() {
  const tocLinks = Array.from(document.querySelectorAll(".docs-toc__link"));
  if (!tocLinks.length) {
    return;
  }

  const linkById = new Map();
  const headings = [];
  for (const link of tocLinks) {
    const hash = link.getAttribute("href") || "";
    if (!hash.startsWith("#")) {
      continue;
    }
    const id = hash.slice(1);
    const target = document.getElementById(id);
    if (target) {
      linkById.set(id, link);
      headings.push(target);
    }
  }
  if (!headings.length) {
    return;
  }

  let activeId = headings[0].id;
  const setActive = (id) => {
    if (!id || !linkById.has(id)) {
      return;
    }
    activeId = id;
    for (const [key, link] of linkById.entries()) {
      const isMatch = key === id;
      link.classList.toggle("is-active", isMatch);
      if (isMatch) {
        link.setAttribute("aria-current", "location");
      } else {
        link.removeAttribute("aria-current");
      }
    }
  };

  setActive(activeId);

  if (!("IntersectionObserver" in window)) {
    return;
  }

  const visibleIds = new Set();
  const observer = new IntersectionObserver(
    (entries) => {
      for (const entry of entries) {
        if (entry.isIntersecting) {
          visibleIds.add(entry.target.id);
        } else {
          visibleIds.delete(entry.target.id);
        }
      }
      if (visibleIds.size > 0) {
        const firstVisible = headings.find((h) => visibleIds.has(h.id));
        if (firstVisible) {
          setActive(firstVisible.id);
        }
      } else {
        let passed = headings[0];
        for (const h of headings) {
          if (h.getBoundingClientRect().top <= 120) {
            passed = h;
          } else {
            break;
          }
        }
        setActive(passed.id);
      }
    },
    {
      rootMargin: "-84px 0px -65% 0px",
      threshold: 0,
    },
  );

  for (const heading of headings) {
    observer.observe(heading);
  }
}

/**
 * @brief Score and rank search index documents against a user query.
 * @param {Array<object>} index Loaded search index records.
 * @param {string} rawQuery Raw input string.
 * @return {Array<{ doc: object, href: string, matchedHeading: object | null, snippet: string, score: number }>}
 */
function rankSearchResults(index, rawQuery) {
  const docsRoot = document.documentElement.dataset.docsRoot || "./";
  const query = rawQuery.trim().toLowerCase();
  if (!query) {
    return index.slice(0, 8).map((doc) => ({
      doc,
      href: docsRoot + (doc.url === "./" ? "" : doc.url),
      matchedHeading: null,
      snippet: doc.excerpt || "",
      score: 1,
    }));
  }

  const terms = query.split(/\s+/).filter(Boolean);
  const scored = [];

  for (const doc of index) {
    const title = (doc.title || "").toLowerCase();
    const navTitle = (doc.navTitle || "").toLowerCase();
    const section = (doc.section || "").toLowerCase();
    const text = (doc.text || "").toLowerCase();
    const headings = Array.isArray(doc.headings) ? doc.headings : [];

    let score = 0;
    let allMatched = true;
    let bestHeading = null;

    for (const term of terms) {
      let termScore = 0;
      if (title === query || navTitle === query) {
        termScore += 120;
      } else if (title.startsWith(term) || navTitle.startsWith(term)) {
        termScore += 65;
      } else if (title.includes(term) || navTitle.includes(term)) {
        termScore += 45;
      }

      if (section.includes(term)) {
        termScore += 12;
      }

      for (const heading of headings) {
        const hText = (heading.text || "").toLowerCase();
        if (hText.includes(term)) {
          termScore += 28;
          if (!bestHeading) {
            bestHeading = heading;
          }
          break;
        }
      }

      if (text.includes(term)) {
        termScore += 8;
      }

      if (termScore === 0) {
        allMatched = false;
        break;
      }
      score += termScore;
    }

    if (!allMatched) {
      continue;
    }

    const baseHref = docsRoot + (doc.url === "./" ? "" : doc.url);
    const href = bestHeading && bestHeading.id ? `${baseHref}#${bestHeading.id}` : baseHref;
    const snippet = buildSnippet(doc.text || doc.excerpt || "", terms);
    scored.push({ doc, href, matchedHeading: bestHeading, snippet, score });
  }

  scored.sort((a, b) => b.score - a.score);
  return scored.slice(0, 12);
}

/**
 * @brief Initialize the instant search command palette modal.
 */
function initSearchPalette() {
  const modal = document.getElementById("docs-search-modal");
  const input = document.getElementById("docs-search-input");
  const resultsEl = document.getElementById("docs-search-results");
  if (!modal || !input || !resultsEl) {
    return;
  }

  const openTriggers = document.querySelectorAll("[data-open-search]");
  const closeTriggers = modal.querySelectorAll("[data-close-search]");
  const docsRoot = document.documentElement.dataset.docsRoot || "./";

  let cachedIndex = null;
  let loadPromise = null;
  let activeIndex = 0;
  let lastFocus = null;

  const loadIndex = async () => {
    if (cachedIndex) {
      return cachedIndex;
    }
    if (!loadPromise) {
      loadPromise = fetch(`${docsRoot}search-index.json`)
        .then((res) => {
          if (!res.ok) {
            throw new Error(`HTTP ${res.status}`);
          }
          return res.json();
        })
        .then((data) => {
          cachedIndex = Array.isArray(data) ? data : [];
          return cachedIndex;
        })
        .catch(() => {
          cachedIndex = [];
          return cachedIndex;
        });
    }
    return loadPromise;
  };

  const updateSelection = (nextIdx) => {
    const items = Array.from(resultsEl.querySelectorAll(".search-result"));
    if (!items.length) {
      activeIndex = -1;
      return;
    }
    activeIndex = ((nextIdx % items.length) + items.length) % items.length;
    items.forEach((el, idx) => {
      const selected = idx === activeIndex;
      el.classList.toggle("is-selected", selected);
      el.setAttribute("aria-selected", String(selected));
      if (selected) {
        el.scrollIntoView({ block: "nearest" });
      }
    });
  };

  const renderResults = async () => {
    const index = await loadIndex();
    const query = input.value;
    const terms = query.trim().toLowerCase().split(/\s+/).filter(Boolean);
    const matches = rankSearchResults(index, query);

    if (!matches.length) {
      resultsEl.innerHTML = `<div class="search-modal__empty">No matching sections for "${escapeHtml(query.trim())}"</div>`;
      activeIndex = -1;
      return;
    }

    resultsEl.innerHTML = matches
      .map((item, idx) => {
        const headingLine = item.matchedHeading
          ? `<div class="search-result__heading"># ${highlightTerms(item.matchedHeading.text, terms)}</div>`
          : "";
        return (
          `<a class="search-result${idx === 0 ? " is-selected" : ""}" role="option" aria-selected="${idx === 0}" href="${escapeHtml(item.href)}">` +
          `<div class="search-result__top">` +
          `<span class="search-result__title">${highlightTerms(item.doc.title || item.doc.navTitle, terms)}</span>` +
          `<span class="search-result__section">${escapeHtml(item.doc.section || "")}</span>` +
          `</div>` +
          headingLine +
          `<div class="search-result__snippet">${highlightTerms(item.snippet, terms)}</div>` +
          `</a>`
        );
      })
      .join("");
    activeIndex = 0;
  };

  const openModal = async () => {
    lastFocus = document.activeElement instanceof HTMLElement ? document.activeElement : null;
    modal.hidden = false;
    document.body.style.overflow = "hidden";
    input.focus();
    input.select();
    await renderResults();
  };

  const closeModal = () => {
    if (modal.hidden) {
      return;
    }
    modal.hidden = true;
    document.body.style.overflow = "";
    if (lastFocus) {
      lastFocus.focus();
    }
  };

  for (const trigger of openTriggers) {
    trigger.addEventListener("click", () => {
      void openModal();
    });
  }

  for (const trigger of closeTriggers) {
    trigger.addEventListener("click", closeModal);
  }

  input.addEventListener("input", () => {
    void renderResults();
  });

  input.addEventListener("keydown", (event) => {
    if (event.key === "ArrowDown") {
      event.preventDefault();
      updateSelection(activeIndex + 1);
    } else if (event.key === "ArrowUp") {
      event.preventDefault();
      updateSelection(activeIndex - 1);
    } else if (event.key === "Enter") {
      const selected = resultsEl.querySelector(".search-result.is-selected");
      if (selected instanceof HTMLAnchorElement) {
        event.preventDefault();
        window.location.href = selected.href;
      }
    } else if (event.key === "Escape") {
      event.preventDefault();
      closeModal();
    }
  });

  document.addEventListener("keydown", (event) => {
    if ((event.ctrlKey || event.metaKey) && event.key.toLowerCase() === "k") {
      event.preventDefault();
      if (modal.hidden) {
        void openModal();
      } else {
        closeModal();
      }
      return;
    }

    if (event.key === "/" && !event.ctrlKey && !event.metaKey && !event.altKey) {
      const target = event.target;
      const isEditing =
        target instanceof HTMLInputElement ||
        target instanceof HTMLTextAreaElement ||
        (target instanceof HTMLElement && target.isContentEditable);
      if (!isEditing && modal.hidden) {
        event.preventDefault();
        void openModal();
      }
    } else if (event.key === "Escape" && !modal.hidden) {
      closeModal();
    }
  });
}

/* Bootstrap documentation reader behaviors. */
initThemeToggle(document.querySelector("[data-theme-toggle]"));
initHudMobileMenu();
initDocsSidebarDrawer();
initCodeCopyButtons();
initTocSpy();
initSearchPalette();
