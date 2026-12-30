const $ = (id) => document.getElementById(id);
const paths = {
  bookmark: "M6 21V5a2 2 0 0 1 2-2h8a2 2 0 0 1 2 2v16l-6-4Z",
  thumb: "M7 10H3v11h4zm0 0 5-8a3 3 0 0 1 3 3l-1 4h5a2 2 0 0 1 2 2.5l-2 8A2 2 0 0 1 17 21H7",
  heart: "M20.8 4.6a5.5 5.5 0 0 0-7.8 0l-1 1-1-1A5.5 5.5 0 1 0 3.2 12L12 21l8.8-9a5.5 5.5 0 0 0 0-7.4Z",
  github:
    "M9 22v-3c-3 .9-4 .1-5-2m11 5v-3.5c0-1-.3-1.6-.9-2.2 3.3-.4 6.9-1.6 6.9-7 0-1.3-.5-2.5-1.4-3.4.2-1.1.2-2.4-.3-3.6-1.2-.2-2.8.5-4 1.3a13 13 0 0 0-6.6 0c-1.2-.8-2.8-1.5-4-1.3-.5 1.2-.5 2.5-.3 3.6A5 5 0 0 0 3 9.3c0 5.4 3.6 6.6 6.9 7-.6.6-.9 1.2-.9 2.2V22",
  search: "M18 10.5A7.5 7.5 0 1 1 3 10.5a7.5 7.5 0 1 1 15 0ZM16 16l5 5",
  sort: "M3 7l4-4 4 4M7 3v18M13 17l4 4 4-4M17 21V3",
  list: "M3 5h2m4 0h12M3 12h2m4 0h12M3 19h2m4 0h12",
  grid: "M3 3h7v7H3zM14 3h7v7h-7zM3 14h7v7H3zM14 14h7v7h-7z",
  x: "M6 6l12 12M6 18 18 6",
  left: "M15 6l-6 6 6 6",
  right: "M9 6l6 6-6 6",
  down: "M6 9l6 6 6-6",
  download: "M12 3v12m-5-5 5 5 5-5M4 15v4a1 1 0 0 0 1 1h14a1 1 0 0 0 1-1v-4",
  external: "M14 3h7v7m0-7L10 14M10 5H5a2 2 0 0 0-2 2v12a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-5",
};

const catalog = $("cards");
const query = $("query");
const modal = $("detail");
const bookmarkKey = "uwf-bookmarks";
const heroKey = "uwf-last-hero";
const fallback = "assets/landscape.svg";
const downloads = (game) => (game.approximate ? "≈" : "") + game.downloads.toLocaleString("en-US");
const dateFormat = new Intl.DateTimeFormat("en-GB", { year: "numeric", month: "short", day: "numeric" });
const normalize = (value) =>
  value
    .normalize("NFKD")
    .toLowerCase()
    .replace(/[^\p{L}\p{N}]/gu, "");
const pressed = (button, active) => button.setAttribute("aria-pressed", active);
const saved = new Set();
let view = "all";
let requests;
let board;
let loading;
let lastHero;
let current;
let position = 0;

// Prepare icons once before cloning the templates.
for (const root of [document, $("card").content, $("requestRow").content]) {
  for (const icon of root.querySelectorAll("[data-i]")) {
    const key = icon.dataset.i;
    const size = { search: 22, download: 15, external: 15 }[key] || 18;
    icon.innerHTML =
      '<svg aria-hidden="true" width="' +
      size +
      '" height="' +
      size +
      '" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round" stroke-linecap="round"><path d="' +
      paths[key] +
      '"/></svg>';
  }
}

try {
  lastHero = localStorage.getItem(heroKey);
  const names = JSON.parse(localStorage.getItem(bookmarkKey) || "[]");
  if (Array.isArray(names)) {
    for (const game of games) if (names.includes(game.name)) saved.add(game.name);
  }
} catch {
  // Bookmarks remain available during this visit if storage is disabled.
}

function artwork(img, url, onFailure) {
  img.onerror = () => {
    img.onerror = null;
    img.src = fallback;
    img.alt = "";
    onFailure?.();
  };
  img.src = url || fallback;
}

