"use strict";

const $ = (id) => document.getElementById(id);
const query = $("search");
const game = $("game");
const order = $("order");
const params = new URLSearchParams(location.search);
const number = new Intl.NumberFormat("en-US");
const date = new Intl.DateTimeFormat("en-GB", { dateStyle: "medium" });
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

function artwork(img, mod, full = false) {
  const sources = [...new Set(full ? [mod.picture, mod.thumbnail] : [mod.thumbnail, mod.picture])].filter(Boolean);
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
  const link = $("card").content.firstElementChild.cloneNode(true);
  artwork(link.querySelector("img"), mod);
  link.querySelector(".caption").textContent = mod.game;
  link.querySelector(".name").textContent = mod.name;
  link.querySelector("p").textContent = mod.summary;
  for (const field of ["downloads", "endorsements"]) {
    const value = number.format(mod[field]);
    const label = link.querySelector("." + field);
    label.textContent = value;
    label.parentElement.title = value + " " + field;
    label.parentElement.setAttribute("aria-label", label.parentElement.title);
  }
  setDate(link.querySelector("time"), mod);
  return link;
}

function browse(mods) {
  const names = new Map(mods.map((mod) => [mod.domain, mod.game]));
  for (const [domain, name] of [...names].sort((a, b) => a[1].localeCompare(b[1]))) {
    game.add(new Option(name, domain));
  }
  if (names.has(params.get("game"))) game.value = params.get("game");
  if (Object.hasOwn(compare, params.get("sort"))) order.value = params.get("sort");
  query.value = params.get("q") || "";
  const downloads = mods.reduce((sum, mod) => sum + mod.downloads, 0);
  $("stats").textContent = mods.length + " public mods and tools · " + number.format(downloads) + " downloads on Nexus Mods";
  $("browse").hidden = false;
  const cards = new Map();
  function banner() {
    const app = mods.find((mod) => mod.domain === game.value)?.steam || 599140;
    $("banner").onerror = () => {
      $("banner").onerror = null;
      $("banner").src = "assets/landscape.svg";
    };
    $("banner").src = "https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/" + app + "/library_hero.jpg";
  }
  function draw() {
    const term = normalize(query.value);
    const filters = { game: game.value, q: query.value.trim(), sort: order.value === "downloads" ? "" : order.value };
    const matches = mods.filter((mod) =>
      (!game.value || mod.domain === game.value) && normalize(mod.name + " " + mod.game).includes(term)
    );
    matches.sort(compare[order.value]);
    history.replaceState(null, "", pageURL(filters));
    $("count").textContent = matches.length === mods.length ? mods.length : matches.length + " of " + mods.length;
    $("empty").hidden = matches.length > 0;
    $("cards").replaceChildren(...matches.map((mod) => {
      if (!cards.has(mod)) cards.set(mod, card(mod));
      const link = cards.get(mod);
      link.href = pageURL({ ...filters, mod: key(mod) });
      return link;
    }));
  }
  game.onchange = () => {
    banner();
    draw();
  };
  order.onchange = query.oninput = draw;
  $("reset").onclick = () => {
    query.value = game.value = "";
    banner();
    draw();
    query.focus();
  };
  document.addEventListener("keydown", (event) => {
    if (event.key === "/" && !event.ctrlKey && !event.altKey && !event.metaKey && event.target !== query) {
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
  const article = $("bodyText");
  // Build-time Markdown rendering uses the same HTML allowlist as the game pages.
  article.innerHTML = html;
  // The homepage's base URL points at the project, not the current mod.
  const here = location.pathname + location.search;
  for (const link of article.querySelectorAll('a[href^="#"]')) {
    link.href = here + link.getAttribute("href");
  }
  const headings = article.querySelectorAll("h2[id]");
  if (headings.length > 1) {
    const sections = $("sections");
    for (const heading of headings) {
      const item = document.createElement("li");
      const link = document.createElement("a");
      link.href = here + "#" + heading.id;
      link.textContent = heading.textContent;
      item.append(link);
      sections.querySelector("ul").append(item);
    }
    sections.hidden = false;
    sections.open = matchMedia("(min-width: 901px)").matches;
  }
  $("readMore").href = here + "#reading";
  $("readMore").hidden = false;
  $("reading").hidden = false;
  if (location.hash) {
    const target = document.getElementById(decodeURIComponent(location.hash.slice(1)));
    if ($("reading").contains(target)) target.scrollIntoView();
  }
}

function show(mod, mods) {
  const url = "https://www.nexusmods.com/" + mod.domain + "/mods/" + mod.id;
  document.title = mod.name + " – " + mod.game + " | p1xel8ted";
  $("return").href = pageURL({ game: params.get("game"), sort: params.get("sort"), q: params.get("q") });
  $("category").textContent = mod.game;
  $("category").href = pageURL({ game: mod.domain });
  $("title").textContent = mod.name;
  $("summary").textContent = mod.summary;
  $("version").textContent = mod.version ? "Version " + mod.version : "";
  setDate($("date"), mod);
  $("picture").onload = () => { $("gallery").href = $("picture").currentSrc; };
  artwork($("picture"), mod, true);
  for (const [name, note, id] of mod.requirements) {
    const item = document.createElement("li");
    const dependency = mods.find((m) => m.domain === mod.domain && m.id === id);
    if (dependency) {
      const link = document.createElement("a");
      link.textContent = name;
      link.href = pageURL({ mod: key(dependency) });
      item.append(link);
    } else {
      item.textContent = name;
    }
    if (note) item.append(" — " + note);
    $("dependencies").querySelector("ul").append(item);
  }
  $("dependencies").hidden = !mod.requirements.length;
  $("files").href = url + "?tab=files";
  $("images").href = url + "?tab=images";
  $("changes").href = url + "?tab=logs";
  $("description").href = url;
  $("mod").hidden = false;
  if (mod.hasDescription) {
    loadDescription(mod).catch((error) => {
      console.warn(error);
      $("description").textContent = "Full description on Nexus Mods";
    });
  }
}

async function start() {
  $("backToTop").href = location.pathname + location.search + "#top";
  $("backToTop").onclick = (event) => {
    event.preventDefault();
    document.querySelector(".brand").focus();
    window.scrollTo(0, 0);
  };
  const response = await fetch("mods.json");
  if (!response.ok) throw new Error("Mod index HTTP " + response.status);
  const mods = await response.json();
  if (!mods.length) throw new Error("Empty mod index");
  const mod = mods.find((m) => key(m) === params.get("mod"));
  $("notice").hidden = true;
  if (mod) show(mod, mods);
  else {
    browse(mods);
    if (params.has("mod")) {
      $("notice").textContent = "That mod is no longer listed. Browse the current mods below.";
      $("notice").hidden = false;
    }
  }
}

start().catch((error) => {
  console.error(error);
  $("notice").hidden = false;
  $("notice").textContent = "The mod library couldn’t load. You can still browse my mods on Nexus Mods.";
});
