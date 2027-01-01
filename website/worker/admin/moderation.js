import { maintenance } from "./maintenance.js";
import { roadmap } from "./roadmap.js";

const $ = (id) => document.getElementById(id);
const siteApi = document.body.dataset.api;
const projects = maintenance({ api, run, message });
const plan = roadmap({ api, run, message });
const statuses = ["Pending", "Requested", "Planned", "In progress", "Declined", "Closed"];
const active = ["Requested", "Planned", "In progress"];
let token = "";
let requests = [];
let games = [];
let matchingGames = [];
let pending;

function message(text, error = false) {
  $("message").textContent = text;
  $("message").classList.toggle("error", error);
}

function clearPreview() {
  if ($("image").src) URL.revokeObjectURL($("image").src);
  $("image").removeAttribute("src");
  $("caption").textContent = "";
}

function clearConfirmation() {
  $("target").replaceChildren();
  $("prompt").textContent = "";
  $("proceed").onclick = null;
}

function signOut() {
  pending?.abort();
  pending = null;
  token = "";
  requests = [];
  $("viewer").close();
  clearPreview();
  $("confirm").close();
  clearConfirmation();
  $("requests").replaceChildren();
  projects.clear();
  plan.clear();
  $("count").textContent = "";
  if (siteApi) $("title").textContent = "Project management";
  $("roadmap-toggle").hidden = true;
  $("collections-toggle").hidden = true;
  $("collection-review").close();
  $("collection-list").replaceChildren();
  $("maintenance-toggle").hidden = true;
  clearLibrary();
  showLibrary(false);
  $("search").value = $("filter").value = "";
  if ($("token")) $("token").value = "";
  $("logout").hidden = $("filters").hidden = $("library-toggle").hidden = true;
  $("login").hidden = false;
  busy(false);
  message("");
  ($("token") || $("owner-login")).focus();
}

function busy(value) {
  $("roadmap-toggle").inert = $("roadmap").inert = value;
  $("collections-toggle").inert = $("collection-list").inert = value;
  $("maintenance-toggle").inert = $("maintenance").inert = value;
  $("login").inert = $("requests").inert = $("filters").inert = value;
  $("library-toggle").inert = $("library").inert = $("library-filters").inert = value;
}

async function run(task) {
  if (pending) return;
  const controller = new AbortController();
  pending = controller;
  busy(true);
  message("Loading…");
  try {
    await task();
    $("collections-toggle").hidden = !siteApi || $("logout").hidden;
  } catch (error) {
    if (controller.signal.aborted) return;
    if ($("collection-review").open && error.status !== 401 && error.status !== 403) {
      $("collection-message").textContent = error.message;
    } else if ((!$("maintenance").hidden || !$("roadmap").hidden) && error.status !== 401 && error.status !== 403) {
      message(error.message, true);
    } else if (!$("library").hidden && error.status !== 401 && error.status !== 403) {
      message("Could not load your games. Select Refresh to try again.", true);
    } else if (!$("login").hidden && error.status !== 401 && error.status !== 403) {
      message(error.message, true);
    } else {
      signOut();
      message(error.message, true);
    }
  } finally {
    if (pending === controller) {
      pending = null;
      busy(false);
    }
  }
}

async function api(path, method = "GET", body) {
  const { signal } = pending;
  const headers = token ? { Authorization: "Bearer " + token } : {};
  if (body) headers["Content-Type"] = "application/json";
  const response = await fetch((siteApi ? siteApi + "/account/manage" : "/admin") + path, {
    method, headers, signal, body: JSON.stringify(body), cache: "no-store", redirect: "error",
    credentials: siteApi ? "include" : "omit",
  });
  if (!response.ok) {
    const data = await response.json().catch(() => ({}));
    signal.throwIfAborted();
    const error = new Error(data.error || "Could not load requests. Please try again.");
    error.status = response.status;
    throw error;
  }
  if (path === "/library/steam") {
    signal.throwIfAborted();
    return;
  }
  const data = path.endsWith("/screenshot") ? await response.blob() : await response.json();
  signal.throwIfAborted();
  return data;
}

