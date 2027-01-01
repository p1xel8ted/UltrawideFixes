const $ = (id) => document.getElementById(id);
const params = new URLSearchParams(location.search);
const returning = params.has("state") && (params.has("code") || params.has("error"));
// Keep temporary authorization parameters out of game links and browser history.
if (returning) history.replaceState(null, "", location.pathname + location.hash);
let profile;
const paths = {
  bell: "M18 8a6 6 0 0 0-12 0c0 7-3 7-3 9h18c0-2-3-2-3-9M10 21h4",
  link: "M10 13a5 5 0 0 0 7 0l4-4a5 5 0 0 0-7-7l-2 2m2 7a5 5 0 0 0-7 0l-4 4a5 5 0 0 0 7 7l2-2",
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
const detail = $("detail");
const notes = $("notes");
const viewer = $("viewer");
const homeTitle = document.title;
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
let browse;
let shots = [];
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
  linkGame($("featured"), game);
  $("prev").hidden = $("next").hidden = featured.length === 1;
  document.querySelector(".carousel").hidden = false;
}
$("prev").onclick = () => hero(-1);
$("next").onclick = () => hero(1);
hero(0);

function setBookmark(button, game) {
  pressed(button, saved.has(game.name));
  button.setAttribute("aria-label", "Save " + game.name);
  button.onclick = async () => {
    const active = !saved.has(game.name);
    if (profile?.account) {
      button.disabled = true;
      try {
        await profile.save(game.page, active);
      } catch (error) {
        profile.report(error);
        return;
      } finally {
        button.disabled = false;
      }
    }
    if (active) saved.add(game.name);
    else saved.delete(game.name);
    if (!profile?.account) {
      try {
        localStorage.setItem(bookmarkKey, JSON.stringify([...saved]));
      } catch {
        // A disabled or full local store should not prevent browsing.
      }
    }
    $("total").textContent = saved.size || "";
    if (current === game) pressed($("saveFix"), active);
    pressed(cards.get(game).querySelector(".mark"), active);
    if (view === "saved" && detail.hidden) refreshSaved();
  };
}

const emoji = {
  "+1": ["👍", "Thumbs up"], heart: ["❤️", "Heart"], hooray: ["🎉", "Celebrate"], rocket: ["🚀", "Rocket"],
  eyes: ["👀", "Eyes"], laugh: ["😄", "Laugh"], confused: ["😕", "Confused"], "-1": ["👎", "Thumbs down"],
};

function cardReactions(article, github = {}, local = {}) {
  const link = article.querySelector(".game");
  const totals = document.createElement("span");
  totals.className = "card-reactions";
  const labels = [];
  for (const [key, [icon, name]] of Object.entries(emoji)) {
    const count = (github[key] || 0) + (local[key] || 0);
    if (!count) continue;
    const item = document.createElement("span");
    item.textContent = icon + " " + count.toLocaleString("en-US");
    totals.append(item);
    labels.push(name + " " + count);
  }
  link.querySelector(".card-reactions")?.remove();
  if (labels.length) {
    link.querySelector(".copy").append(totals);
    link.setAttribute("aria-description", labels.join(", "));
  } else {
    link.removeAttribute("aria-description");
  }
}

function card(game) {
  const article = $("card").content.firstElementChild.cloneNode(true);
  const button = article.querySelector(".game");
  const time = article.querySelector("time");
  const date = dateFormat.format(new Date(game.updated));
  artwork(article.querySelector("img"), game.cover);
  button.title = game.name;
  linkGame(button, game);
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
  if (game.reactions) cardReactions(article, game.reactions);
  setBookmark(article.querySelector(".mark"), game);
  return article;
}

// Reuse the same image elements when searching or sorting.
const cards = new Map(games.map((game) => [game, card(game)]));
let requestedCardCounts = false;
const refreshedCards = new Set();

