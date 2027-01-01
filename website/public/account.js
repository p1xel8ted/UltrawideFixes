const $ = id => document.getElementById(id);
const dialog = $("accountDialog");
const button = $("accountButton");
const { api, client } = button.dataset;
const sessionKey = "uwf-session";
const pendingKey = "uwf-github-login";
const messageKey = "uwf-login-message";
const writes = new Set();
let token;
let catalog;
export let account;

export function authorization() {
  return token ? { Authorization: "Bearer " + token } : {};
}

export function report(error) {
  const region = dialog.open ? $("accountMessage") : $("accountError");
  region.textContent = error.message;
  region.hidden = false;
}

async function call(path, data) {
  const response = await fetch(api + "/account" + path, {
    method: data ? "POST" : "GET",
    headers: { ...authorization(), ...(data && { "Content-Type": "application/json" }) },
    body: data && JSON.stringify(data),
    keepalive: path === "/save" || path === "/follow" || (!!data && path.startsWith("/reactions/mod:")),
    signal: AbortSignal.timeout(20000),
    redirect: "error",
  });
  const result = await response.json();
  if (!response.ok) {
    if (response.status === 401) sessionStorage.removeItem(sessionKey);
    throw new Error(result.error || "Couldn’t load your account. Please try again.");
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

function base64url(bytes) {
  return btoa(String.fromCharCode(...bytes)).replaceAll("+", "-").replaceAll("/", "_").replaceAll("=", "");
}

async function signIn() {
  const state = crypto.randomUUID();
  const verifier = base64url(crypto.getRandomValues(new Uint8Array(32)));
  const hash = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(verifier));
  const back = location.pathname === "/mods/" ? "/mods/" + location.search + location.hash : location.hash;
  sessionStorage.setItem(pendingKey, JSON.stringify({ state, verifier, back, start: Date.now() }));
  const params = new URLSearchParams({
    client_id: client,
    redirect_uri: location.origin + "/",
    state,
    code_challenge: base64url(new Uint8Array(hash)),
    code_challenge_method: "S256",
  });
  location.assign("https://github.com/login/oauth/authorize?" + params);
}

async function restore(params) {
  if (params) {
    const pending = JSON.parse(sessionStorage.getItem(pendingKey) || "null");
    sessionStorage.removeItem(pendingKey);
    if (!pending || pending.state !== params.get("state") || Date.now() - pending.start > 600000) {
      throw new Error("GitHub sign-in expired. Please start again.");
    }
    if (pending.back?.startsWith("#")) history.replaceState(null, "", location.origin + "/" + pending.back);
    // GitHub always returns to /. Only resume the local mods route after checking state.
    const mods = /^\/mods\/(?:[?#]|$)/.test(pending.back);
    try {
      if (!params.get("code")) throw new Error("Sign-in cancelled. You’re browsing as a guest.");
      const result = await call("/login", { code: params.get("code"), verifier: pending.verifier });
      sessionStorage.setItem(sessionKey, result.token);
      if (pending.back === "#manage" && result.account.manager) {
        location.replace("/UltrawideFixes/manage/");
        return;
      }
      if (!mods) {
        token = result.token;
        return result.account;
      }
    } catch (error) {
      if (!mods) throw error;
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
  token = sessionStorage.getItem(sessionKey);
  if (token) return (await call("")).account;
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
  const count = followed().filter(hasUpdate).length;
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
  for (const game of followed()) {
    const link = document.createElement("a");
    const mod = game.page.startsWith("mod:");
    link.href = mod ? "/mods/?mod=" + encodeURIComponent(game.page.slice(4)) : "/#game/" + game.page;
    link.target = "_self";
    link.onclick = () => dialog.close();
    const fresh = hasUpdate(game);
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
      if (sessionStorage.getItem(sessionKey)) return report(error);
    }
    sessionStorage.removeItem(sessionKey);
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
  const photo = $("profileImage");
  photo.onload = () => photo.hidden = false;
  photo.src = "https://github.com/" + encodeURIComponent(account.login) + ".png?size=64";
  badge();
  loadOtherFollows().then(() => {
    badge();
    if (dialog.open) showLists();
  }).catch(report);
}

export async function save(page, active) {
  await trackWrite(call("/save", { page, active }));
  account.saved = account.saved.filter(id => id !== page);
  if (active) account.saved.push(page);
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
