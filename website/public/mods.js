const query = $("search");
const game = $("game");
const order = $("order");
const params = new URLSearchParams(location.search);
const projectPage = document.documentElement.dataset.project;
if (projectPage?.startsWith("mod:")) params.set("mod",projectPage.slice(4));
const requestedGame = params.get("game");
const onlySaved = params.get("saved") === "1";
const bookmarkKey = "uwf-mod-bookmarks";
const guestId = (mod) => mod.page;
const number = new Intl.NumberFormat(window.siteLocale === "en" ? "en-US" : window.siteLocale);
const date = new Intl.DateTimeFormat(window.siteLocale === "en" ? "en-GB" : window.siteLocale, { dateStyle: "medium" });
const normalize = (text) => text.normalize("NFKD").toLowerCase().replace(/[^\p{L}\p{N}]/gu, "");
const key = (mod) => mod.domain + "/" + mod.id;
const compare = {
  reactions: (a,b) => reactionScore(b)-reactionScore(a) || compare.name(a,b),
  downloads: (a, b) => b.downloads - a.downloads,
  endorsements: (a, b) => b.endorsements - a.endorsements,
  updated: (a, b) => Date.parse(b.updated) - Date.parse(a.updated),
  name: (a, b) => a.name.localeCompare(b.name),
};