async function refresh(note = "") {
  requests = await api("/requests");
  $("login").hidden = true;
  $("maintenance-toggle").hidden = false;
  $("logout").hidden = $("filters").hidden = $("library-toggle").hidden = false;
  render(note);
}

function change(item, body) {
  run(async () => {
    await api("/requests/" + item.id, body ? "PATCH" : "DELETE", body);
    // A successful change must not leave stale actions available if the refresh fails.
    requests = [];
    $("requests").replaceChildren();
    $("count").textContent = "";
    await refresh(body ? "Request updated." : "Request deleted.");
  }).then(() => {
    if (!$("filters").hidden) $("search").focus();
  });
}

function confirmAction(item, targets) {
  const merge = !!targets;
  $("prompt").textContent = (merge ? "Merge " : "Delete ") + item.name + "?";
  $("warning").textContent = merge
    ? "Unique votes move to the selected game. This report and its screenshot are permanently deleted."
    : "This permanently deletes the request, its votes and its screenshot.";
  $("target").hidden = !merge;
  if (merge) {
    $("target").add(new Option("Choose a game", ""));
    for (const game of targets) $("target").add(new Option(game.name + " (#" + game.id + ")", game.id));
  }
  $("proceed").textContent = merge ? "Merge" : "Delete";
  $("proceed").disabled = merge;
  $("proceed").onclick = () => {
    const body = merge ? { mergeInto: Number($("target").value) } : undefined;
    $("confirm").close();
    change(item, body);
  };
  $("confirm").showModal();
}

async function preview(item) {
  const blob = await api("/requests/" + item.id + "/screenshot");
  if (blob.type !== "image/jpeg") throw new Error("Unsupported screenshot format.");
  $("caption").textContent = item.name;
  $("image").src = URL.createObjectURL(blob);
  $("viewer").showModal();
  message("");
}

function stale(date) {
  return Date.now() - Date.parse(date) > 48 * 60 * 60 * 1000;
}

function ownership(label, match) {
  const names = { exact: "In your library", possible: "Possible match", missing: "Not found in library" };
  if (!match?.syncedAt || !Object.hasOwn(names, match.status)) {
    label.textContent = match?.syncedAt ? "Library unavailable" : "Library not synced";
    return;
  }
  label.classList.add(match.status);
  label.textContent = [names[match.status], ...match.stores].join(" · ");
  if (stale(match.syncedAt)) label.textContent += " · Sync overdue";
}

function row(item) {
  const details = $("row").content.firstElementChild.cloneNode(true);
  const find = (selector) => details.querySelector(selector);
  find("summary bdi").textContent = item.name;
  ownership(find(".ownership"), item.ownership);
  find(".votes").textContent = item.votes.toLocaleString() + (item.votes === 1 ? " vote" : " votes");
  find(".status").textContent = item.status;
  find(".status").classList.toggle("pending", item.status === "Pending");
  find(".resolution").textContent = item.resolution;
  find(".anti-cheat").textContent = "Anti-cheat · " + (item.antiCheat ?? "Not asked");
  find(".problem").textContent = item.problem;
  find(".fixes").hidden = !item.fixes;
  find(".fixes p").textContent = item.fixes;
  find("time").dateTime = item.createdAt;
  find("time").textContent = new Date(item.createdAt).toLocaleDateString();
  if (URL.canParse(item.store)) {
    const url = new URL(item.store);
    if (url.protocol === "https:" && !url.username && !url.password) {
      find("a").href = url.href;
      find("a").textContent = url.hostname;
    }
  }
  find(".preview").hidden = !item.screenshot;
  find(".preview").onclick = () => run(() => preview(item));
  const status = find("select");
  for (const value of statuses) status.add(new Option(value));
  status.value = item.status === "Pending" ? "Requested" : item.status;
  status.onchange = () => {
    find(".save").disabled = status.value === item.status;
    find(".save").textContent = item.status === "Pending" && status.value === "Requested" ? "Approve" : "Save status";
  };
  status.onchange();
  find(".save").onclick = () => change(item, { status: status.value });
  find(".remove").onclick = () => confirmAction(item);
  find(".merge").onclick = () => {
    const targets = requests.filter((other) => other.id !== item.id && active.includes(other.status));
    if (targets.length) confirmAction(item, targets);
    else message("Approve another game first to merge this request into it.");
  };
  return details;
}

