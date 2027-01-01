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
    totals.setAttribute("aria-hidden", "true");
    const copy = link.querySelector(".copy");
    if (copy) copy.append(totals);
    else link.querySelector(".info").before(totals);
    link.setAttribute("aria-description", labels.join(", "));
  } else {
    link.removeAttribute("aria-description");
  }
}

let requestedCardCounts = false;
let cardCounts = {};
const refreshedCards = new Set();
const reactionTotals = new WeakMap();
function reactionScore(game) {
  return reactionTotals.get(game) ?? totalReactions(game.reactions, cardCounts[game.page]);
}
function totalReactions(github = {}, local = {}) {
  return Object.keys(emoji).reduce((sum,k) => sum+(github[k] || 0)+(local[k] || 0),0);
}

async function loadCardReactions(cards) {
  const api = $("accountButton").dataset.api;
  if (requestedCardCounts || !api || location.protocol === "file:") return;
  requestedCardCounts = true;
  try {
    const response = await fetch(api + "/reactions", { signal: AbortSignal.timeout(8000) });
    if (!response.ok) return;
    const { games: counts } = await response.json();
    // Filtered mod cards may be created later, after this request finishes.
    cardCounts = counts;
    for (const [game, article] of cards) {
      // A newer count from an opened game takes precedence over the library snapshot.
      if (counts[game.page] && !refreshedCards.has(game)) {
        cardReactions(article, game.reactions, counts[game.page]);
      }
    }
    document.dispatchEvent(new Event("reaction-counts"));
  } catch {
    // Keep the catalog usable with just the counts from the build.
  }
}

const reactionsByPage = new Map();

function showCount(element, key, github, local) {
  const [icon, name] = emoji[key];
  const count = ((github || 0) + (local || 0)).toLocaleString("en-US");
  const detail = github === undefined ? "On this site" :
    local === undefined ? "GitHub only · View release" : "GitHub " + github + " · On this site " + local;
  element.textContent = icon + " " + count;
  if (github !== undefined) element.dataset.breakdown = detail;
  element.setAttribute("aria-label", name + ", " + count + " total. " + detail);
}

async function showReactions(game, github = {}, article) {
  const page = game.page;
  const mod = page.startsWith("mod:");
  const row = $("siteTotals");
  const choices = ["+1", "heart", "hooray", "rocket"];
  const online = $("accountButton").dataset.api && location.protocol !== "file:";
  $("reactionPanel").hidden = false;
  if (mod && !online) {
    row.hidden = true;
    return;
  }
  const signedIn = profile?.account;
  if (!mod) {
    $("githubNotice").hidden = !signedIn;
    if (signedIn) $("githubNotice").textContent = "Public on GitHub as @" + signedIn.login;
  }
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
  const key = "uwf-reactions-" + page;
  let service, counts, selected;
  try {
    // Signed-in mod totals already include guests. Only fixes have separate GitHub counts.
    if (mod && signedIn) {
      ({ counts, selected } = await profile.accountReactions(page));
    } else {
      service = await import("./requests.js");
      const [local, remote] = await Promise.all([
        service.getReactions(page),
        signedIn ? profile.accountReactions(page) : null,
      ]);
      counts = local.counts;
      if (remote) {
        github = remote.counts;
        selected = remote.selected;
      }
    }
  } catch (error) {
    if (current !== game) return;
    if (!mod) row.setAttribute("aria-label", "GitHub reactions");
    row.replaceChildren();
    githubLinks(false);
    const retry = document.createElement("button");
    const reconnect = signedIn && !mod && [401, 428].includes(error.status);
    retry.textContent = reconnect ? "Reconnect GitHub" : "Retry reactions";
    retry.onclick = reconnect ? () => profile.signIn().catch(profile.report) : () => showReactions(game, github, article);
    row.append(retry);
    if (mod) {
      const message = document.createElement("small");
      message.textContent = "Couldn’t load reactions.";
      row.append(message);
    } else if (signedIn) $("githubNotice").textContent = error.message;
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
    if (signedIn && !mod) button.setAttribute("aria-describedby", "githubNotice");
    button.onclick = async () => {
      if (saving) return;
      saving = true;
      message.textContent = "";
      const active = !mine.has(id);
      pressed(button, active);
      button.setAttribute("aria-busy", "true");
      let result;
      try {
        result = signedIn ? await profile.accountReactions(page, { reaction: id, active }) :
          await service.setReaction(page, id, active);
      } catch (error) {
        pressed(button, mine.has(id));
        if (signedIn && !mod && [401, 428].includes(error.status)) return showReactions(game, github, article);
        message.textContent = "Reaction not saved. " + error.message;
        return;
      } finally {
        button.removeAttribute("aria-busy");
        saving = false;
      }
      if (signedIn) {
        if (mod) counts = result.counts;
        else github = result.counts;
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
    reactionTotals.set(game, totalReactions(github, totals));
    if (article) {
      refreshedCards.add(game);
      cardReactions(article, github, totals);
    }
    for (const button of buttons) {
      const id = button.dataset.reaction;
      showCount(button, id, mod ? undefined : github[id] || 0, totals[id] || 0);
      pressed(button, mine.has(id));
    }
  }
  update(counts);
  row.replaceChildren(...buttons);
  githubLinks(true);
  row.append(message);
}
