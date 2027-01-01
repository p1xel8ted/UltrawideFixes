"use strict";

const $ = (id) => document.getElementById(id);
const pressed = (button, active) => button.setAttribute("aria-pressed", active);
const detail = $("detail");
const notes = $("notes");
const viewer = $("viewer");
const fallback = "assets/landscape.svg";
const saved = new Set();
const bookmarkItems = new Map();
let profile;
let current;

function issueLink(page, title) {
  const link = $("reportIssue");
  showCompatibility(page);
  if (!link) return;
  const target = page && issueTargets[page];
  link.hidden = !target;
  if (!target) return;
  const [repo, version] = target;
  // Only canonical public links. Never include search, sign-in or session parameters.
  const route = page.startsWith("mod:") ? "mods/?mod=" + encodeURIComponent(page.slice(4)) : "#game/" + page;
  const url = new URL("https://github.com/" + repo + "/issues/new");
  url.searchParams.set("title", "[" + title + "] ");
  url.searchParams.set("body", [
    "Project: " + title,
    "Page: https://www.p1xel8ted.dev/" + route,
    version && "Latest listed version: " + version,
    "Installed version and game build: ",
    "Platform and store: ",
    "Resolution: ",
    "\n### What happened?\n",
    "\n### What did you expect?\n",
    "\n### Steps to reproduce\n",
    "\n<!-- Attach relevant logs or screenshots here. Remove personal details before posting. -->",
  ].filter(Boolean).join("\n"));
  link.href = url.href;
}

let compatibilityView;
function showCompatibility(page) {
  const section = $("compat");
  const api = $("accountButton")?.dataset.api;
  const view = compatibilityView = {};
  section.hidden = true;
  if (!page || !api || !issueTargets[page]) return;
  const signedIn = !!profile?.account;
  const endpoint = api + (signedIn ? "/account" : "") + "/compatibility/" + page;
  const choices = $("compatChoices");
  const editor = $("compatEditor");
  const note = $("compatNote");
  const message = $("compatMessage");
  const remove = $("compatRemove");
  const issue = $("compatIssue");
  const retry = $("compatRetry");
  const buttons = [...choices.children];
  let snapshot, selection;
  editor.hidden = remove.hidden = issue.hidden = retry.hidden = choices.hidden = true;
  message.textContent = note.value = "";
  $("compatVersion").replaceChildren();
  const tested = $("tested");
  tested.hidden = true;
  tested.open = false;
  function select(status) {
    selection = status;
    for (const button of buttons) pressed(button, button.value === status);
  }
  function render() {
    const {mine, totals, version, build} = snapshot;
    const info = $("compatVersion");
    tested.hidden = !snapshot.checks?.length;
    tested.querySelector("ul").replaceChildren(...(snapshot.checks || []).map(check => {
      const li = document.createElement("li");
      li.textContent = [check.date, check.platform, check.version].filter(Boolean).join(" · ");
      return li;
    }));
    info.replaceChildren();
    const versionLabel = /^\d{4}-\d\d-\d\d$/.test(version) ? "Updated" : "Version";
    for (const [label,value] of [[versionLabel,version],["Latest observed Steam build",build]]) {
      if (!value) continue;
      const item = document.createElement("span");
      item.append(label, " ", String(value));
      info.append(item);
    }
    choices.hidden = false;
    for (const button of buttons) button.querySelector("b").textContent = totals[button.value] || 0;
    select(mine?.status);
    note.value = mine?.note || "";
    editor.hidden = true;
    message.textContent = mine ? "Report saved" : signedIn ? "" : "Sign in to report";
    remove.hidden = !mine;
    issue.hidden = !mine || mine.status === "working";
    if (!issue.hidden) {
      const url = new URL($("reportIssue").href);
      const context = ["Compatibility: " + mine.status, build && "Latest observed Steam build: " + build].filter(Boolean);
      url.searchParams.set("body", context.join("\n") + "\n" + url.searchParams.get("body"));
      issue.href = url.href;
    }
  }
  async function load(status) {
    const controls = [...section.querySelectorAll("button,textarea")];
    for (const control of controls) control.disabled = true;
    retry.hidden = true;
    try {
      const response = await fetch(endpoint, {
        credentials:signedIn ? "include" : "omit", redirect:"error", signal:AbortSignal.timeout(12000),
        headers:{...(signedIn && profile.authorization()), ...(status && {"Content-Type":"application/json"})},
        method:status ? "POST" : "GET",
        body:status && JSON.stringify({status, note:["partial","broken"].includes(status) ? note.value : "",
          version:snapshot.version, build:snapshot.build})
      });
      if (!response.ok) throw response;
      const result = await response.json();
      if (view !== compatibilityView) return;
      snapshot = result;
      render();
      if (status) {
        const button = buttons.find(b => b.value === (status === "remove" ? "working" : status));
        button.disabled = false;
        button.focus({preventScroll:true});
      }
    } catch (error) {
      if (view !== compatibilityView) return;
      if (status === "working") render();
      message.textContent = error.status === 409 ? "Version changed. Reload reports." : "Couldn’t sync reports.";
      if (!snapshot || error.status === 409) {
        retry.hidden = false;
        choices.hidden = editor.hidden = remove.hidden = issue.hidden = true;
      }
    } finally {
      if (view === compatibilityView) {
        section.hidden = false;
        for (const control of controls) control.disabled = false;
      }
    }
  }
  for (const button of buttons) button.onclick = () => {
    if (!signedIn) return $("accountButton").click();
    select(button.value);
    if (selection === "working") return load(selection);
    editor.hidden = false;
    issue.hidden = remove.hidden = true;
    message.textContent = "";
    note.focus();
  };
  $("compatSend").onclick = () => load(selection);
  $("compatCancel").onclick = () => {
    const button = buttons.find(b => b.value === selection);
    render();
    button.focus();
  };
  remove.onclick = () => load("remove");
  retry.onclick = () => load();
  load();
}