function render(note = "") {
  const query = $("search").value.trim().toLowerCase();
  const status = $("filter").value;
  const matches = requests.filter((item) =>
    (!status || item.status === status) && item.name.toLowerCase().includes(query));
  $("count").textContent = matches.length.toLocaleString();
  $("requests").replaceChildren(...matches.map(row));
  message(note || (matches.length ? "" : requests.length ? "No matching requests." : "No requests yet."));
}

function showLibrary(show) {
  if (!$("roadmap").hidden && location.hash === "#roadmap" && $("login").hidden)
    history.replaceState(null,"",location.pathname + location.search);
  $("roadmap").hidden = true;
  $("roadmap-toggle").textContent = "Roadmap";
  $("maintenance").hidden = true;
  $("maintenance-toggle").textContent = "Maintenance";
  $("library").hidden = $("library-filters").hidden = !show;
  $("filters").hidden = $("requests").hidden = show;
  $("title").textContent = show ? "My Games" : "Game requests";
  $("library-toggle").textContent = show ? "Game requests" : "My Games";
  $("count").textContent = "";
}

function clearLibrary() {
  games = [];
  matchingGames = [];
  $("library-search").value = $("sync").textContent = "";
  $("store").replaceChildren(new Option("All stores", ""));
  $("games").tBodies[0].replaceChildren();
  $("games").hidden = $("more").hidden = true;
}

function showSync(source, syncedAt) {
  const label = document.createElement("span");
  label.textContent = source + " · ";
  if (!syncedAt) {
    label.textContent += "Not synced";
  } else {
    const date = new Date(syncedAt).toLocaleString(undefined, { dateStyle: "medium", timeStyle: "short" });
    label.textContent += "Last synced " + date;
    if (stale(syncedAt)) {
      label.className = "stale";
      label.textContent += " · Sync overdue";
    }
  }
  $("sync").append(label);
}

async function refreshLibrary() {
  const store = $("store").value;
  const search = $("library-search").value;
  clearLibrary();
  $("count").textContent = "";
  $("library-search").disabled = $("store").disabled = true;
  const library = await api("/library");
  showSync("Steam", library.steamSyncedAt);
  showSync("Playnite", library.playniteSyncedAt);
  if (!library.steamSyncedAt && !library.playniteSyncedAt) {
    message("No games synced yet. Select Sync Steam or update your library in Playnite to get started.");
    return;
  }
  const { compare } = new Intl.Collator(undefined, { numeric: true });
  games = library.games.sort((a, b) => compare(a.name, b.name) || compare(a.store, b.store));
  const stores = new Set(games.map(game => game.store));
  for (const name of Array.from(stores).sort()) $("store").add(new Option(name));
  if (stores.has(store)) $("store").value = store;
  $("library-search").value = search;
  $("library-search").disabled = $("store").disabled = false;
  filterGames();
}

function filterGames() {
  const query = $("library-search").value.trim().toLowerCase();
  const store = $("store").value;
  matchingGames = games.filter(game => (!store || game.store === store) && game.name.toLowerCase().includes(query));
  $("count").textContent = matchingGames.length.toLocaleString();
  $("games").tBodies[0].replaceChildren();
  $("games").hidden = !matchingGames.length;
  message(matchingGames.length ? "" : games.length ? "No matching games." : "No games in your library.");
  moreGames();
}

function moreGames() {
  const body = $("games").tBodies[0];
  const start = body.rows.length;
  for (const game of matchingGames.slice(start, start + 100)) {
    const row = body.insertRow();
    const name = row.insertCell();
    name.dir = "auto";
    name.textContent = game.name;
    row.insertCell().textContent = game.store;
  }
  $("more").hidden = body.rows.length >= matchingGames.length;
  if (start) {
    body.rows[start].tabIndex = -1;
    body.rows[start].focus();
  }
}