const featured = games.filter((game) => game.hero && !game.retired);
let slide = randomSlide();

function randomSlide() {
  const choices = featured.filter((game) => game.hero !== lastHero);
  if (!choices.length) return 0;
  const pick = choices[Math.floor(Math.random() * choices.length)];
  return featured.indexOf(pick);
}

function hero(step) {
  if (!featured.length) return;
  slide = (slide + step + featured.length) % featured.length;
  const game = featured[slide];
  artwork($("back"), game.hero);
  try {
    localStorage.setItem(heroKey, game.hero);
  } catch {
    // The next visit can still pick a random image if storage is disabled.
  }
  $("featured").querySelector("span").textContent = game.name;
  $("featured").onclick = () => details(game);
  $("prev").hidden = $("next").hidden = featured.length === 1;
  document.querySelector(".carousel").hidden = false;
}
$("prev").onclick = () => hero(-1);
$("next").onclick = () => hero(1);
hero(0);

function setBookmark(button, game) {
  pressed(button, saved.has(game.name));
  button.setAttribute("aria-label", "Save " + game.name);
  button.onclick = () => {
    if (saved.has(game.name)) saved.delete(game.name);
    else saved.add(game.name);
    try {
      localStorage.setItem(bookmarkKey, JSON.stringify([...saved]));
    } catch {
      // A disabled or full local store should not prevent browsing.
    }
    $("total").textContent = saved.size || "";
    pressed(button, saved.has(game.name));
    pressed(cards.get(game).querySelector(".mark"), saved.has(game.name));
    if (view === "saved" && !modal.open) refreshSaved();
  };
}

function card(game) {
  const article = $("card").content.firstElementChild.cloneNode(true);
  const button = article.querySelector(".game");
  const time = article.querySelector("time");
  const date = dateFormat.format(new Date(game.updated));
  artwork(article.querySelector("img"), game.cover);
  button.title = game.name;
  button.onclick = () => details(game);
  article.querySelector(".name").textContent = game.name;
  article.querySelector(".dl span").textContent = downloads(game);
  time.dateTime = game.updated;
  time.title = "Last updated " + date;
  time.textContent = date;
  article.querySelector(".retired").hidden = !game.retired;
  button.setAttribute(
    "aria-label",
    game.name +
      ", " +
      downloads(game) +
      " downloads, updated " +
      date +
      (game.retired ? ", retired" : ""),
  );
  setBookmark(article.querySelector(".mark"), game);
  return article;
}

// Reuse the same image elements when searching or sorting.
const cards = new Map(games.map((game) => [game, card(game)]));
const orderBy = {
  name: (a, b) => a.name.localeCompare(b.name, "en", { numeric: true }),
  popular: (a, b) => Number(!!a.retired) - Number(!!b.retired) || b.downloads - a.downloads,
  newest: (a, b) => b.updated.localeCompare(a.updated),
};

function requestRow(request) {
  const row = $("requestRow").content.firstElementChild.cloneNode(true);
  row.querySelector("bdi").textContent = request.name;
  row.querySelector("small").textContent = request.status;
  const votes = request.votes.toLocaleString("en-US");
  row.querySelector(".votes span").textContent = votes;
  row.querySelector(".votes").setAttribute("aria-label", votes + (request.votes === 1 ? " vote" : " votes"));
  const link = row.querySelector("a");
  if (request.id) {
    link.remove();
    board.bindVote(row.querySelector("button"), request);
    return row;
  }
  const action = request.status === "Declined" ? "View on GitHub" : "Vote on GitHub";
  link.href = "https://github.com/p1xel8ted/UltrawideFixes/issues/" + request.number;
  link.querySelector("span").textContent = action;
  link.setAttribute("aria-label", action + " for " + request.name);
  return row;
}

async function loadRequests() {
  let github;
  try {
    const response = await fetch("requests.json", { signal: AbortSignal.timeout(8000) });
    github = response.ok ? await response.json() : null;
  } catch {
    github = null;
  }
  requests = Array.isArray(github) ? github : null;
  if ($("requestPanel").dataset.api) {
    try {
      const { connect } = await import("./requests.js");
      board = await connect(games, normalize, () => requests, () => {
        requests.sort((a, b) => b.votes - a.votes || (a.id || a.number) - (b.id || b.number));
        draw();
      });
      requests = [...board.items, ...(requests || [])].sort((a, b) => b.votes - a.votes);
    } catch {
      // Keep the GitHub form and issue list available during an outage.
      board = null;
    }
  }
  if (view === "requests" || !$("empty").hidden) draw();
}

