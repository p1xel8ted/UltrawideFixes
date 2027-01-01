const query = $("search");
const game = $("game");
const order = $("order");
const params = new URLSearchParams(location.search);
const requestedGame = params.get("game");
const onlySaved = params.get("saved") === "1";
const bookmarkKey = "uwf-mod-bookmarks";
const guestId = (mod) => mod.page;
const number = new Intl.NumberFormat(window.siteLocale === "en" ? "en-US" : window.siteLocale);
const date = new Intl.DateTimeFormat(window.siteLocale === "en" ? "en-GB" : window.siteLocale, { dateStyle: "medium" });
const normalize = (text) => text.normalize("NFKD").toLowerCase().replace(/[^\p{L}\p{N}]/gu, "");
const key = (mod) => mod.domain + "/" + mod.id;
const compare = {
  downloads: (a, b) => b.downloads - a.downloads,
  endorsements: (a, b) => b.endorsements - a.endorsements,
  updated: (a, b) => Date.parse(b.updated) - Date.parse(a.updated),
  name: (a, b) => a.name.localeCompare(b.name),
};

function pageURL(filters) {
  const url = new URL(location.pathname, location.origin);
  for (const [name, value] of Object.entries(filters)) {
    if (value) url.searchParams.set(name, value);
  }
  return url;
}

function artwork(img, mod) {
  const sources = [...new Set([mod.thumbnail, mod.picture])].filter(Boolean);
  function next() {
    if (!sources.length) img.onerror = null;
    img.src = sources.shift() || "assets/landscape.svg";
  }
  img.onerror = next;
  next();
}

function setDate(time, mod) {
  time.dateTime = mod.updated;
  time.textContent = date.format(new Date(mod.updated));
}

function card(mod) {
  const article = $("card").content.firstElementChild.cloneNode(true);
  const link = article.querySelector(".game");
  artwork(link.querySelector("img"), mod);
  link.querySelector(".caption").textContent = mod.game;
  link.querySelector(".name").textContent = mod.name;
  link.querySelector("p").textContent = mod.summary;
  const downloads = link.querySelector(".downloads");
  downloads.textContent = number.format(mod.downloads);
  downloads.parentElement.title = downloads.textContent + " downloads";
  downloads.parentElement.setAttribute("aria-label", downloads.parentElement.title);
  const endorsements = link.querySelector(".endorsements");
  endorsements.textContent = number.format(mod.endorsements);
  endorsements.parentElement.setAttribute("aria-label", endorsementLabel(mod));
  setDate(link.querySelector("time"), mod);
  if (cardCounts[mod.page]) cardReactions(article, {}, cardCounts[mod.page]);
  setBookmark(article.querySelector(".mark"), mod);
  return article;
}