async function openMaintenance() {
  clearLibrary();
  showLibrary(false);
  $("title").textContent = "Maintenance";
  $("filters").hidden = $("requests").hidden = $("login").hidden = true;
  $("logout").hidden = $("library-toggle").hidden = $("maintenance-toggle").hidden = false;
  $("maintenance-toggle").textContent = "Game requests";
  $("maintenance").hidden = false;
  $("roadmap-toggle").hidden = !siteApi;
  await projects.load();
}

async function openRoadmap() {
  clearLibrary();
  showLibrary(false);
  history.replaceState(null,"","#roadmap");
  $("filters").hidden = $("requests").hidden = $("login").hidden = true;
  $("logout").hidden = $("library-toggle").hidden = $("maintenance-toggle").hidden = false;
  $("roadmap").hidden = $("roadmap-toggle").hidden = false;
  $("roadmap-toggle").textContent = "Game requests";
  $("title").textContent = "Roadmap";
  await plan.load();
}

$("roadmap-toggle").onclick = () => run(async () => {
  if ($("roadmap").hidden) return openRoadmap();
  showLibrary(false);
  await refresh();
});

$("maintenance-toggle").onclick = () => run(async () => {
  if ($("maintenance").hidden) return openMaintenance();
  showLibrary(false);
  await refresh();
});
$("library-toggle").onclick = async () => {
  const opening = $("library").hidden;
  showLibrary(opening);
  if (!opening) clearLibrary();
  await run(opening ? refreshLibrary : refresh);
  if (!$("login").hidden) return;
  if (opening && $("library-search").disabled) $("library-refresh").focus();
  else $(opening ? "library-search" : "search").focus();
};
$("library-refresh").onclick = async () => {
  await run(refreshLibrary);
  if (!$("library").hidden) $("library-refresh").focus();
};
$("steam-sync").onclick = async () => {
  await run(async () => {
    message("Syncing Steam…");
    try {
      await api("/library/steam", "POST");
    } catch (error) {
      if (error.status === 401 || error.status === 403 || error.name === "AbortError") throw error;
      message("Could not sync Steam. Try again later.", true);
      return;
    }
    await refreshLibrary();
  });
  if (!$("library").hidden) $("steam-sync").focus();
};
$("library-search").oninput = $("store").onchange = filterGames;
$("more").onclick = moreGames;

for (const status of statuses) $("filter").add(new Option(status));
$("filter").onchange = $("search").oninput = () => render();
$("refresh").onclick = () => run(() => refresh());
if (siteApi) {
  $("owner-login").href = "/#manage";
  $("owner-login").onclick = event => {
    event.preventDefault();
    run(async () => {
      const { signIn } = await import("../github-login.js");
      await signIn(document.body.dataset.client, location.hash === "#roadmap" ? "#manage-roadmap" : "#manage");
    });
  };
  $("title").textContent = "Project management";
  if (window.top === window.self) {
    try {
      token = sessionStorage.getItem("uwf-session");
    } catch {
      message("Allow session storage for GitHub sign-in.", true);
    }
    run(async () => {
      if ((await api("/session")).remembered) token = "";
      else if (!token) return message("");
      if (location.hash === "#roadmap") await openRoadmap();
      else await openMaintenance();
    });
    window.addEventListener("storage", event => {
      if (event.key === "uwf-site-login" && event.newValue) {
        sessionStorage.removeItem("uwf-session");
        location.reload();
      }
      if (event.key === "uwf-owner-logout") {
        sessionStorage.removeItem("uwf-session");
        signOut();
      }
    });
  } else {
    $("login").hidden = true;
    message("Open the dashboard in its own tab.");
  }
} else $("login").onsubmit = async (event) => {
  event.preventDefault();
  token = $("token").value.trim();
  $("token").value = "";
  await run(() => refresh());
  if (!$("filters").hidden) $("search").focus();
};
$("logout").onclick = async () => {
  const session = token;
  signOut();
  if (!siteApi) return;
  sessionStorage.removeItem("uwf-session");
  try {
    const response = await fetch(siteApi + "/account/logout", {
      method: "POST", headers: session ? { Authorization: "Bearer " + session } : {},
      credentials: "include", redirect: "error",
    });
    if (!response.ok && response.status !== 401) throw new Error();
  } catch {
    message("Could not confirm sign-out. Check your connection and try again.", true);
  } finally {
    localStorage.removeItem("uwf-site-login");
    localStorage.setItem("uwf-owner-logout", crypto.randomUUID());
  }
};
window.addEventListener("pageshow", event => {
  if (siteApi && event.persisted) location.reload();
});
window.addEventListener("pagehide", signOut);
$("target").onchange = () => { $("proceed").disabled = !$("target").value; };
$("cancel").onclick = () => $("confirm").close();
$("confirm").onclose = clearConfirmation;
$("viewer").onclose = clearPreview;
$("close").onclick = () => $("viewer").close();
$("image").onerror = () => {
  $("viewer").close();
  message("Could not display the screenshot.", true);
};

