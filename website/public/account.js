import { updateFeed } from "./feed.js";
const $ = id => document.getElementById(id);
const dialog = $("accountDialog");
const button = $("accountButton");
const { api, client } = button.dataset;
const sessionKey = "uwf-session";
const rememberedKey = "uwf-site-login";
const pendingKey = "uwf-github-login";
const messageKey = "uwf-login-message";
const writes = new Set();
let token;
let catalog;
let feed;
export let account;

function forgetLogin() {
  const marker = localStorage.getItem(rememberedKey);
  window.dispatchEvent(new CustomEvent("site-logout", {detail:marker}));
  localStorage.removeItem(rememberedKey);
}

export function authorization() {
  if (token === "Session") return { Authorization: "Session" };
  return token ? { Authorization: "Bearer " + token } : {};
}

// Only a change notification is shared between tabs. The cookie is HttpOnly.
window.addEventListener("storage", event => {
  if (event.key !== rememberedKey && event.key !== "uwf-owner-logout") return;
  sessionStorage.removeItem(sessionKey);
  if (!sessionStorage.getItem(pendingKey)) location.reload();
});

export function report(error) {
  const region = dialog.open ? $("accountMessage") : $("accountError");
  region.textContent = error.message;
  region.hidden = false;
}

async function call(path, data) {
  const response = await fetch(api + "/account" + path, {
    method: data ? "POST" : "GET",
    credentials: "include",
    headers: { ...authorization(), ...(data && { "Content-Type": "application/json" }) },
    body: data && JSON.stringify(data),
    keepalive: path === "/library" || path === "/feed/read" || path === "/save" || path === "/follow" || (!!data && path.startsWith("/reactions/mod:")),
    signal: AbortSignal.timeout(20000),
    redirect: "error",
  });
  const result = await response.json();
  if (!response.ok) {
    const error = new Error(result.error || "Couldn’t load your account. Please try again.");
    error.status = response.status;
    throw error;
  }
  return result;
}

export async function trackWrite(write) {
  writes.add(write);
  try {
    return await write;
  } finally {
    writes.delete(write);
  }
}

// A full navigation immediately after a click can read the account before its write lands.
document.addEventListener("click", async (event) => {
  if (!writes.size || event.defaultPrevented || event.button || event.ctrlKey || event.shiftKey || event.metaKey || event.altKey) return;
  const link = event.target.closest("a[href]");
  if (!link || link.origin !== location.origin || link.target === "_blank") return;
  if (link.pathname === location.pathname && link.search === location.search) return;
  event.preventDefault();
  const href = link.href;
  const results = await Promise.allSettled(writes);
  if (results.every(result => result.status === "fulfilled")) location.assign(href);
});

export async function signIn() {
  const back = document.documentElement.dataset.project ? location.pathname + location.hash :
    location.pathname === "/mods/" ? "/mods/" + location.search + location.hash : location.hash;
  await (await import("./github-login.js")).signIn(client, back);
}