function requestURL(term) {
  const url = new URL($("newRequest").href);
  if (term && query.value.length <= 200) url.searchParams.set("title", "[Game request] " + query.value.trim());
  return url.href;
}

function drawRequests(term, matches) {
  const existing = term && games.find((game) => normalize(game.name) === term || normalize(game.tag) === term);
  const duplicate = matches.some((request) => normalize(request.name) === term);
  $("heading").textContent = view === "requests" ? "Requested games" : "Matching requests";
  $("count").textContent = requests ? matches.length : "";
  $("requestPanel").hidden = false;
  $("requestGame").href = requestURL(term);
  $("requestGame").hidden = !!existing || duplicate;
  $("existingGame").hidden = !existing;
  $("existingGame").onclick = existing ? () => details(existing) : null;
  $("openRequests").hidden = requests !== null;
  $("requestList").replaceChildren(...matches.map(requestRow));

  let message = "To vote, add a thumbs-up to the original GitHub post. Vote counts refresh every six hours.";
  if (board) message = "Vote for the games you’d like to play in ultrawide. Votes are saved per browser.";
  if (existing) message = "This game is already in the library.";
  else if (requests === undefined) message = "Loading requests…";
  else if (requests === null) message = "The request list is unavailable.";
  else if (!matches.length) message = term
    ? "No matching requests."
    : board ? "No open requests yet. Request a game to get started."
    : "No open requests yet. Sign in to GitHub to request an ultrawide fix.";
  $("requestMessage").textContent = message;
}

function draw() {
  const term = normalize(query.value);
  const onlySaved = view === "saved";
  const matches = view === "requests" ? [] : games.filter(
    (game) =>
      (!onlySaved || saved.has(game.name)) &&
      (!term || normalize(game.name).includes(term) || normalize(game.tag).includes(term)),
  );
  const compare = orderBy[$("order").value];
  matches.sort((a, b) => compare(a, b) || orderBy.name(a, b));
  $("total").textContent = saved.size || "";
  $("clear").hidden = !query.value;
  document.querySelector("kbd").hidden = !!query.value;
  catalog.replaceChildren(...matches.map((game) => cards.get(game)));
  $("options").hidden = !matches.length;
  $("empty").hidden = true;
  $("requestPanel").hidden = true;
  $("requestGame").hidden = true;
  $("newRequest").hidden = !matches.length;

  // When the library has no fix, offer an existing request before suggesting a new one.
  if (!onlySaved && !matches.length) {
    loading ??= loadRequests();
    const pending = requests?.filter((request) => normalize(request.name).includes(term)) || [];
    if (view === "requests" || pending.length) {
      drawRequests(term, pending);
      return;
    }
  }

  $("heading").textContent = onlySaved ? "Saved games" : term ? "Search results" : "Game library";
  $("count").textContent = matches.length;
  if (matches.length) return;
  $("empty").hidden = false;
  $("suggest").hidden = onlySaved;
  $("suggest").href = requestURL(term);
  const none = onlySaved && !saved.size;
  $("empty").querySelector("h3").textContent = none ? "No saved games" : "No matching games";
  $("empty").querySelector("p").textContent = none
    ? "Use the bookmark on a game to save it in this browser."
    : "Try another title or clear the search.";
}

function refreshSaved() {
  draw();
  (catalog.querySelector(".mark") || $("restore")).focus();
}

function mode() {
  view = location.hash === "#requests" ? "requests" : location.hash === "#saved" ? "saved" : "all";
  for (const id of ["all", "saved", "requests"]) pressed($(id), view === id);
  query.placeholder = view === "requests" ? "Search requested games" : "Search for a game";
  query.setAttribute("aria-label", query.placeholder);
  query.value = "";
  draw();
}

