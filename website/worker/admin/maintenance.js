const $ = id => document.getElementById(id);
const queues = ["All", "Review first", "Changed", "Quiet", "Unknown", "Inactive"];
const title = row => row.game && !row.name.toLowerCase().includes(row.game.toLowerCase())
  ? row.game + " · " + row.name : row.name;
const release = row => [row.source, row.release, row.loader].filter(Boolean).join(" · ");
const date = time => time ? new Date(time * 1000).toISOString().slice(0, 10) : "unavailable";
const count = (n, noun) => n + " " + noun + (n === 1 ? "" : "s");
function element(tag, text, className = "") {
  const el = document.createElement(tag);
  el.textContent = text;
  el.className = className;
  return el;
}

function link(text, url) {
  const a = element("a", text + " ↗");
  a.href = url;
  a.target = "_blank";
  a.rel = "noopener noreferrer";
  return a;
}

export function maintenance({ api, run, message }) {
  let rows = [];
  let queue = "All";
  const review = $("review");
  const filters = [$("project-search"), $("kind"), $("source")];

  function render() {
    const term = filters[0].value.trim().toLowerCase();
    const matching = rows.filter(row => (!filters[1].value || filters[1].value === row.kind) &&
      (!filters[2].value || filters[2].value === row.source) &&
      [title(row), row.project, row.page, row.engine, row.steam, release(row)].join(" ").toLowerCase().includes(term));
    for (const button of $("queues").children) {
      const key = button.value;
      button.setAttribute("aria-pressed", key === queue);
      button.lastChild.textContent = matching.filter(row => key === "All" || row.queue === key).length;
    }
    const shown = matching.filter(row => queue === "All" || row.queue === queue);
    $("count").textContent = count(new Set(shown.map(row => row.project)).size, "project");
    $("project-summary").textContent = shown.length ?
      count(shown.length, "listing") + " · GitHub and Nexus are tracked separately. Select a listing to see what changed." :
      "No matches. Try another filter.";
    $("project-rows").replaceChildren(...shown.map(row => {
      const button = element("button", "", "project-row");
      const left = element("span", title(row));
      left.append(element("small", release(row)));
      const changes = [];
      if (row.posts) changes.push(count(row.posts, "update post"));
      if (row.builds) changes.push(count(row.builds, "observed build"));
      if (row.changed.length) changes.push(row.changed.length === 1 ? "1 dependency changed" : row.changed.length + " dependencies changed");
      const signal = element("span", changes.shift() || (row.partial ? "Limited data" : "No changes found"));
      if (changes.length) signal.append(element("small", changes.join(" · ")));
      const age = element("span", row.age === null ? "No date" : count(row.age, "day") + " ago", "impact");
      if (row.usedBy.length) age.append(element("small", "Required by " + row.usedBy.length));
      button.append(left, element("span", row.queue, row.queue), signal, age);
      button.onclick = () => inspect(row);
      return button;
    }));
  }

  function inspect(row) {
    $("review-name").textContent = title(row);
    $("review-release").textContent = [release(row), row.engine, row.updated?.slice(0, 10), row.status !== "listed" && row.status].filter(Boolean).join(" · ");
    const body = $("evidence");
    body.replaceChildren(link("Open project", row.url));
    if (row.steam && row.updated) {
      const news = "https://store.steampowered.com/news/app/" + row.steam;
      body.append(element("p", "Since this listing was updated " + count(row.age, "day") +
        " ago, we found " + count(row.posts, "update post") + " and observed " +
        count(row.builds, "public build") + ". These can overlap."));
      if (row.build) body.append(element("p", "Latest public build " + row.build[1] + " · " + date(row.build[0])));
      if (row.latest.length) body.append(element("h3", "Latest update posts"));
      for (const [when, gid, name] of row.latest) body.append(link(date(when) + " · " + name, news + "/view/" + gid));
      body.append(link("Steam news", news), element("small",
        "Posts checked " + date(row.newsAt) + " · Builds checked " + date(row.buildAt)));
      if (row.partial) body.append(element("p", "History is incomplete or out of date. Counts may be low."));
    } else {
      body.append(element("p", "No Steam game or release date available for comparison."));
    }
    for (const [label, items] of [["Dependencies updated since release", row.changed], ["Required by", row.usedBy]]) {
      if (!items.length) continue;
      body.append(element("h3", label + " (" + items.length + ")"));
      for (const item of items) body.append(link(item.name, rows.find(other => other.page === item.page).url));
    }
    review.showModal();
    review.scrollTop = 0;
  }

  async function load() {
    rows = await api("/maintenance");
    rows.sort((a, b) => queues.indexOf(a.queue) - queues.indexOf(b.queue) ||
      Math.max(b.posts, b.builds) - Math.max(a.posts, a.builds) ||
      b.usedBy.length - a.usedBy.length || b.age - a.age || title(a).localeCompare(title(b)));
    render();
    message("");
  }

  function clear() {
    review.close();
    rows = [];
    queue = "All";
    for (const input of filters) input.value = "";
    for (const button of $("queues").children) button.lastChild.textContent = "";
    for (const id of ["review-name", "review-release", "evidence", "project-rows", "project-summary"])
      $(id).replaceChildren();
    $("maintenance").hidden = true;
  }
  for (const key of queues) {
    const button = element("button", key);
    button.value = key;
    button.append(element("span", ""));
    button.onclick = () => { queue = key; render(); };
    $("queues").append(button);
  }
  filters.forEach(input => input.oninput = render);
  $("reload-projects").onclick = () => run(load);
  $("dismiss").onclick = () => review.close();
  return { load, clear };
}
