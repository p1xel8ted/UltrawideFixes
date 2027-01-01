// Shared by mod detail pages and game hubs. Only manual checks are stored.
const renderChecklist = (() => {
  const states = new Map();
  const prefix = "p1xel8ted:requirement:";
  const element = (tag, text = "") => {
    const node = document.createElement(tag);
    node.textContent = text;
    return node;
  };

  function sync(key, state) {
    if (state.temporary) return;
    try {
      state.checked = localStorage.getItem(key) === "1";
    } catch {
      state.temporary = true;
    }
    state.refresh.forEach(update => update());
  }

  window.addEventListener("storage", event => {
    if (event.key === null) states.forEach((state, key) => sync(key, state));
    else if (states.has(event.key)) sync(event.key, states.get(event.key));
  });
  window.addEventListener("pageshow", event => {
    if (event.persisted) states.forEach((state, key) => sync(key, state));
  });

  return function render(container, domain, requirements) {
    const collapsible = container.tagName === "DETAILS";
    const title = element(collapsible ? "summary" : "h2");
    const progress = element("span");
    if (!collapsible) progress.setAttribute("aria-live", "polite");
    title.append(element("span", container.dataset.title || "Requirements"), progress);
    const list = element("div");
    const hint = element("div");
    hint.className = "checkNote";
    const entries = [];
    function update() {
      let count = 0;
      for (const {box, state} of entries) {
        box.checked = state.checked;
        if (state.checked) count++;
      }
      progress.textContent = count + " of " + entries.length;
      title.classList.toggle("complete", count === entries.length);
      hint.textContent = entries.some(e => e.state.temporary)
        ? "Checks are temporary. Browser storage is unavailable."
        : "Tick what you’ve installed. Checks stay in this browser.";
    }
    for (const req of requirements) {
      const key = prefix + domain + ":" + (req.page || req.url || req.name);
      if (!states.has(key)) {
        const state = {checked: false, temporary: false, refresh: new Set()};
        states.set(key, state);
        sync(key, state);
      }
      const state = states.get(key);
      const row = element("div");
      row.className = "checkRow";
      const box = element("input");
      box.type = "checkbox";
      box.autocomplete = "off";
      box.setAttribute("aria-label", "Mark " + req.name + " as installed");
      const label = element("label");
      label.append(box);
      const text = element("div");
      const local = req.page && "/mods/?mod=" + encodeURIComponent(req.page.slice(4));
      const url = local || (typeof req.url === "string" && req.url.startsWith("https://") && req.url);
      const name = element(url ? "a" : "span", req.name);
      if (url) {
        name.href = new URL(url, document.baseURI).href;
        if (!local) {
          name.target = "_blank";
          name.rel = "noopener noreferrer";
          name.append(" ↗");
        }
      }
      text.append(name);
      if (req.notes) text.append(element("div", req.notes));
      row.append(label, text);
      list.append(row);
      entries.push({box, state});
      state.refresh.add(update);
      box.addEventListener("change", () => {
        state.checked = box.checked;
        try {
          if (state.checked) localStorage.setItem(key, "1");
          else localStorage.removeItem(key);
          state.temporary = false;
        } catch {
          state.temporary = true;
        }
        state.refresh.forEach(refresh => refresh());
      });
    }
    update();
    container.classList.add("checklist");
    container.replaceChildren(title, list, hint);
    container.hidden = false;
  };
})();

for (const panel of document.querySelectorAll("details[data-requirements]")) {
  renderChecklist(panel, panel.dataset.domain, JSON.parse(panel.dataset.requirements));
}