function updateGameSearch(value) {
  const link = $("allGames");
  if (!link) return;
  const term = value.trim();
  link.href = "/games/" + (term ? "?q=" + encodeURIComponent(term) : "");
  link.textContent = term ? "Search all games and projects" : "Browse all games and projects";
}

function showHub(id) {
  if (!id) return;
  const group = document.createElement("span");
  const link = document.createElement("a");
  link.className = "hubLink";
  link.href = "/games/" + encodeURIComponent(id) + "/";
  link.target = "_self";
  link.textContent = "Game hub";
  group.append(link);
  $("meta").append(group);
}
let redrawSaved;

function guestKeys() {
  try {
    const keys = JSON.parse(localStorage.getItem(bookmarkKey) || "[]");
    return new Set(Array.isArray(keys) ? keys : []);
  } catch {
    return new Set();
  }
}

// Back and Forward can restore an entire page with an old account or list.
window.addEventListener("pageshow", (event) => {
  if (event.persisted) location.reload();
});

async function loadBookmarks(items, params) {
  if ($("accountButton").dataset.client && location.protocol !== "file:") {
    try {
      profile = await import("./account.js");
      await profile.initialize(items, params);
    } catch {
      $("accountError").hidden = false;
      $("accountError").textContent = "Sign-in is unavailable. You’re browsing as a guest.";
    }
  }
  if (profile?.account) {
    document.dispatchEvent(new CustomEvent("site-account", {detail:profile.account}));
    for (const item of items) if (profile.account.saved.includes(item.page)) saved.add(item);
    offerImport();
  } else {
    function restoreGuest() {
      const keys = guestKeys();
      saved.clear();
      for (const item of items) if (keys.has(guestId(item))) saved.add(item);
    }
    restoreGuest();
    window.addEventListener("storage", (event) => {
      if (event.key !== bookmarkKey && event.key !== null) return;
      restoreGuest();
      refreshBookmarks();
      redrawSaved?.();
    });
  }
  refreshBookmarks();
}

function refreshBookmarks() {
  $("total").textContent = saved.size || "";
  for (const [button, item] of bookmarkItems) button.setAttribute("aria-pressed", saved.has(item));
}

