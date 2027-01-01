const $ = id => document.getElementById(id);
function make(tag, text, className) {
  const node = document.createElement(tag);
  if (text) node.textContent = text;
  if (className) node.className = className;
  return node;
}

export function updateFeed(call, trackWrite, badge, login) {
  const dialog = $("feed"), filter = $("feedFilter"), list = $("feedList");
  const message = $("feedMessage"), all = $("feedRead");
  let entries, changes, revision = 0, marking = false;
  const consent = $("feedNotify"), permission = $("feedPermission");
  const key = "uwf-alerts:"+login;
  const supported = consent && login && window.isSecureContext && typeof Notification === "function";
  const enabled = () => {
    try { return supported && Notification.permission === "granted" && localStorage.getItem(key) !== null; }
    catch { return false; }
  };
  let alertsTimer, notice;
  function syncAlerts() {
    if (!supported) return;
    consent.checked = enabled();
    clearInterval(alertsTimer);
    if (consent.checked) alertsTimer = setInterval(refresh,15*60*1000);
    else notice?.close();
  }
  function unavailable() {
    permission.textContent = "Notifications are unavailable. Check your browser settings.";
    try { localStorage.removeItem(key); } catch {}
    syncAlerts();
  }
  function latest() {
    return entries.reduce((last,item)=>item.following && item.unread ? Math.max(last,item.at) : last,0);
  }
  function notify() {
    if (!supported) return;
    consent.disabled = false;
    if (!enabled()) {
      if (consent.checked) syncAlerts();
      return;
    }
    try {
      const at = latest();
      if (at <= Number(localStorage.getItem(key))) return;
      localStorage.setItem(key,String(at));
      if (dialog.open) return;
      notice = new Notification("p1xel8ted", {body:$("feedAlertText").textContent,
        tag:"uwf-updates", icon:new URL("assets/projects/update.svg",import.meta.url).href});
      notice.onclick = () => {
        notice.close();
        window.focus();
        if (!dialog.open && enabled()) open();
      };
    } catch { unavailable(); }
  }
  if (supported) {
    $("feedAlerts").hidden = false;
    syncAlerts();
    consent.onchange = async () => {
      permission.textContent = "";
      consent.disabled = true;
      try {
        if (consent.checked) {
          if (await Notification.requestPermission() !== "granted") return unavailable();
          localStorage.setItem(key,String(latest()));
        } else localStorage.removeItem(key);
        syncAlerts();
      } catch { unavailable(); }
      finally { consent.disabled = false; }
    };
    window.addEventListener("storage",event=>{ if (event.key === key || !event.key) syncAlerts(); });
  }
  const unread = () => entries?.filter(item => item.unread).length;
  const fresh = page => entries?.find(item => item.page === page)?.unread;
  const date = ms => new Intl.DateTimeFormat(window.siteLocale === "en" ? "en-GB" : window.siteLocale, {dateStyle:"medium"}).format(ms);
  function draw() {
    badge();
    if (!dialog.open || !entries) return;
    const shown = entries.filter(item => filter.value === "all" || item[filter.value]);
    all.disabled = marking || !unread();
    message.textContent = shown.length ? "" : !entries.length ?
      "Save or follow a fix or mod to see updates here." :
      filter.value === "unread" ? "You’re all caught up." : "No matching updates.";
    const active = list.contains(document.activeElement) && document.activeElement;
    const page = active?.closest?.(".feedRow")?.dataset.page;
    list.replaceChildren(...shown.map(row));
    if (page) {
      const replacement = [...list.children].find(el => el.dataset.page === page);
      (replacement?.querySelector(active.tagName === "BUTTON" ? "button" :
        active.className === "feedName" ? ".feedName" : ".feedActions a") || filter).focus({preventScroll:true});
    }
  }
  async function mark(items, origin) {
    if (marking || !items.length) return;
    marking = true;
    ++revision;
    all.disabled = true;
    if (origin) origin.disabled = true;
    try {
      await trackWrite(call("/feed/read", {items:items.map(({page,at}) => ({page,at}))}));
      for (const item of items) item.unread = false;
      try { localStorage.setItem("uwf-feed-change",crypto.randomUUID()); } catch {}
    } catch {
      message.textContent = "Couldn’t mark updates as read.";
      if (origin) origin.disabled = false;
      return;
    } finally {
      marking = false;
      all.disabled = !unread();
    }
    draw();
    if (dialog.open && origin && !dialog.contains(document.activeElement)) filter.focus({preventScroll:true});
  }
  function row(item) {
    const mod = item.page.startsWith("mod:");
    const collection = item.page.startsWith("collection:");
    const url = collection ? "/mods/?collection=" + item.page.slice(11) :
      mod ? "/mods/?mod=" + encodeURIComponent(item.page.slice(4)) : "/#game/" + item.page;
    const entry = make("article", "", "feedRow");
    entry.dataset.page = item.page;
    const line = make("div","","feedLine");
    if (item.unread) line.append(make("strong","Unread"));
    if (item.saved) line.append(make("span","Saved"));
    if (item.following) line.append(make("span","Following"));
    line.append(make("bdi",date(item.at)));
    const name = make("a","","feedName");
    name.href = url;
    name.target = "_self";
    name.append(make("bdi",item.game && !item.name.includes(item.game) ? item.game + " · " + item.name : item.name));
    const meta = make("div","","feedMeta");
    meta.append(make("span",collection ? "Community collections" : mod ? "Nexus Mods" : "GitHub"));
    if (item.version && item.version !== item.updated.slice(0,10)) meta.append(make("bdi",item.version));
    if (item.at !== Date.parse(item.updated)) meta.append(make("span","Updated"),make("bdi",date(Date.parse(item.updated))));
    entry.append(line,name,meta);
    if (item.warning) {
      const warning = make("div","","feedWarning");
      warning.append(make("strong","Compatibility reports"));
      if (item.build) warning.append(make("span","Latest observed Steam build"),make("bdi",item.build));
      const counts = make("div");
      for (const [key,label] of [["broken","Broken"],["partial","Partially working"],["working","Working"]]) {
        if (item.totals[key]) counts.append(make("span",label),make("bdi",String(item.totals[key])));
      }
      warning.append(counts);
      entry.append(warning);
    }
    const bullets = changes?.[item.page];
    if (Array.isArray(bullets) && bullets.length) {
      const preview = make("ul","","feedChanges");
      for (const change of bullets) preview.append(make("li",change));
      entry.append(preview);
    }
    const actions = make("div","","feedActions");
    const log = make("a",mod ? "Logs" : "Changes");
    log.href = mod ? item.nexus + "?tab=logs" : url + "/changes";
    log.target = mod ? "_blank" : "_self";
    log.rel = "noopener noreferrer";
    for (const link of [name,log]) link.onclick = event => {
      if (item.unread) mark([item]);
      if (link.target === "_self" && !event.metaKey && !event.ctrlKey) dialog.close();
    };
    if (!collection) actions.append(log);
    if (item.unread) {
      const read = make("button","Mark as read");
      read.onclick = () => mark([item],read);
      actions.append(read);
    }
    entry.append(actions);
    return entry;
  }
  async function refresh() {
    if (marking) return;
    const request = ++revision;
    try {
      const result = await call("/feed");
      if (request !== revision || !Array.isArray(result.items)) return;
      entries = result.items;
      notify();
      draw();
    } catch {
      if (request === revision && dialog.open) message.textContent = "Couldn’t refresh updates.";
    }
  }
  async function open() {
    $("accountDialog").close();
    dialog.showModal();
    dialog.scrollTop = 0;
    if (!entries) message.textContent = "Loading…";
    draw();
    refresh();
    if (!changes) {
      try {
        const response = await fetch(new URL("feed-changes.json",import.meta.url));
        if (response.ok) changes = await response.json();
        draw();
      } catch { /* Direct changelog links remain available. */ }
    }
  }
  $("feedButton").hidden = false;
  $("myUpdates").onclick = $("feedButton").onclick = open;
  $("feedClose").onclick = () => dialog.close();
  filter.onchange = draw;
  all.onclick = () => mark(entries.filter(item => item.unread),all);
  document.addEventListener("visibilitychange", () => { if (!document.hidden) refresh(); });
  window.addEventListener("storage", e => { if (e.key === "uwf-feed-change") refresh(); });
  return {refresh,unread,fresh};
}