async function loadCardReactions() {
  const api = $("requestPanel").dataset.api;
  if (requestedCardCounts || !api || location.protocol === "file:") return;
  requestedCardCounts = true;
  try {
    const response = await fetch(api + "/reactions", { signal: AbortSignal.timeout(8000) });
    if (!response.ok) return;
    const { games: counts } = await response.json();
    for (const [game, article] of cards) {
      // A newer count from an opened game takes precedence over the library snapshot.
      if (counts[game.page] && !refreshedCards.has(game)) {
        cardReactions(article, game.reactions, counts[game.page]);
      }
    }
  } catch {
    // The GitHub totals are already in the catalog.
  }
}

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
  if (existing) linkGame($("existingGame"), existing);
  $("openRequests").hidden = requests !== null;
  $("requestList").replaceChildren(...matches.map(requestRow));

  let message = "To vote, add a thumbs-up to the original GitHub post. Vote counts refresh every six hours.";
  if (board) message = "Vote for the games you’d like to play in ultrawide. " +
    (profile?.account ? "Votes are saved to your account." : "Votes are saved per browser.");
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
  if (!detail.hidden) return;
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
  if (matches.length) loadCardReactions();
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
    ? (profile?.account ? "Use the bookmark on a game to save it to your account." : "Use the bookmark on a game to save it in this browser.")
    : "Try another title or clear the search.";
}

function refreshSaved() {
  draw();
  (catalog.querySelector(".mark") || $("restore")).focus();
}

// The account homepage uses a project-relative <base>. Navigation stays at the visible address.
function gameURL(game) {
  return new URL("#game/" + game.page, location.href).href;
}

function ordinaryClick(event) {
  return !event.button && !event.ctrlKey && !event.shiftKey && !event.altKey && !event.metaKey;
}

function linkGame(link, game) {
  link.href = gameURL(game);
  link.onclick = (event) => {
    if (ordinaryClick(event)) browse = { link, game, href: location.href, top: window.scrollY };
  };
}