async function restore(params) {
  if (params) {
    const pending = JSON.parse(sessionStorage.getItem(pendingKey) || "null");
    sessionStorage.removeItem(pendingKey);
    if (!pending || pending.state !== params.get("state") || Date.now() - pending.start > 600000) {
      throw new Error("GitHub sign-in expired. Please start again.");
    }
    if (pending.back?.startsWith("#")) history.replaceState(null, "", location.origin + "/" + pending.back);
    // Only resume recognised local pages after checking state.
    const resume = /^\/(?:mods\/[a-z0-9-]+|fixes)\/[a-z0-9-]+\/(?:#.*)?$/.test(pending.back) ||
      /^\/mods\/(?:[?#]|$)/.test(pending.back) ||
      /^\/(?:games\/[A-Za-z0-9_-]+|UltrawideFixes\/whats-new)\/$/.test(pending.back);
    try {
      if (!params.get("code")) throw new Error("Sign-in cancelled. You’re browsing as a guest.");
      const result = await call("/login", { code: params.get("code"), verifier: pending.verifier,
        rememberSite: true });
      // Preserve the short tab login for browsers that reject cross-site cookies.
      token = "Session";
      try {
        await call("");
        sessionStorage.removeItem(sessionKey);
        localStorage.setItem(rememberedKey, crypto.randomUUID());
      } catch {
        token = result.token;
        sessionStorage.setItem(sessionKey, token);
      }
      if (["#manage","#manage-roadmap"].includes(pending.back) && result.account.manager) {
        location.replace("/UltrawideFixes/manage/" + (pending.back === "#manage-roadmap" ? "#roadmap" : ""));
        return;
      }
      if (!resume) {
        return result.account;
      }
    } catch (error) {
      if (!resume) throw error;
      sessionStorage.setItem(messageKey, error.message);
    }
    location.replace(location.origin + pending.back);
    return;
  }
  const message = sessionStorage.getItem(messageKey);
  if (message) {
    sessionStorage.removeItem(messageKey);
    report(new Error(message));
  }
  token = sessionStorage.getItem(sessionKey) || (localStorage.getItem(rememberedKey) && "Session");
  if (token) {
    try {
      return (await call("")).account;
    } catch (error) {
      if (error.status !== 401) throw error;
      if (token === "Session") forgetLogin();
      sessionStorage.removeItem(sessionKey);
      token = null;
    }
  }
}

function followed() {
  return catalog.filter(game => Object.hasOwn(account.following, game.page))
    .sort((a, b) => Date.parse(b.updated) - Date.parse(a.updated));
}

async function loadOtherFollows() {
  const local = new Set(catalog.map(item => item.page));
  if (!Object.keys(account.following).some(page => !local.has(page))) return;
  const response = await fetch("follow-pages.json", { signal: AbortSignal.timeout(5000) });
  if (!response.ok) throw new Error("Couldn’t load the other collection’s updates.");
  const pages = await response.json();
  catalog = catalog.concat(pages.filter(item => !local.has(item.page) && Object.hasOwn(account.following, item.page)));
}

function hasUpdate(game) {
  return Date.parse(game.updated) > Date.parse(account.following[game.page]);
}

function badge() {
  const count = feed?.unread() ?? followed().filter(hasUpdate).length;
  $("unread").hidden = !count;
  $("unread").textContent = count;
  button.setAttribute("aria-label", "Account for " + account.login + (count ? ", " + count + " updates" : ""));
}

function listItem(name, status) {
  const row = document.createElement("div");
  const title = document.createElement("bdi");
  const note = document.createElement("span");
  title.textContent = name;
  note.textContent = status;
  row.append(title, note);
  return row;
}

function showLists() {
  const following = $("followingList");
  const requests = $("trackedRequests");
  following.replaceChildren();
  requests.replaceChildren();
  for (const [hub,name] of Object.entries(account.games || {})) {
    const link = document.createElement("a");
    link.href = "/games/" + encodeURIComponent(hub) + "/";
    link.target = "_self";
    link.append(listItem(name,"Following game"));
    following.append(link);
  }
  for (const game of followed()) {
    const link = document.createElement("a");
    const mod = game.page.startsWith("mod:");
    link.href = mod ? "/mods/?mod=" + encodeURIComponent(game.page.slice(4)) : "/#game/" + game.page;
    link.target = "_self";
    link.onclick = () => dialog.close();
    const fresh = feed?.fresh(game.page) ?? hasUpdate(game);
    const name = mod ? game.name + " · " + game.game : game.name;
    link.append(listItem(name, fresh ? "New update" : mod ? "View mod" : "View fix"));
    if (fresh) link.className = "fresh";
    following.append(link);
  }
  if (!following.childElementCount) following.textContent = "Choose Follow updates on a fix or mod to see new versions here.";
  for (const request of account.requests) requests.append(listItem(request.name, request.status));
  if (!requests.childElementCount) requests.textContent = "No requests submitted while signed in.";
}

async function openAccount() {
  $("accountMessage").textContent = "";
  if (account) showLists();
  dialog.showModal();
  if (!account) return;
  try {
    const latest = (await call("")).account;
    account.requests = latest.requests;
    showLists();
  } catch (error) {
    if (dialog.open) report(error);
  }
}

export async function initialize(games, params) {
  catalog = games;
  button.hidden = false;
  button.onclick = openAccount;
  $("accountClose").onclick = $("stayGuest").onclick = () => dialog.close();
  $("continueGithub").onclick = () => signIn().catch(report);
  $("signOut").onclick = async () => {
    try {
      await call("/logout", {});
    } catch (error) {
      if (error.status !== 401) return report(error);
    }
    sessionStorage.removeItem(sessionKey);
    forgetLogin();
    localStorage.setItem("uwf-owner-logout", crypto.randomUUID());
    location.reload();
  };
  for (const link of $("signedInPanel").querySelectorAll(":scope > a")) link.onclick = () => dialog.close();
  try {
    account = await restore(params);
  } catch (error) {
    token = null;
    report(error);
  }
  if (!account) {
    if (location.hash === "#manage" && !params) await openAccount();
    return;
  }
  $("signInPrompt").hidden = true;
  if ($("manageProjects")) $("manageProjects").hidden = !account.manager;
  if (location.hash === "#manage") {
    if (account.manager) location.replace("/UltrawideFixes/manage/");
    else report(new Error("Project management is restricted to the site owner."));
  }
  $("signedInPanel").hidden = false;
  $("accountTitle").textContent = "@" + account.login;
  button.querySelector("span").textContent = account.login;
  button.dataset.initial = account.login[0].toUpperCase();
  const photo = $("profileImage");
  photo.onload = () => photo.hidden = false;
  photo.src = "https://github.com/" + encodeURIComponent(account.login) + ".png?size=64";
  feed = updateFeed(call,trackWrite,badge,account.login);
  feed.refresh();
  badge();
  loadOtherFollows().then(() => {
    badge();
    if (dialog.open) showLists();
  }).catch(report);
}

export function collections(data) {
  return data ? trackWrite(call("/collections",data)) : call("/collections");
}

export function personal(data) {
  return data ? trackWrite(call("/library",data)) : call("/library");
}

export async function save(page, active) {
  await trackWrite(call("/save", { page, active }));
  account.saved = account.saved.filter(id => id !== page);
  if (active) account.saved.push(page);
  feed.refresh();
}

export function followControl(game) {
  const control = $("followGame");
  control.hidden = !game;
  control.dataset.page = game?.page || "";
  if (!game) return;
  const page = game.page;
  const active = account && Object.hasOwn(account.following, page);
  control.setAttribute("aria-pressed", !!active);
  control.querySelector("span").textContent = active ? "Following" : "Follow updates";
  control.title = active ? "Stop following updates" : "Show new versions in your account";
  if (!account) {
    control.onclick = openAccount;
    return;
  }
  const change = async follow => {
    control.disabled = true;
    try {
      await trackWrite(call("/follow", { page, active: follow, updated: game.updated }));
      if (follow) account.following[page] = game.updated;
      else delete account.following[page];
      feed.refresh();
      badge();
      if (control.dataset.page === page) followControl(game);
    } catch (error) {
      report(error);
    } finally {
      control.disabled = false;
    }
  };
  control.onclick = () => change(!active);
  if (active && hasUpdate(game)) change(true);
}

export function accountReactions(page, data) {
  const request = call("/reactions/" + page, data);
  return data ? trackWrite(request) : request;
}
