const params = new URLSearchParams(location.search);
const projectPage = document.documentElement.dataset.project;
const returning = params.has("state") && (params.has("code") || params.has("error"));
// Keep temporary authorization parameters out of game links and browser history.
if (returning) history.replaceState(null, "", location.pathname + location.hash);
const catalog = $("cards");
const query = $("query");
const homeTitle = document.title;
const bookmarkKey = "uwf-bookmarks";
const guestId = (game) => game.name;
const heroKey = "uwf-last-hero";
const downloads = (game) => (game.approximate ? "≈" : "") + game.downloads.toLocaleString(window.siteLocale === "en" ? "en-US" : window.siteLocale);
const dateFormat = new Intl.DateTimeFormat(window.siteLocale === "en" ? "en-GB" : window.siteLocale, { year: "numeric", month: "short", day: "numeric" });
const normalize = (value) =>
  value
    .normalize("NFKD")
    .toLowerCase()
    .replace(/[^\p{L}\p{N}]/gu, "");
let view = "all";
let requests;
let board;
let loading;
let lastHero;
let browse;
let ready = false;
try {
  lastHero = localStorage.getItem(heroKey);
} catch {
  // The hero can rotate without a saved preference.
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
  setImage($("back"), game.hero);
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

function card(game) {
  const article = $("card").content.firstElementChild.cloneNode(true);
  const button = article.querySelector(".game");
  const time = article.querySelector("time");
  const date = dateFormat.format(new Date(game.updated));
  setImage(article.querySelector("img"), game.cover);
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

const orderBy = {
  reactions: (a,b) => reactionScore(b)-reactionScore(a),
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
  const roadmap = location.hash === "#roadmap";
  if (roadmap) {
    matches = matches.filter(item => ["Planned","In progress"].includes(item.status));
    matches.sort((a,b) => Number(b.status === "In progress") - Number(a.status === "In progress") || b.votes-a.votes);
  }
  for (const link of $("requestViews").children) {
    if (link.hash === (roadmap ? "#roadmap" : "#requests")) link.setAttribute("aria-current","page");
    else link.removeAttribute("aria-current");
  }
  $("requestList").setAttribute("aria-label",roadmap ? "Fix roadmap" : "Game requests by votes");
  const existing = term && games.find((game) => normalize(game.name) === term || normalize(game.tag) === term);
  const duplicate = matches.some((request) => normalize(request.name) === term);
  $("heading").textContent = roadmap ? "Fix roadmap" : view === "requests" ? "Requested games" : "Matching requests";
  $("count").textContent = requests ? matches.length : "";
  $("requestPanel").hidden = false;
  $("requestGame").href = requestURL(term);
  $("requestGame").hidden = roadmap || !!existing || duplicate;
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
  else if (roadmap && !matches.length) message = term ? "No matching requests." : "No fixes are currently planned or in progress.";
  else if (roadmap) message = "Approved requests, with fixes in progress first.";
  else if (!matches.length) message = term
    ? "No matching requests."
    : board ? "No open requests yet. Request a game to get started."
    : "No open requests yet. Sign in to GitHub to request an ultrawide fix.";
  $("requestMessage").textContent = message;
}

function draw() {
  if (!ready || !detail.hidden) return;
  const term = normalize(query.value);
  const onlySaved = view === "saved";
  const matches = view === "requests" ? [] : games.filter(
    (game) =>
      (!onlySaved || saved.has(game)) &&
      (!term || normalize(game.name).includes(term) || normalize(game.tag).includes(term)),
  );
  const compare = orderBy[$("order").value] || orderBy.popular;
  matches.sort((a, b) => compare(a, b) || orderBy.name(a, b));
  $("total").textContent = saved.size || "";
  $("clear").hidden = !query.value;
  updateGameSearch(query.value);
  document.querySelector("kbd").hidden = !!query.value;
  catalog.replaceChildren(...matches.map((game) => cards.get(game)));
  if (matches.length) loadCardReactions(cards);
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

// The account homepage uses a project-relative <base>. Navigation stays at the visible address.
function gameURL(game) {
  return new URL("#game/" + game.page, location.href).href;
}

function linkGame(link, game) {
  link.href = gameURL(game);
  link.onclick = (event) => {
    if (ordinaryClick(event)) browse = { link, game, href: location.href, top: window.scrollY };
  };
}

function mode() {
  if (!ready) return;
  if ($("guide").open) $("guide").close();
  if (viewer.open) viewer.close();
  const route = /^#game\/([^/]*)(?:\/(.*))?$/.exec(location.hash) ||
    (projectPage && [null,projectPage,location.hash.startsWith("#release-") ? location.hash.slice(9) : ""]);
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
  const requestRoute = /^#requests(?:\/(.*))?$/.exec(location.hash);
  view = requestRoute || location.hash === "#roadmap" ? "requests" : location.hash === "#saved" ? "saved" : "all";
  for (const id of ["all", "saved", "requests"]) pressed($(id), view === id);
  query.placeholder = view === "requests" ? "Search requested games" : "Search for a game";
  query.setAttribute("aria-label", query.placeholder);
  if (!restore) {
    const prefs = viewSettings(view);
    query.value = location.hash === "#roadmap" ? "" : requestRoute?.[1] ? decodeSection(requestRoute[1]) : prefs.query || "";
    $("order").value = Object.hasOwn(orderBy,prefs.sort) ? prefs.sort : "popular";
    catalog.classList.toggle("rows", prefs.layout === "list");
    pressed($("list"),prefs.layout === "list");
    pressed($("grid"),prefs.layout !== "list");
  }
  draw();
  if (restore) {
    window.scrollTo(0, browse.top);
    (browse.link.isConnected && browse.link.offsetWidth ? browse.link : $(view)).focus({ preventScroll: true });
  } else {
    browse = null;
    window.scrollTo(0, 0);
  }
}

document.addEventListener("reaction-counts", () => {
  if ($("order").value === "reactions") draw();
});
function rememberFilters() {
  if (location.hash === "#roadmap") return;
  if (view === "requests" && location.hash.startsWith("#requests/"))
    history.replaceState(null, "", "#requests");
  rememberView(view,query.value,$("order").value,catalog.classList.contains("rows") ? "list" : "grid");
}
query.oninput = () => { rememberFilters(); draw(); };
query.addEventListener("input", () => {
  if (view === "all") window.countCatalogueSearch?.(query,()=>catalog.childElementCount > 0);
});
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
  rememberFilters();
  draw();
  query.focus();
};
$("order").onchange = query.oninput;
$("restore").onclick = () => {
  $("all").click();
  query.focus();
};
for (const id of ["all", "saved", "requests"]) {
  $(id).onclick = () => {
    if (projectPage) return location.assign(id === "all" ? "/" : "/#"+id);
    if (id === "requests" && location.hash === "#roadmap") {
      location.hash = "requests";
      return;
    }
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
    rememberFilters();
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

function downloadLinks({ files, external, retired, archive = [] }) {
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
  if (!archive.length) return;
  const older = document.createElement("details");
  older.className = "archive";
  const summary = document.createElement("summary");
  summary.textContent = "Older versions";
  const warning = document.createElement("p");
  warning.textContent = "Older files may not work with the current game version.";
  older.append(summary, warning);
  for (const file of archive) {
    const link = document.createElement("a");
    link.href = file.url;
    link.textContent = file.name;
    const date = document.createElement("time");
    date.dateTime = file.uploaded;
    date.textContent = dateFormat.format(new Date(file.uploaded));
    link.append(date);
    older.append(link);
  }
  panel.append(older);
}

function compareFraming(page) {
  const ratio = {NierReplicant:"16 / 5"}[page];
  if (!ratio) return;
  const panel = document.createElement("figure");
  panel.id = "framing";
  panel.innerHTML = '<figcaption><span>Before</span><strong>Compare framing</strong><span>After</span></figcaption>' +
    '<span id="framingHelp">The fix replaces the black side bars with a wider view.</span>' +
    '<div><img alt="" loading="lazy"><img alt="" loading="lazy"><i aria-hidden="true">↔</i>' +
    '<input type="range" min="0" max="100" value="50" aria-label="Before image width" aria-describedby="framingHelp"></div>';
  panel.querySelector("div").style.aspectRatio = ratio;
  const slider = panel.querySelector("input");
  slider.oninput = () => panel.style.setProperty("--split", slider.value + "%");
  for (const [i,img] of panel.querySelectorAll("img").entries()) {
    img.onerror = () => panel.remove();
    img.src = "assets/comparisons/" + page + (i ? "-before.webp" : "-after.webp");
  }
  $("notes").before(panel);
}

async function openGame(game) {
  $("framing")?.remove();
  resetGuide();
  // A pasted URL can change games without reloading this tab.
  if (browse && browse.game !== game) browse = null;
  current = game;
  detail.hidden = false;
  $("newRequest").hidden = true;
  $("return").href = projectPage ? "/" : browse?.href || location.href.split("#")[0];
  $("return").querySelector("span").textContent = browse ? ({ all: "Library", saved: "Saved", requests: "Requests" })[view] : "Library";
  $("return").onclick = (event) => {
    if (!browse || !ordinaryClick(event)) return;
    event.preventDefault();
    history.back();
  };
  $("title").textContent = game?.name || "Game not found";
  document.title = $("title").textContent + " · The Ultra-Wide Collection";
  for (const id of ["all", "saved", "requests"]) pressed($(id), id === "all");
  setShareLink(game ? new URL(window.projectLinks?.[game.page] || gameURL(game),location.origin).href : "");
  issueLink(game?.page, game?.name);
  $("contents").hidden = true;
  $("reactionPanel").hidden = true;
  if (profile) profile.followControl(null);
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
  showHub(game.hub);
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
  showReactions(game, release.reactions, cards.get(game));
  $("notice").textContent = release.retired || (release.notes ? "" : "No release notes yet.");
  // Only the allowlisted markup emitted by release_html.py enters this container.
  notes.innerHTML = release.notes;
  compareFraming(game.page);
  rememberProject(game.page);
  if (!release.retired) setupGuide(game,release.files);
  sectionLinks((section) => projectPage ? location.pathname+"#release-"+section : gameURL(game) + "/" + section);
  setupScreenshots(notes.querySelectorAll("img.release-shot"));
  const section = projectPage && location.hash.startsWith("#release-") ? location.hash.slice(9) : location.hash.split("/")[2];
  if (section) jump(decodeSection(section));
}

document.onkeydown = (event) => {
  if (event.ctrlKey || event.metaKey || event.altKey) return;
  if (detail.hidden && !document.querySelector("dialog[open]") && event.key === "/" && event.target !== query) {
    event.preventDefault();
    query.focus();
  }
};
async function startLibrary() {
  await loadBookmarks(games, returning ? params : null);
  ready = true;
  redrawSaved = (item) => {
    if (view !== "saved" || !detail.hidden) return;
    draw();
    if (item) (catalog.querySelector(".mark") || $("restore")).focus();
  };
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
