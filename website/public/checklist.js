function requirementLink(req, localURL) {
  const local = req.page && (localURL || "/mods/?mod=" + encodeURIComponent(req.page.slice(4)));
  const url = local || (typeof req.url === "string" && req.url.startsWith("https://") && req.url);
  if (!url) return document.createTextNode(req.name);
  const link = document.createElement("a");
  link.href = new URL(url, document.baseURI).href;
  link.textContent = req.name;
  if (!local) {
    link.target = "_blank";
    link.rel = "noopener noreferrer";
    link.append(" ↗");
  }
  return link;
}

function renderRequirements(container, requirements) {
  const title = document.createElement(container.tagName === "DETAILS" ? "summary" : "h2");
  title.textContent = container.dataset.title || "Requirements";
  const list = document.createElement("ul");
  for (const req of requirements) {
    const item = document.createElement("li");
    item.append(requirementLink(req));
    if (req.minimum) item.append(" ≥ " + req.minimum);
    if (req.notes) item.append(" — " + req.notes);
    list.append(item);
  }
  container.replaceChildren(title, list);
  container.hidden = false;
}

for (const panel of document.querySelectorAll("details[data-requirements]")) {
  renderRequirements(panel, JSON.parse(panel.dataset.requirements));
}