function browse(listings) {
  const mods = listings.filter((mod) => !mod.ultrawidePage);
  // Old game links can point to a category whose only mod moved to the collection.
  if (!onlySaved && requestedGame && !mods.some(m => m.domain === requestedGame) && !params.has("mod")) {
    const fix = listings.find((mod) => mod.domain === requestedGame && mod.ultrawidePage);
    if (fix) {
      location.replace("/#game/" + fix.ultrawidePage);
      return;
    }
  }
  function gameOptions(selected) {
    const names = new Map((onlySaved ? [...saved] : mods).map((mod) => [mod.domain, mod.game]));
    game.length = 1;
    for (const [domain, name] of [...names].sort((a, b) => a[1].localeCompare(b[1]))) {
      game.add(new Option(name, domain));
    }
    game.value = names.has(selected) ? selected : "";
  }
  gameOptions(requestedGame);
  if (Object.hasOwn(compare, params.get("sort"))) order.value = params.get("sort");
  query.value = params.get("q") || "";
  const downloads = listings.reduce((sum, mod) => sum + mod.downloads, 0);
  $("stats").textContent = mods.length + " mods and tools · " + number.format(downloads) + " total Nexus downloads";
  if (onlySaved) {
    document.title = "Saved mods | p1xel8ted";
    $("heading").textContent = "Saved mods";
  }
  $("browse").hidden = false;
  const cards = new Map();
  function banner() {
    const app = listings.find((mod) => mod.domain === game.value)?.steam || 599140;
    $("banner").onerror = () => {
      $("banner").onerror = null;
      $("banner").src = "assets/landscape.svg";
    };
    $("banner").src = "https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/" + app + "/library_hero.jpg";
  }
  function draw() {
    updateGameSearch(query.value);
    const term = normalize(query.value);
    const filters = { saved: onlySaved && "1", game: game.value, q: query.value.trim(), sort: order.value === "downloads" ? "" : order.value };
    const pool = onlySaved ? [...saved] : mods;
    const matches = pool.filter((mod) =>
      (!game.value || mod.domain === game.value) && normalize(mod.name + " " + mod.game).includes(term)
    );
    matches.sort(compare[order.value]);
    history.replaceState(null, "", pageURL(filters));
    $("count").textContent = matches.length === pool.length ? pool.length : matches.length + " of " + pool.length;
    $("empty").hidden = matches.length > 0;
    if (onlySaved && !saved.size) {
      $("empty").querySelector("p").textContent = "Use the bookmark on a mod to save it " +
        (profile?.account ? "to your account." : "in this browser.");
      $("reset").textContent = "Browse all mods";
    } else {
      $("empty").querySelector("p").textContent = "No mods match these filters.";
      $("reset").textContent = "Clear filters";
    }
    $("cards").replaceChildren(...matches.map((mod) => {
      if (!cards.has(mod)) cards.set(mod, card(mod));
      const article = cards.get(mod);
      article.querySelector(".game").href = pageURL({ ...filters, mod: key(mod) });
      return article;
    }));
    if (matches.length) loadCardReactions(cards);
  }
  redrawSaved = (mod) => {
    if (!onlySaved) return;
    const article = cards.get(mod);
    const next = article?.nextElementSibling || article?.previousElementSibling;
    const previous = game.value;
    gameOptions(previous);
    if (game.value !== previous) banner();
    draw();
    if (article) (next?.querySelector(".mark") || $("cards").querySelector(".mark") || $("reset")).focus();
  };
  game.onchange = () => {
    banner();
    draw();
  };
  order.onchange = query.oninput = draw;
  $("reset").onclick = () => {
    if (onlySaved && !saved.size) return location.assign("/mods/");
    query.value = game.value = "";
    banner();
    draw();
    query.focus();
  };
  document.addEventListener("keydown", (event) => {
    if (event.key === "/" && !event.ctrlKey && !event.altKey && !event.metaKey && event.target !== query && !$("accountDialog").open) {
      event.preventDefault();
      query.focus();
    }
  });
  banner();
  draw();
}

async function loadDescription(mod) {
  const response = await fetch("descriptions/" + key(mod) + ".json");
  if (!response.ok) throw new Error("Mod description HTTP " + response.status);
  const { html } = await response.json();
  // The build uses the same HTML allowlist as the ultrawide release pages.
  notes.innerHTML = html;
  sectionLinks((section) => location.pathname + location.search + "#release-" + section);
  setupScreenshots(notes.querySelectorAll("img"));
  if (location.hash.startsWith("#release-")) jump(decodeSection(location.hash.slice("#release-".length)));
  if (location.hash === "#reading") notes.scrollIntoView();
}

function endorsementLabel(mod) {
  return number.format(mod.endorsements) + (mod.endorsements === 1 ? " endorsement" : " endorsements") + " on Nexus Mods";
}