query.oninput = draw;
query.onkeydown = (event) => {
  if (event.key === "Enter") {
    event.preventDefault();
    const first = document.querySelector(
      "#cards .game, #requestPanel:not([hidden]) :is(button, a):not([hidden]), #empty:not([hidden]) #suggest:not([hidden])",
    );
    (first || $("requestGame")).focus();
  }
};
$("clear").onclick = () => {
  query.value = "";
  draw();
  query.focus();
};
$("order").onchange = draw;
$("restore").onclick = () => {
  $("all").click();
  query.focus();
};
for (const id of ["all", "saved", "requests"]) {
  $(id).onclick = () => {
    if (view === id) mode();
    else location.hash = id === "all" ? "" : id;
  };
}
window.addEventListener("hashchange", mode);
$("backToTop").onclick = (event) => {
  event.preventDefault();
  window.scrollTo(0, 0);
  $(view).focus();
};
for (const toggle of document.querySelectorAll("#projects button[aria-controls]")) {
  toggle.onclick = () => {
    toggle.setAttribute("aria-expanded", String(toggle.getAttribute("aria-expanded") !== "true"));
  };
}
for (const view of ["grid", "list"]) {
  $(view).onclick = () => {
    catalog.classList.toggle("rows", view === "list");
    pressed($("list"), view === "list");
    pressed($("grid"), view === "grid");
  };
}

function show(step) {
  const n = current.images.length;
  position = n ? (position + step + n) % n : 0;
  const shot = $("shot");
  const counter = $("position");
  shot.alt = current.name + (n ? " screenshot " + (position + 1) : " cover");
  if (!n && !current.cover) shot.alt = "";
  counter.textContent = position + 1 + " / " + n;
  counter.hidden = $("before").hidden = $("after").hidden = n < 2;
  artwork(shot, n ? current.images[position] : current.cover, () => {
    if (!n) return;
    counter.hidden = false;
    counter.textContent = "Screenshot unavailable";
    if (current.cover) artwork(shot, current.cover);
  });
}

function details(game) {
  current = game;
  position = 0;
  $("title").textContent = game.name;
  setBookmark(modal.querySelector(".mark"), game);
  $("meta").textContent = [
    game.engine,
    game.loader,
    downloads(game) + " downloads",
    dateFormat.format(new Date(game.updated)),
  ]
    .filter(Boolean)
    .join(" · ");
  $("features").replaceChildren(
    ...game.features.map((feature) => {
      const item = document.createElement("li");
      item.textContent = feature;
      return item;
    }),
  );
  $("release").href =
    "https://github.com/p1xel8ted/UltrawideFixes/releases/tag/" + encodeURIComponent(game.tag);
  $("release").querySelector("span").textContent = game.retired
    ? "View retirement notes"
    : "View release on GitHub";
  show(0);
  modal.showModal();
  modal.scrollTop = 0;
}

$("before").onclick = () => show(-1);
$("after").onclick = () => show(1);
$("close").onclick = () => modal.close();
modal.onclose = () => {
  if (view === "saved" && !saved.has(current.name)) refreshSaved();
};
modal.onclick = (event) => {
  if (event.target !== modal) return;
  const box = modal.getBoundingClientRect();
  if (
    event.clientX < box.left ||
    event.clientX > box.right ||
    event.clientY < box.top ||
    event.clientY > box.bottom
  )
    modal.close();
};
document.onkeydown = (event) => {
  if (event.ctrlKey || event.metaKey || event.altKey) return;
  if (document.querySelector("dialog:not(#detail)[open]")) return;
  if (modal.open) {
    if (event.key === "ArrowLeft") show(-1);
    if (event.key === "ArrowRight") show(1);
  } else if (event.key === "/" && event.target !== query) {
    event.preventDefault();
    query.focus();
  }
};
mode();
if ($("requestPanel").dataset.api) {
  for (const id of ["newRequest", "requestGame", "suggest"]) {
    const link = $(id);
    link.onclick = async (event) => {
      if (board === null) return;
      event.preventDefault();
      loading ??= loadRequests();
      await loading;
      if (board) board.open(link.href, id === "newRequest" ? "" : query.value.trim());
      else {
        link.textContent = "Request on GitHub";
        link.focus();
      }
    };
  }
}