function pageURL(filters) {
  const url = new URL(projectPage ? "/mods/" : location.pathname, location.origin);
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

function starterMods(domain, listings) {
  if (!Object.hasOwn(starterPicks,domain)) return [];
  const picks = starterPicks[domain].ids.map(id => listings.find(m =>
    m.domain === domain && m.id === id && !m.ultrawidePage));
  return picks.every(Boolean) ? picks : [];
}

function gameArt(steam) {
  return "https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/" + steam + "/library_hero.jpg";
}

function starterLinks(listings) {
  const row = $("starters").querySelector("div");
  for (const domain of Object.keys(starterPicks)) {
    const [first] = starterMods(domain,listings);
    if (!first) continue;
    const link = document.createElement("a");
    link.href = pageURL({starter:domain});
    link.dataset.domain = domain;
    const image = document.createElement("img");
    image.alt = "";
    image.onerror = () => artwork(image,first);
    image.src = gameArt(first.steam);
    const name = document.createElement("bdi");
    name.textContent = first.game;
    const arrow = document.createElement("span");
    arrow.textContent = "→";
    arrow.setAttribute("aria-hidden","true");
    link.append(image,name,arrow);
    row.append(link);
  }
  return (domain, term) => {
    for (const link of row.children) link.hidden = !!domain && domain !== link.dataset.domain;
    $("starters").hidden = !!term || !row.querySelector("a:not([hidden])");
  };
}

function showStarter(domain, picks, listings, community = null) {
  const first = picks[0];
  const filters = community ? {collection:community.id} : {starter:domain};
  const ref = community ? (community.id && "community:"+community.id) : "starter:"+domain;
  document.title = first.game + " · Starter collection | p1xel8ted";
  $("browse").hidden = false;
  $("browse").classList.add("starterView");
  const title = $("browse").querySelector("h1");
  title.translate = false;
  title.textContent = first.game;
  $("stats").textContent = community ? community.description : starterPicks[domain].summary;
  $("banner").onerror = () => { $("banner").onerror = null; $("banner").src = "assets/landscape.svg"; };
  $("banner").src = gameArt(first.steam);
  $("allGames").textContent = "Starter collections";
  $("allGames").href = pageURL({}) + "#starters";
  $("heading").textContent = "Starter collection";
  $("count").textContent = picks.length;
  $("starterActions").hidden = false;
  $("moreMods").href = pageURL({game:domain});
  if (community) communityHeader(community);
  const cards = new Map();
  for (const mod of picks) {
    const article = card(mod);
    article.querySelector(".game").href = pageURL({...filters,mod:key(mod)});
    cards.set(mod,article);
    $("cards").append(article);
  }
  loadCardReactions(cards);
  const save = $("saveStarter"), status = $("starterStatus");
  let busy = false;
  function update() {
    const complete = picks.every(mod => saved.has(mod)) && (!ref || collectionRefs().has(ref));
    save.disabled = busy || complete;
    save.querySelector("span").textContent = ref ? (complete ? "Collection saved" : "Save collection") :
      (complete ? "Saved" : "Save mods");
    status.hidden = true;
    showSavedRequirements(picks,listings,filters);
  }
  save.onclick = async () => {
    busy = save.disabled = true;
    const marks = $("cards").querySelectorAll(".mark");
    marks.forEach(mark => mark.disabled = true);
    let failed = false;
    try {
      if (profile?.account) {
        for (const mod of picks) {
          if (saved.has(mod)) continue;
          await profile.save(mod.page,true);
          saved.add(mod);
        }
      } else {
        const keys = guestKeys();
        for (const mod of picks) keys.add(guestId(mod));
        localStorage.setItem(bookmarkKey,JSON.stringify([...keys]));
        for (const mod of picks) saved.add(mod);
      }
      if (ref && !collectionRefs().has(ref)) await setCollectionRef(ref,true);
    } catch {
      failed = true;
    } finally {
      busy = false;
      marks.forEach(mark => mark.disabled = false);
      refreshBookmarks();
      update();
      status.hidden = false;
      status.textContent = failed ? "Couldn’t save the entire collection. Try again." :
        profile?.account ? "Saved to your account." : "Saved in this browser.";
    }
  };
  redrawSaved = update;
  update();
}

function browse(listings) {
  const mods = listings.filter((mod) => !mod.ultrawidePage);
  const starter = params.get("starter");
  const picks = starterMods(starter,mods);
  if (!onlySaved && picks.length) return showStarter(starter,picks,listings);
  const filterStarters = onlySaved ? null : starterLinks(mods);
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
  const section = onlySaved ? "savedMods" : "mods";
  const prefs = viewSettings(section);
  const explicit = location.hash==="#starters" || ["game","q","sort"].some(k=>params.has(k));
  gameOptions(explicit ? requestedGame : prefs.game);
  if (Object.hasOwn(compare,prefs.sort)) order.value = prefs.sort;
  if (Object.hasOwn(compare, params.get("sort"))) order.value = params.get("sort");
  query.value = (explicit ? params.get("q") : prefs.query) || "";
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
    $("banner").src = gameArt(app);
  }
  function draw() {
    updateGameSearch(query.value);
    const term = normalize(query.value);
    $("buildCollection").href = pageURL({create:"1",game:game.value,from:onlySaved ? "saved" : ""});
    filterStarters?.(game.value,term);
    const filters = { saved: onlySaved && "1", game: game.value, q: query.value.trim(), sort: order.value === "downloads" ? "" : order.value };
    const pool = onlySaved ? [...saved] : mods;
    const matches = pool.filter((mod) =>
      (!game.value || mod.domain === game.value) && normalize(mod.name + " " + mod.game).includes(term)
    );
    matches.sort(compare[order.value]);
    if (onlySaved) showSavedRequirements(matches, listings, filters);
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
  document.addEventListener("reaction-counts", () => {
    if (order.value === "reactions") draw();
  });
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
  function changed() {
    rememberView(section,query.value,order.value,"grid",game.value);
    draw();
  }
  game.onchange = () => {
    banner();
    changed();
  };
  order.onchange = query.oninput = changed;
  if (!onlySaved) query.addEventListener("input", () =>
    window.countCatalogueSearch?.(query,()=>$("cards").childElementCount > 0));
  $("reset").onclick = () => {
    if (onlySaved && !saved.size) return location.assign("/mods/");
    query.value = game.value = "";
    banner();
    changed();
    query.focus();
  };
  document.addEventListener("keydown", (event) => {
    if (event.key === "/" && !event.ctrlKey && !event.altKey && !event.metaKey && event.target.tagName !== "INPUT" && !$("accountDialog").open) {
      event.preventDefault();
      query.focus();
    }
  });
  banner();
  draw();
  if (location.hash === "#starters" && !$("starters").hidden) $("starters").scrollIntoView();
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

const enteredVersions = new Map();

function showSavedRequirements(matches, listings, filters) {
  const panel = $("savedRequirements");
  const groups = combinedRequirements(matches, listings).filter(g => g.items.size || g.warnings.size);
  panel.hidden = !groups.length;
  const total = groups.reduce((n,group) => n + group.items.size, 0);
  panel.querySelector("summary bdi").textContent = total ? number.format(total) : "";
  renderInstallPlan(panel.querySelector("div"),groups,filters);
}

function renderInstallPlan(content, groups, filters, listing) {
  content.replaceChildren();
  const checks = listing && $("versionChecks");
  if (checks) {
    checks.hidden = true;
    checks.querySelector("div").replaceChildren();
  }
  const href = mod => pageURL({...filters, mod:key(mod)});
  function add(parent, tag, text = "") {
    const node = document.createElement(tag);
    node.textContent = text;
    parent.append(node);
    return node;
  }
  function bundledNote(item, name) {
    const note = add(item,"p");
    add(note,"span","Included in");
    note.append(" ");
    add(note,"bdi",name);
  }
  function checkVersion(item, req) {
    if (checks) {
      checks.hidden = false;
      item = checks.querySelector("div");
    }
    const label = add(item,"label");
    if (listing) add(label,"bdi",req.name + " ≥ " + req.minimum);
    else add(label,"span","Installed version (optional)");
    const input = add(label,"input");
    input.type = "text";
    input.maxLength = 40;
    input.autocomplete = "off";
    input.placeholder = req.minimum;
    const result = add(item,"output");
    result.id = content.id + "-version-" + (checks || content).querySelectorAll("output").length;
    input.setAttribute("aria-describedby",result.id);
    const id = req.page || req.url || req.parents.keys().next().value.domain + "/" + req.name;
    input.value = enteredVersions.get(id) || "";
    input.oninput = () => {
      enteredVersions.set(id,input.value);
      const comparison = compareVersions(input.value,req.minimum);
      result.textContent = !input.value.trim() ? "" : comparison === null ? "Unrecognised version" :
        comparison < 0 ? "Version too old" : "Meets minimum version";
      result.classList.toggle("installWarning",comparison !== null && comparison < 0);
    };
    input.oninput();
  }
  for (const group of groups) {
    const section = add(content,"section");
    if (listing) $("installTitle").textContent = "Installation order";
    else {
      add(section,"h3",group.game).translate = false;
      showGuideWarnings(section,guideWarnings(null,group));
    }
    for (const {name,conflict,minimum} of group.warnings.values()) {
      const warning = add(section,"p");
      warning.className = "installWarning";
      add(warning,"bdi",name);
      warning.append(" ");
      add(warning,"span",minimum ? "Version too old" : "Incompatible with");
      warning.append(" ");
      add(warning,"bdi",minimum ? "≥ " + minimum : conflict);
    }
    if (group.cycle) {
      add(section,"p","Circular dependency. Check the mod instructions.").className = "installWarning";
      continue;
    }
    let step = 0;
    const list = add(section,"ul");
    for (const req of group.items.values()) {
      const item = add(list,"li");
      if (req.included) item.className = "bundled";
      else add(item,"bdi",++step).className = "installStep";
      item.append(requirementLink(req, req.dependency && href(req.dependency)));
      if (req.minimum) add(item,"bdi"," ≥ " + req.minimum);
      else if (req.dependency?.version && !req.included) add(item,"small",req.dependency.version).translate = false;
      if (saved.has(req.dependency)) add(item,"small","Saved");
      if (req.included) bundledNote(item,req.included);
      if (req.minimum) checkVersion(item,req);
      if (listing) {
        for (const notes of req.parents.values()) {
          for (const note of notes) add(item,"p",note);
        }
        continue;
      }
      const users = add(item,"details");
      add(users,"summary","Required by " + req.parents.size + (req.parents.size === 1 ? " mod" : " mods"));
      for (const [parent, notes] of [...req.parents].sort(([a],[b]) => compare.name(a,b))) {
        const line = add(users,"div");
        const link = add(line,"a",parent.name);
        link.href = href(parent);
        link.translate = false;
        for (const note of notes) add(line,"p",note);
      }
      if ([...req.parents.values()].some(notes => notes.size)) users.open = true;
    }
    for (const [mod,pack] of group.bundled) {
      const row = add(list,"li");
      row.className = "bundled";
      row.append(listing ? requirementLink({name:mod.name,url:$("files").href}) : requirementLink(mod,href(mod)));
      if (listing?.version) add(row,"small",listing.version).translate = false;
      bundledNote(row,pack);
    }
    if (group.final.length) {
      const last = add(section,"div");
      last.className = "installLast";
      add(last,"bdi",++step).className = "installStep";
      if (listing) {
        last.append(requirementLink({name:listing.name,url:$("files").href}));
        if (listing.version) add(last,"small",listing.version).translate = false;
        continue;
      }
      add(last,"strong",Object.hasOwn(filters,"collection") ? "Community collections" : filters.starter ? "Starter collection" : "Saved mods");
      for (const mod of group.final) {
        const link = add(last,"a",mod.name);
        link.href = href(mod);
        link.translate = false;
      }
    }
  }
}

function show(mod, mods) {
  current = mod;
  const url = "https://www.nexusmods.com/" + mod.domain + "/mods/" + mod.id;
  document.title = mod.name + " – " + mod.game + " | p1xel8ted";
  $("modLibrary").hidden = true;
  detail.hidden = false;
  setBookmark($("saveFix"), mod);
  profile?.followControl(mod);
  setShareLink(new URL(window.projectLinks?.[mod.page] || pageURL({mod:key(mod)}), location.origin).href);
  issueLink(mod.page, mod.name.includes(mod.game) ? mod.name : mod.game + " · " + mod.name);
  $("return").querySelector("span").textContent = onlySaved ? "Saved mods" : "Back to mods";
  const hasFilter = mods.some((m) => m.domain === requestedGame && (onlySaved || !m.ultrawidePage));
  $("return").href = pageURL({ saved: onlySaved && "1", game: hasFilter && requestedGame, sort: params.get("sort"), q: params.get("q") });
  if (!onlySaved && starterMods(params.get("starter"),mods).length) {
    $("return").href = pageURL({starter:params.get("starter")});
    $("return").querySelector("span").textContent = "Starter collection";
  }
  if (params.has("collection")) {
    $("return").href = pageURL({collection:params.get("collection")});
    $("return").querySelector("span").textContent = "Community collections";
  }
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
  $("files").href = url + "?tab=files";
  const plan = combinedRequirements([mod],mods);
  if (plan[0].items.size || plan[0].warnings.size) {
    const panel = $("dependencies");
    renderInstallPlan(panel,plan,{},mod);
    panel.hidden = false;
  }
  const sameGame = new Map(mods.filter(m => m.domain === mod.domain).map(m => [m.id,m]));
  const used = new Map();
  for (const m of sameGame.values()) for (const [, ,id] of m.requirements) {
    if (!sameGame.has(id)) continue;
    if (!used.has(id)) used.set(id,[]);
    used.get(id).push(m.id);
  }
  const dependants = dependencyPaths(used,mod.id).map(path => ({
    ...sameGame.get(path.at(-1)), via:path.slice(1,-1).map(id => sameGame.get(id).name)
  }));
  if (dependants.length && $("requiredBy")) {
    const panel = $("requiredBy");
    panel.querySelector("summary").textContent = "Required by " + dependants.length +
      (dependants.length === 1 ? " mod" : " mods");
    for (const other of dependants.sort(compare.name)) {
      const link = document.createElement("a");
      link.href = pageURL({ mod: key(other) });
      link.textContent = other.name;
      if (other.via.length) link.append(" ← " + other.via.reverse().join(" ← "));
      panel.querySelector("div").append(link);
    }
    panel.hidden = false;
  }
  $("images").href = url + "?tab=images";
  $("changes").href = url + "?tab=logs";
  $("release").href = url;
  setupGuide(mod,[],plan[0]);
  rememberProject(mod.page);
  const endorsements = $("nexusEndorsements");
  endorsements.querySelector("span").textContent = number.format(mod.endorsements);
  endorsements.title = endorsementLabel(mod);
  endorsements.setAttribute("aria-label", endorsements.title);
  showReactions(mod);
  if (mod.hasDescription) {
    loadDescription(mod).then(() => {
      if ($("guide").open) renderGuide();
    }).catch((error) => {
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
  else if (params.has("library")) await myLibrary();
  else if (["create","community","collection","edit","shared"].some(k=>params.has(k))) await openCommunity(mods);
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