function show(mod, mods) {
  current = mod;
  const url = "https://www.nexusmods.com/" + mod.domain + "/mods/" + mod.id;
  document.title = mod.name + " – " + mod.game + " | p1xel8ted";
  $("modLibrary").hidden = true;
  detail.hidden = false;
  setBookmark($("saveFix"), mod);
  profile?.followControl(mod);
  setShareLink(pageURL({ mod: key(mod) }).href);
  issueLink(mod.page, mod.name.includes(mod.game) ? mod.name : mod.game + " · " + mod.name);
  $("return").querySelector("span").textContent = onlySaved ? "Saved mods" : "Back to mods";
  const hasFilter = mods.some((m) => m.domain === requestedGame && (onlySaved || !m.ultrawidePage));
  $("return").href = pageURL({ saved: onlySaved && "1", game: hasFilter && requestedGame, sort: params.get("sort"), q: params.get("q") });
  $("title").textContent = mod.name;
  $("summary").textContent = mod.summary;
  const gameLabel = document.createElement("span");
  const category = document.createElement("a");
  category.textContent = mod.game;
  category.href = mod.ultrawidePage ? "/#game/" + mod.ultrawidePage : pageURL({ game: mod.domain });
  gameLabel.append(category);
  if (mod.version) gameLabel.append(" · Version " + mod.version);
  $("meta").append(gameLabel);
  for (const value of [
    number.format(mod.downloads) + " downloads",
    "Updated " + date.format(new Date(mod.updated)),
  ]) {
    const label = document.createElement("span");
    label.textContent = value;
    $("meta").append(label);
  }
  showHub(mod.hub || mod.steam);
  const requirements = mod.requirements.map(([name, notes, id]) => {
    const dependency = id && mods.find(m => m.domain === mod.domain && m.id === id);
    return { name, notes, page: dependency?.page, url: id
      ? "https://www.nexusmods.com/" + mod.domain + "/mods/" + id
      : mod.requirementUrls?.[name] };
  });
  if (requirements.length) renderRequirements($("dependencies"), requirements);
  const dependants = mods.filter(m => m.domain === mod.domain && m.requirements.some(r => r[2] === mod.id));
  if (dependants.length && $("requiredBy")) {
    const panel = $("requiredBy");
    panel.querySelector("summary").textContent = "Required by " + dependants.length +
      (dependants.length === 1 ? " mod" : " mods");
    for (const other of dependants.sort(compare.name)) {
      const link = document.createElement("a");
      link.href = pageURL({ mod: key(other) });
      link.textContent = other.name;
      panel.querySelector("div").append(link);
    }
    panel.hidden = false;
  }
  $("files").href = url + "?tab=files";
  $("images").href = url + "?tab=images";
  $("changes").href = url + "?tab=logs";
  $("release").href = url;
  const endorsements = $("nexusEndorsements");
  endorsements.querySelector("span").textContent = number.format(mod.endorsements);
  endorsements.title = endorsementLabel(mod);
  endorsements.setAttribute("aria-label", endorsements.title);
  showReactions(mod);
  if (mod.hasDescription) {
    loadDescription(mod).catch((error) => {
      console.warn(error);
      $("notice").textContent = "Couldn’t load the full description. View it on Nexus Mods or refresh the page.";
    });
  }
}

async function start() {
  if (onlySaved) {
    $("all").removeAttribute("aria-current");
    $("saved").setAttribute("aria-current", "page");
  }
  $("backToTop").href = location.pathname + location.search + "#top";
  $("backToTop").onclick = (event) => {
    event.preventDefault();
    (detail.hidden ? document.querySelector(".brand") : $("title")).focus({ preventScroll: true });
    window.scrollTo(0, 0);
  };
  const response = await fetch("mods.json");
  if (!response.ok) throw new Error("Mod index HTTP " + response.status);
  const mods = await response.json();
  if (!mods.length) throw new Error("Empty mod index");
  for (const mod of mods) mod.page = "mod:" + key(mod);
  await loadBookmarks(mods);
  const mod = mods.find((m) => key(m) === params.get("mod"));
  $("libraryNotice").hidden = true;
  if (mod) show(mod, mods);
  else {
    browse(mods);
    if (params.has("mod")) {
      $("libraryNotice").textContent = "That mod is no longer listed. Browse the current mods below.";
      $("libraryNotice").hidden = false;
    }
  }
}

start().catch((error) => {
  console.error(error);
  $("libraryNotice").hidden = false;
  $("libraryNotice").textContent = "The mod library couldn’t load. You can still browse my mods on Nexus Mods.";
});