$("collection-close").onclick = () => $("collection-review").close();
$("collections-toggle").onclick = () => run(loadCollections);

async function loadCollections() {
  const list = $("collection-list");
  const status = $("collection-message");
  list.replaceChildren();
  status.textContent = "Loading…";
  if (!$("collection-review").open) $("collection-review").showModal();
  const {mine} = await api("/collections");
  message("");
  status.textContent = mine.filter(row=>row.state==="submitted").length + " awaiting review · " +
    mine.filter(row=>row.live).length + " published";
  function add(parent,tag,text="") {
    const el = document.createElement(tag);
    el.textContent = text;
    parent.append(el);
    return el;
  }
  for (const row of mine) {
    const entry = add(list,"details");
    const submitted = row.state === "submitted";
    const item = submitted ? row.draft : row.live;
    const label = submitted ? "Review" : row.featured ? "Featured" : "Published";
    add(entry,"summary",label+" · "+item.game+" · "+item.title+" · @"+item.login);
    function preview(data,issues) {
      add(entry,"p",data.description);
      if (data.configuration) add(entry,"p","Recommended settings\n"+data.configuration);
      const picks = add(entry,"ul");
      for (const key of new Set([...data.pages,...Object.keys(row.names)])) {
        const li = add(picks,"li");
        const link = add(li,"a",row.names[key] || key);
        if (!data.pages.includes(key)) add(li,"span"," · dependency");
        link.href = "/mods/?mod="+encodeURIComponent(key.slice(4));
        link.target = "_blank";
        link.rel = "noopener noreferrer";
      }
      if (issues.length) add(entry,"strong","Check changed or unavailable listings · "+
        issues.map(key=>row.names[key] || key).join(", "));
    }
    preview(item,submitted ? row.issues : row.liveIssues);
    if (row.live) {
      const live = add(entry,"a","View published collection ↗");
      live.href = "/mods/?collection="+row.id;
      live.target = "_blank";
      live.rel = "noopener noreferrer";
      if (submitted && row.liveIssues.length) add(entry,"p","The published version needs a dependency check.");
    }
    const note = add(entry,"textarea");
    note.placeholder = "Feedback for the creator";
    note.setAttribute("aria-label",note.placeholder);
    note.maxLength = 600;
    const actions = add(entry,"div");
    function action(key,text) {
      const button = add(actions,"button",text);
      button.onclick = () => {
        if (key==="changes" && !note.value.trim()) { note.focus(); status.textContent="Enter the changes you want first."; return; }
        if (["approve","unpublish","reject"].includes(key) && !window.confirm(text+" “"+(key==="unpublish" ? row.live.title : item.title)+"”?")) return;
        run(async()=>{
          await api("/collections","POST",{id:row.id,revision:row.revision,action:key,feedback:note.value});
          await loadCollections();
        });
      };
    }
    if (submitted) {
      action("approve","Approve and publish");
      action("changes","Request changes");
      action("reject","Reject");
    }
    if (row.live) {
      action("feature",row.featured ? "Remove feature" : "Feature");
      action("unpublish","Unpublish");
    }
  }
}