function setBookmark(button, item) {
  bookmarkItems.set(button, item);
  button.setAttribute("aria-pressed", saved.has(item));
  button.setAttribute("aria-label", "Save " + item.name + (item.game ? " for " + item.game : ""));
  button.onclick = async () => {
    const active = !saved.has(item);
    if (profile?.account) {
      button.disabled = true;
      try {
        await profile.save(item.page, active);
      } catch (error) {
        profile.report(error);
        return;
      } finally {
        button.disabled = false;
      }
    } else {
      try {
        // Another tab may have bookmarked something since the last render.
        const keys = guestKeys();
        if (active) keys.add(guestId(item));
        else keys.delete(guestId(item));
        localStorage.setItem(bookmarkKey, JSON.stringify([...keys]));
      } catch {
        // A disabled or full local store should not prevent browsing.
      }
    }
    if (active) saved.add(item);
    else saved.delete(item);
    refreshBookmarks();
    redrawSaved?.(item);
  };
}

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

let shots = [];
let position = 0;

// Prepare icons once before cloning the templates.
for (const root of [document, ...Array.from(document.querySelectorAll("template"), (t) => t.content)]) {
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

function setImage(img, url, onFailure) {
  img.onerror = () => {
    img.onerror = null;
    img.src = fallback;
    img.alt = "";
    onFailure?.();
  };
  img.src = url || fallback;
}

function ordinaryClick(event) {
  return !event.button && !event.ctrlKey && !event.shiftKey && !event.altKey && !event.metaKey;
}

function decodeSection(value) {
  try {
    return decodeURIComponent(value || "");
  } catch {
    return "";
  }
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

const stacked = matchMedia("(max-width: 800px)");
stacked.addEventListener("change", () => { $("contents").open = !stacked.matches; });

function sectionLinks(sectionURL) {
  // Real URLs allow copying a section or opening it in a new tab. Jumping within
  // the notes should still leave the library one press of Back away.
  function target(link, id) {
    const section = id.slice("release-".length);
    link.href = sectionURL(encodeURIComponent(section));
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
  $("contents").open = !stacked.matches;
  $("contents").hidden = !$("sections").childElementCount;
}

function setupScreenshots(images) {
  // Keep images that link elsewhere (such as support buttons) out of the viewer.
  shots = [...images].filter((image) => {
    const link = image.closest("a");
    return !link || link.href === image.src;
  });
  shots.forEach((image, index) => {
    let link = image.closest("a");
    if (!link) {
      link = document.createElement("a");
      image.replaceWith(link);
      link.href = image.src;
      link.target = "_blank";
      link.rel = "noopener noreferrer";
      link.append(image);
    }
    link.setAttribute("aria-label", "Enlarge screenshot " + (index + 1));
    link.setAttribute("aria-haspopup", "dialog");
    link.onclick = (event) => {
      if (!ordinaryClick(event)) return;
      event.preventDefault();
      position = index;
      showShot(0);
      viewer.showModal();
    };
  });
}

let shareTimer;
let shareURL;
function setShareLink(url) {
  shareURL = url;
  clearTimeout(shareTimer);
  $("share").querySelector("span").textContent = "Copy link";
  $("shareURL").hidden = true;
}

$("share").onclick = async () => {
  const url = shareURL;
  try {
    await navigator.clipboard.writeText(url);
    if (shareURL !== url) return;
    const label = $("share").querySelector("span");
    label.textContent = "Copied!";
    clearTimeout(shareTimer);
    shareTimer = setTimeout(() => label.textContent = "Copy link", 2000);
  } catch {
    if (shareURL !== url) return;
    const field = $("shareURL");
    field.hidden = false;
    field.value = url;
    field.select();
  }
};

function showShot(step) {
  const n = shots.length;
  position = (position + step + n) % n;
  const image = shots[position];
  $("shot").alt = image.alt || $("title").textContent + " screenshot " + (position + 1);
  $("original").href = image.src;
  $("position").textContent = position + 1 + " / " + n;
  $("position").hidden = $("before").hidden = $("after").hidden = n < 2;
  setImage($("shot"), image.src, () => {
    $("position").hidden = false;
    $("position").textContent = "Screenshot unavailable";
  });
}

$("before").onclick = () => showShot(-1);
$("after").onclick = () => showShot(1);
$("close").onclick = () => viewer.close();
viewer.onclick = (event) => {
  if (event.target === viewer) viewer.close();
};
viewer.onkeydown = (event) => {
  if (event.ctrlKey || event.metaKey || event.altKey) return;
  if (event.key === "ArrowLeft") showShot(-1);
  if (event.key === "ArrowRight") showShot(1);
};