function mode() {
  if (viewer.open) viewer.close();
  const route = /^#game\/([^/]*)(?:\/(.*))?$/.exec(location.hash);
  if (route) {
    const game = games.find(g => g.page === route[1]);
    if (!detail.hidden && current === game && game) {
      jump(decodeSection(route[2]));
      return;
    }
    openGame(game);
    return;
  }
  const restore = !detail.hidden && browse?.href === location.href;
  current = null;
  detail.hidden = true;
  notes.replaceChildren();
  document.title = homeTitle;
  view = location.hash === "#requests" ? "requests" : location.hash === "#saved" ? "saved" : "all";
  for (const id of ["all", "saved", "requests"]) pressed($(id), view === id);
  query.placeholder = view === "requests" ? "Search requested games" : "Search for a game";
  query.setAttribute("aria-label", query.placeholder);
  if (!restore) query.value = "";
  draw();
  if (restore) {
    window.scrollTo(0, browse.top);
    (browse.link.isConnected && browse.link.offsetWidth ? browse.link : $(view)).focus({ preventScroll: true });
  } else {
    browse = null;
    window.scrollTo(0, 0);
  }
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
    if (view === id && detail.hidden) mode();
    else location.hash = id === "all" ? "" : id;
  };
}
window.addEventListener("hashchange", mode);
const modMenu = $("modMenu");
for (const event of ["click", "focusin"]) {
  document.addEventListener(event, (e) => {
    if (!modMenu.contains(e.target)) modMenu.open = false;
  });
}
modMenu.addEventListener("keydown", (event) => {
  if (event.key === "Escape" && modMenu.open) {
    modMenu.open = false;
    modMenu.querySelector("summary").focus();
  }
});
modMenu.querySelector("div").onclick = () => { modMenu.open = false; };
$("backToTop").onclick = (event) => {
  event.preventDefault();
  window.scrollTo(0, 0);
  (detail.hidden ? $(view) : $("title")).focus({ preventScroll: true });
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

function loadRelease(game) {
  return new Promise((resolve, reject) => {
    const script = document.createElement("script");
    script.src = "releases/" + game.page + ".js";
    script.onload = () => {
      script.remove();
      if (script.release) resolve(script.release);
      else reject();
    };
    script.onerror = () => {
      script.remove();
      reject();
    };
    document.head.append(script);
  });
}

function downloadLinks({ files, external, retired }) {
  if (retired) return;
  const panel = $("packages");
  if (files.length > 1) {
    const heading = document.createElement("h2");
    heading.textContent = "Downloads";
    panel.append(heading);
  }
  function download(label, url) {
    const link = document.createElement("a");
    link.href = url;
    link.rel = "noopener noreferrer";
    link.className = files.length > 1 ? "package" : "get-fix";
    const icon = document.querySelector("#card").content.querySelector(".dl i").cloneNode(true);
    link.append(icon);
    const text = document.createElement("span");
    for (const part of label.split(/(?<=_)/)) {
      if (text.firstChild) text.append(document.createElement("wbr"));
      text.append(part);
    }
    link.append(text);
    panel.append(link);
  }
  for (const file of files) {
    download(files.length === 1 ? "Download fix" : file.name, file.url);
    if (files.length === 1) {
      const name = document.createElement("small");
      name.textContent = file.name;
      panel.append(name);
    }
  }
  if (!files.length && external) download("Get on Nexus Mods", external);
}

const reactionsByPage = new Map();

function showCount(element, key, github, local) {
  const [icon, name] = emoji[key];
  const count = (github + (local || 0)).toLocaleString("en-US");
  const detail = local === undefined ? "GitHub only · View release" : "GitHub " + github + " · On this site " + local;
  element.textContent = icon + " " + count;
  element.dataset.breakdown = detail;
  element.setAttribute("aria-label", name + ", " + count + " total. " + detail);
}

async function showReactions(game, github) {
  const row = $("siteTotals");
  const choices = ["+1", "heart", "hooray", "rocket"];
  const online = $("requestPanel").dataset.api && location.protocol !== "file:";
  const signedIn = profile?.account;
  $("githubNotice").hidden = !signedIn;
  if (signedIn) $("githubNotice").textContent = "Public on GitHub as @" + signedIn.login;
  $("reactionPanel").hidden = false;
  row.setAttribute("aria-label", online ? "Reactions" : "GitHub reactions");
  function githubLinks(onlyExtras) {
    for (const [id, count] of Object.entries(github)) {
      if (onlyExtras && choices.includes(id)) continue;
      const link = document.createElement("a");
      link.href = $("release").href;
      link.rel = "noopener noreferrer";
      showCount(link, id, count);
      row.append(link);
    }
  }
  if (!online) {
    row.replaceChildren();
    githubLinks(false);
    if (!row.childElementCount) row.textContent = "No reactions yet";
    return;
  }
  row.textContent = "Loading…";
  const page = game.page;
  const key = "uwf-reactions-" + page;
  let service, counts, selected;
  try {
    service = await import("./requests.js");
    const [local, remote] = await Promise.all([
      service.getReactions(page),
      signedIn ? profile.githubReactions(page) : null,
    ]);
    counts = local.counts;
    if (remote) {
      github = remote.counts;
      selected = remote.selected;
    }
  } catch (error) {
    if (current !== game) return;
    row.setAttribute("aria-label", "GitHub reactions");
    row.replaceChildren();
    githubLinks(false);
    const retry = document.createElement("button");
    retry.textContent = "Retry reactions";
    retry.onclick = () => showReactions(game, github);
    row.append(retry);
    if (signedIn) $("githubNotice").textContent = error.message;
    return;
  }
  if (current !== game) return;
  const mine = signedIn ? new Set(selected) : reactionsByPage.get(page) || new Set();
  if (!signedIn && !reactionsByPage.has(page)) {
    try {
      for (const id of JSON.parse(localStorage.getItem(key) || "[]")) mine.add(id);
    } catch {
      // Selections still work for this visit without storage.
    }
    reactionsByPage.set(page, mine);
  }
  const message = document.createElement("small");
  let saving = false;
  const buttons = choices.map((id) => {
    const button = document.createElement("button");
    button.dataset.reaction = id;
    if (signedIn) button.setAttribute("aria-describedby", "githubNotice");
    button.onclick = async () => {
      if (saving) return;
      saving = true;
      message.textContent = "";
      const active = !mine.has(id);
      pressed(button, active);
      button.setAttribute("aria-busy", "true");
      let result;
      try {
        result = signedIn ? await profile.githubReactions(page, { reaction: id, active }) :
          await service.setReaction(page, id, active);
      } catch (error) {
        pressed(button, mine.has(id));
        message.textContent = "Reaction not saved. " + error.message;
        return;
      } finally {
        button.removeAttribute("aria-busy");
        saving = false;
      }
      if (signedIn) {
        github = result.counts;
        mine.clear();
        for (const key of result.selected) mine.add(key);
        update(counts);
        return;
      }
      if (result.active) mine.add(id);
      else mine.delete(id);
      try {
        localStorage.setItem(key, JSON.stringify([...mine]));
      } catch {
        // Keep the in-memory selection.
      }
      update(result.counts);
    };
    return button;
  });
  function update(totals) {
    refreshedCards.add(game);
    cardReactions(cards.get(game), github, totals);
    for (const button of buttons) {
      const id = button.dataset.reaction;
      showCount(button, id, github[id] || 0, totals[id] || 0);
      pressed(button, mine.has(id));
    }
  }
  update(counts);
  row.replaceChildren(...buttons);
  githubLinks(true);
  row.append(message);
}

function jump(section) {
  const heading = section && $("release-" + section);
  if (heading && notes.contains(heading)) {
    heading.tabIndex = -1;
    heading.focus({ preventScroll: true });
    heading.scrollIntoView();
  } else {
    window.scrollTo(0, 0);
    $("title").focus({ preventScroll: true });
  }
}

function sectionLinks(game) {
  // Real URLs allow copying a section or opening it in a new tab. Jumping within
  // the notes should still leave the library one press of Back away.
  function target(link, id) {
    const section = id.slice("release-".length);
    link.href = gameURL(game) + "/" + encodeURIComponent(section);
    link.target = "_self";
    link.onclick = (event) => {
      if (!ordinaryClick(event)) return;
      event.preventDefault();
      history.replaceState(null, "", link.href);
      jump(section);
    };
  }
  for (const link of notes.querySelectorAll('a[href^="#release-"]')) target(link, link.getAttribute("href").slice(1));
  for (const heading of notes.querySelectorAll("h1, h2")) {
    const link = document.createElement("a");
    link.textContent = heading.textContent;
    target(link, heading.id);
    $("sections").append(link);
  }
  $("contents").open = !matchMedia("(max-width: 800px)").matches;
  $("contents").hidden = !$("sections").childElementCount;
}

function setupScreenshots() {
  shots = [...notes.querySelectorAll("img.release-shot")];
  shots.forEach((image, index) => {
    let link = image.closest("a");
    if (link && link.href !== image.src) return;
    if (!link) {
      link = document.createElement("a");
      image.replaceWith(link);
      link.href = image.src;
      link.append(image);
    }
    link.setAttribute("aria-label", "Enlarge screenshot " + (index + 1));
    link.setAttribute("aria-haspopup", "dialog");
    link.onclick = (event) => {
      if (!ordinaryClick(event)) return;
      event.preventDefault();
      position = index;
      show(0);
      viewer.showModal();
    };
  });
}

let shareTimer;
async function openGame(game) {
  // A pasted URL can change games without reloading this tab.
  if (browse && browse.game !== game) browse = null;
  current = game;
  detail.hidden = false;
  $("newRequest").hidden = true;
  $("return").href = browse?.href || location.href.split("#")[0];
  $("return").querySelector("span").textContent = browse ? ({ all: "Library", saved: "Saved", requests: "Requests" })[view] : "Library";
  $("return").onclick = (event) => {
    if (!browse || !ordinaryClick(event)) return;
    event.preventDefault();
    history.back();
  };
  $("title").textContent = game?.name || "Game not found";
  document.title = $("title").textContent + " · The Ultra-Wide Collection";
  for (const id of ["all", "saved", "requests"]) pressed($(id), id === "all");
  clearTimeout(shareTimer);
  $("share").querySelector("span").textContent = "Copy link";
  $("shareURL").hidden = $("contents").hidden = true;
  $("reactionPanel").hidden = true;
  $("followGame").hidden = true;
  $("share").hidden = $("saveFix").hidden = $("releaseTools").hidden = !game;
  $("sections").replaceChildren();
  $("packages").replaceChildren();
  $("meta").textContent = "";
  notes.replaceChildren();
  $("notice").textContent = game ? "Loading release notes…" : "Check the link or return to the library to find this game.";
  jump();
  if (!game) return;

  setBookmark($("saveFix"), game);
  const platform = document.createElement("span");
  platform.textContent = game.engine + " · " + game.loader;
  const stats = document.createElement("span");
  stats.textContent = downloads(game) + " downloads · Updated " + dateFormat.format(new Date(game.updated));
  $("meta").append(platform, stats);
  $("release").href = "https://github.com/p1xel8ted/UltrawideFixes/releases/tag/" + encodeURIComponent(game.tag);
  let release;
  try {
    release = await loadRelease(game);
  } catch {
    if (current === game) $("notice").textContent = "Couldn’t load this release. View it on GitHub or refresh the page.";
    return;
  }
  if (current !== game) return;
  downloadLinks(release);
  if (!release.retired) profile?.followControl(game);
  showReactions(game, release.reactions);
  $("notice").textContent = release.retired || (release.notes ? "" : "No release notes yet.");
  // Only the allowlisted markup emitted by release_html.py enters this container.
  notes.innerHTML = release.notes;
  sectionLinks(game);
  setupScreenshots();
  const section = location.hash.split("/")[2];
  if (section) jump(decodeSection(section));
}

function decodeSection(value) {
  try {
    return decodeURIComponent(value || "");
  } catch {
    return "";
  }
}

$("share").onclick = async () => {
  const game = current;
  const url = gameURL(game);
  try {
    await navigator.clipboard.writeText(url);
    if (current !== game) return;
    const label = $("share").querySelector("span");
    label.textContent = "Copied!";
    clearTimeout(shareTimer);
    shareTimer = setTimeout(() => label.textContent = "Copy link", 2000);
  } catch {
    if (current !== game) return;
    const field = $("shareURL");
    field.hidden = false;
    field.value = url;
    field.select();
  }
};

function show(step) {
  const n = shots.length;
  position = (position + step + n) % n;
  const image = shots[position];
  $("shot").alt = image.alt || current.name + " screenshot " + (position + 1);
  $("original").href = image.src;
  $("position").textContent = position + 1 + " / " + n;
  $("position").hidden = $("before").hidden = $("after").hidden = n < 2;
  artwork($("shot"), image.src, () => {
    $("position").hidden = false;
    $("position").textContent = "Screenshot unavailable";
  });
}

$("before").onclick = () => show(-1);
$("after").onclick = () => show(1);
$("close").onclick = () => viewer.close();
viewer.onclick = (event) => {
  if (event.target === viewer) viewer.close();
};
document.onkeydown = (event) => {
  if (event.ctrlKey || event.metaKey || event.altKey) return;
  if (viewer.open) {
    if (event.key === "ArrowLeft") show(-1);
    if (event.key === "ArrowRight") show(1);
  } else if (detail.hidden && !document.querySelector("dialog[open]") && event.key === "/" && event.target !== query) {
    event.preventDefault();
    query.focus();
  }
};
async function startLibrary() {
  if ($("requestPanel").dataset.client && location.protocol !== "file:") {
    try {
      profile = await import("./account.js");
      await profile.initialize(games, returning ? params : null);
      if (profile.account) {
        saved.clear();
        for (const [game, article] of cards) {
          if (profile.account.saved.includes(game.page)) saved.add(game.name);
          pressed(article.querySelector(".mark"), saved.has(game.name));
        }
      }
    } catch {
      $("accountError").hidden = false;
      $("accountError").textContent = "Sign-in is unavailable. You’re browsing as a guest.";
    }
  }
  $("total").textContent = saved.size || "";
  mode();
}
startLibrary();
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
