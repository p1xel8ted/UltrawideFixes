// Shared by the two catalogues and the game hubs. Only signed-in preferences sync.
(() => {
  const bar = document.querySelector("header .bar");
  if (!bar || document.getElementById("preferences")) return;
  const root = document.documentElement;
  const base = new URL(".", document.currentScript.src);
  const languages = {en:"English", de:"Deutsch", es:"Español", fr:"Français", pt:"Português (Brasil)",
    ru:"Русский", zh:"简体中文", ja:"日本語", ko:"한국어", pl:"Polski"};
  const locale = code => ({zh:"zh-Hans", pt:"pt-BR"})[code] || code;
  const supported = code => Object.hasOwn(languages, code);
  const preferred = (navigator.languages || [navigator.language]).map(tag => tag.split("-")[0]).find(supported) || "en";
  const guestKey = "uwf-display";
  const api = "__ACCOUNT_API__";
  // Use the browser's non-secret sign-in marker, never a session token, as the cache key.
  function cacheKey() {
    try {
      const marker = localStorage.getItem("uwf-site-login");
      if (marker) return guestKey + ":" + marker;
    } catch {}
    return guestKey;
  }
  let key = cacheKey(), login, edited = false, writing = Promise.resolve();
  const defaults = {language:"auto", size:100, contrast:false, motion:false, underline:false};
  function read(storageKey = key) {
    try {
      const options = JSON.parse(localStorage.getItem(storageKey));
      if (options && [100,115,130,150].includes(options.size) &&
          (options.language === "auto" || supported(options.language))) return options;
    } catch {}
    return {...defaults};
  }
  let settings = cached(key) ? read() : read(guestKey);
  let current = "en", ui = {}, content = {}, original = false, revision = 0;
  const selected = () => settings.language === "auto" ? preferred : settings.language;
  window.siteLocale = locale(selected());
  const get = id => document.getElementById(id);
  const label = s => Object.hasOwn(ui, s) ? ui[s] : s;
  const skip = document.createElement("button");
  skip.id = "skipContent";
  skip.textContent = "Skip to content";
  skip.onclick = () => {
    const main = [...document.querySelectorAll("main, #browse, #requestPanel")].find(el => el.getClientRects().length);
    if (main) {
      main.tabIndex = -1;
      main.focus({preventScroll:true});
      main.scrollIntoView();
    }
  };
  document.body.prepend(skip);
  const open = document.createElement("button");
  open.id = "displayOptions";
  open.setAttribute("aria-haspopup", "dialog");
  open.setAttribute("aria-label", "Language and accessibility");
  open.title = "Language and accessibility";
  open.innerHTML = '<svg width="19" height="19" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" aria-hidden="true"><circle cx="12" cy="12" r="10"/><ellipse cx="12" cy="12" rx="4" ry="10"/><path d="M2 12h20"/></svg><span></span>';
  bar.insertBefore(open, get("accountButton"));
  const dialog = document.createElement("dialog");
  dialog.id = "preferences";
  dialog.setAttribute("aria-labelledby", "preferencesTitle");
  dialog.innerHTML = '<div class="detailhead"><h2 id="preferencesTitle">Language and accessibility</h2><button type="button" aria-label="Close" id="prefsClose">×</button></div>' +
    '<label for="siteLanguage">Language</label><select id="siteLanguage"><option value="auto">Browser default</option></select>' +
    '<fieldset><legend>Text size</legend><div class="scale">' +
    [100,115,130,150].map(n => '<label><input type="radio" name="textScale" value="'+n+'"><span>'+n+'%</span></label>').join("") +
    '</div></fieldset>' +
    [["contrast","High contrast"],["motion","Reduce motion"],["underline","Underline links"]].map(([id,text]) =>
      '<label class="prefRow">'+text+'<input type="checkbox" id="pref-'+id+'"></label>').join("") +
    '<label class="prefRow" id="countChoice"><span>Share search counts from this browser. Include only the language and whether results were found.</span><input type="checkbox" id="countConsent"></label>' +
    '<div class="prefActions"><button id="prefsReset">Reset</button><button id="prefsSave">Save changes</button></div>';
  document.body.append(dialog);
  const consent = "uwf-anonymous-counts";
  const blocked = !api || navigator.globalPrivacyControl || navigator.doNotTrack === "1";
  get("countChoice").hidden = !!blocked;
  let pendingCount;
  window.countCatalogueSearch = (field,hasResults) => {
    clearTimeout(pendingCount);
    if (blocked || !field.value.trim() || cached(consent) !== true) return;
    pendingCount = setTimeout(() => {
      if (!field.getClientRects().length || !field.value.trim() || cached(consent) !== true) return;
      fetch(api+"/search-count",{method:"POST",credentials:"omit",referrerPolicy:"no-referrer",
        redirect:"error",headers:{"Content-Type":"application/json"},
        body:JSON.stringify({language:selected(),empty:!hasResults()})}).catch(()=>{});
    },1500);
  };
  for (const [code, name] of Object.entries(languages)) {
    const option = new Option(name, code);
    option.lang = locale(code);
    option.translate = false;
    get("siteLanguage").add(option);
  }
  function show(values) {
    root.style.fontSize = values.size === 100 ? "" : values.size + "%";
    root.classList.toggle("largeType", values.size > 100);
    for (const id of ["motion","contrast","underline"]) root.classList.toggle("pref-"+id, !!values[id]);
  }
  function fill(values) {
    get("countConsent").checked = values !== defaults && cached(consent) === true;
    get("siteLanguage").value = values.language;
    dialog.querySelector('input[value="'+values.size+'"]').checked = true;
    for (const id of ["motion","contrast","underline"]) get("pref-"+id).checked = values[id];
    show(values);
  }
  function values() {
    return {language:get("siteLanguage").value, size:Number(dialog.querySelector("input[type=radio]:checked").value),
      motion:get("pref-motion").checked, contrast:get("pref-contrast").checked, underline:get("pref-underline").checked};
  }
  open.onclick = () => { fill(settings); dialog.showModal(); get("siteLanguage").focus(); };
  dialog.onchange = () => show(values());
  dialog.onclose = () => { show(settings); open.focus(); };
  get("prefsClose").onclick = () => dialog.close();
  get("prefsReset").onclick = () => fill(defaults);
  get("prefsSave").onclick = () => {
    store(consent,!blocked && get("countConsent").checked);
    settings = values();
    edited = !login;
    store(key, settings);
    if (login) save(settings, false);
    dialog.close();
    applyLanguage();
  };
  window.addEventListener("storage", event => {
    if (event.key === key && event.newValue) { settings = read(); show(settings); applyLanguage(); }
    if (event.key === "uwf-site-login" && event.oldValue) clearCache(event.oldValue);
    if (!get("accountButton") && ["uwf-site-login","uwf-owner-logout"].includes(event.key)) location.reload();
  });

  function store(name, data) {
    try {
      if (data) localStorage.setItem(name, JSON.stringify(data));
      else localStorage.removeItem(name);
    } catch {}
  }
  function cached(name) {
    try { return JSON.parse(localStorage.getItem(name)); } catch { return null; }
  }
  function clearCache(marker) {
    const oldKey = marker ? guestKey + ":" + marker : key;
    if (oldKey === guestKey) return;
    store(oldKey, null);
    store(oldKey + ":pending", null);
    if (key === oldKey) {
      key = guestKey;
      login = null;
      adopt(read());
    }
  }
  window.addEventListener("site-logout", event => clearCache(event.detail));
  async function request(data, endpoint = "/account/preferences") {
    const token = sessionStorage.getItem("uwf-session");
    if (!api || (!token && !localStorage.getItem("uwf-site-login"))) return;
    const result = await fetch(api + (data ? endpoint : "/account"), {
      method:data ? "POST" : "GET", credentials:"include", redirect:"error",
      headers:{Authorization:token ? "Bearer " + token : "Session",
        ...(data && {"Content-Type":"application/json"})},
      body:data && JSON.stringify(data), keepalive:!!data, signal:AbortSignal.timeout(15000)
    });
    if (!result.ok) throw new Error("Account preferences unavailable");
    return result.json();
  }
  function adopt(display) {
    store(key, display);
    if (JSON.stringify(settings) === JSON.stringify(display)) return;
    settings = display;
    if (!dialog.open) show(settings);
    applyLanguage();
  }
  function save(display, initial) {
    const pending = key + ":pending";
    const data = {login, display, initial};
    store(pending, data);
    // Serialize quick changes and keep failed writes for the next authenticated visit.
    writing = writing.then(async () => {
      const result = await request(data);
      if (!result || data.login !== login || JSON.stringify(cached(pending)) !== JSON.stringify(data)) return;
      store(pending, null);
      if (initial) adopt(result.display);
    }).catch(() => {});
  }
  function restore(account) {
    if (!account?.login) return;
    login = account.login;
    key = cacheKey();
    if (key === guestKey) key += ":tab:" + login;
    const pending = cached(key + ":pending");
    if (edited) {
      edited = false;
      store(key, settings);
      save(settings, false);
    } else if (pending?.login === login && !pending.initial) {
      adopt(read(key));
      save(settings, false);
    } else if (account.display) {
      store(key + ":pending", null);
      adopt(account.display);
    } else if (cached(guestKey)) {
      adopt(read(guestKey));
      save(settings, true);
    }
  }
  const hub = location.pathname.match(/^\/games\/([A-Za-z0-9_-]+)\/$/)?.[1];
  const mast = document.querySelector(".mast .wrap");
  const news = get("newsStream");
  let signedIn, followButton;
  function showFollows(account) {
    signedIn = account;
    if (followButton) {
      const active = Object.hasOwn(account.games || {},hub);
      followButton.textContent = active ? "Following game" : "Follow game";
      followButton.setAttribute("aria-pressed",String(active));
    }
    if (news) {
      for (const row of news.querySelectorAll("article")) {
        row.toggleAttribute("data-followed",Object.hasOwn(account.games || {},row.dataset.hub) ||
          Object.hasOwn(account.following || {},row.dataset.page));
      }
      get("newsFollowing").hidden = false;
      get("newsLogin").hidden = true;
      get("newsKind").dispatchEvent(new Event("change"));
    }
  }
  if (mast || news) {
    const client = "__HUB_CLIENT__";
    const loginHere = async () => (await import(new URL("github-login.js",base))).signIn(client,location.pathname);
    const status = document.createElement("div");
    status.setAttribute("role","status");
    (mast || news).before(status);
    status.textContent = sessionStorage.getItem("uwf-login-message") || "";
    sessionStorage.removeItem("uwf-login-message");
    if (news && client) {
      get("newsLogin").hidden = false;
      get("newsLogin").onclick = loginHere;
    }
    if (mast) {
      const link = document.createElement("a");
      link.className = "newsLink";
      link.href = "/UltrawideFixes/whats-new/";
      link.textContent = "What’s new";
      mast.append(link,status);
      const starter = "__STARTER_HUBS__"[hub];
      if (starter) {
        const collection = document.createElement("a");
        collection.className = "newsLink";
        collection.href = "/mods/?starter=" + encodeURIComponent(starter);
        collection.textContent = "Starter collection";
        link.before(collection);
      }
    }
    if (mast && hub && hub !== "tools" && api && client) {
      followButton = document.createElement("button");
      followButton.id = "hubFollow";
      followButton.textContent = "Follow game";
      status.before(followButton);
      followButton.onclick = async () => {
        if (!signedIn) return loginHere();
        const active = !Object.hasOwn(signedIn.games || {},hub);
        followButton.disabled = true;
        try {
          if (!await request({hub,active},"/account/game")) throw new Error();
          const games = signedIn.games ||= {};
          if (active) games[hub] = document.querySelector("h1").textContent;
          else delete games[hub];
          showFollows(signedIn);
          status.textContent = "";
          localStorage.setItem("uwf-feed-change",crypto.randomUUID());
        } catch { status.textContent = "Couldn’t save changes."; }
        finally { followButton.disabled = false; }
      };
    }
  }
  document.addEventListener("site-account", event => restore(event.detail));
  async function refresh() {
    const before = revision;
    try {
      const result = await request();
      if (result?.account && (mast || news) && !followButton?.disabled) showFollows(result.account);
      if (result && (before === revision || !login)) restore(result.account);
    } catch { /* The current device remains usable offline. */ }
  }
  window.addEventListener("online", refresh);
  document.addEventListener("visibilitychange", () => {
    if (!document.hidden && login && !dialog.open) refresh();
  });

  const notice = document.createElement("div");
  notice.id = "translationInfo";
  notice.translate = false;
  notice.innerHTML = '<span></span><button></button>';
  const notes = get("notes");
  notes?.before(notice);
  notice.lastChild.onclick = () => { original = !original; render(); };
  const saved = new WeakMap();
  const attributes = ["aria-label", "title", "placeholder", "alt"];
  const excluded = 'script,style,svg,code,pre,kbd,samp,textarea,bdi,[translate=no],.brand,.name,.caption,#title,#featured,#accountTitle,#accountButton:not(:has(#profileImage[hidden])) span,#game option:not([value=""]),.parent,.tile strong';
  function dynamic(s) {
    if (Object.hasOwn(ui, s)) return ui[s];
    if (s.includes(" · ")) return s.split(" · ").map(dynamic).join(" · ");
    const count = s.match(/^([≈\d.,\s]+) (downloads|games?|(?:game )?mods?|tools?|projects?|ultrawide fixes|ultrawide fix|mods and tools|total Nexus downloads)$/i);
    if (count) {
      const noun = count[2].replace("total Nexus downloads","Nexus downloads").replace(/^game /,"");
      const word = noun[0].toUpperCase() + noun.slice(1);
      if (["ru","pl"].includes(current)) return label(word) + " " + count[1];
      return count[1] + " " + label(word);
    }
    const endorsements = s.match(/^([\d.,\s]+) endorsements? on Nexus Mods$/);
    if (endorsements) return label("Nexus Mods endorsements") + " " + endorsements[1];
    if (s.startsWith("Required by ")) return label("Required by") + " " + dynamic(s.slice(12));
    if (s.startsWith("Vote for the games you’d like to play in ultrawide. "))
      return s.split(/(?<=\.) /).map(label).join(" ");
    if (/^\d+ of \d+$/.test(s)) return s.replace(" of "," / ");
    for (const part of ["Last updated","Updated","Save","Vote for","Remove vote for","Vote on GitHub","View on GitHub","Account for","Version"]) {
      if (s.startsWith(part+" ")) return label(part)+" "+s.slice(part.length+1);
    }
    return s.replace(/ downloads, updated /, " "+label("Downloads")+", "+label("Updated")+" ");
  }

  function replace(node, attr = "") {
    const parent = attr ? node : node.parentElement;
    if (!parent || parent.closest(excluded)) return;
    const value = attr ? node.getAttribute(attr) : node.data;
    if (!value?.trim()) return;
    const record = saved.get(node) || {};
    const source = record[attr]?.output === value ? record[attr].source : value;
    const s = source.trim().replace(/\s+/g, " ");
    const description = parent.closest("#notes,#sections,#summary,#cards article p,#newsStream article p,[data-search] p,#requirements small,.feedChanges");
    const english = original && description && parent.closest("#detail");
    let result = s;
    if (current !== "en" && !english) {
      result = description && Object.hasOwn(content, s) && !Object.hasOwn(ui,s) ? content[s] : dynamic(s);
    }
    const output = s === result ? source : source.replace(source.trim(), () => result);
    if (value === output) return;
    record[attr] = {source, output};
    saved.set(node, record);
    if (attr) node.setAttribute(attr, output);
    else node.data = output;
  }
  function localize(node) {
    if (node.nodeType === 3) return replace(node);
    if (node.nodeType !== 1) return;
    const walk = document.createTreeWalker(node, NodeFilter.SHOW_ELEMENT | NodeFilter.SHOW_TEXT);
    do {
      const el = walk.currentNode;
      if (el.nodeType === 3) replace(el);
      else for (const attr of attributes) if (el.hasAttribute(attr)) replace(el, attr);
    } while (walk.nextNode());
  }
  const observer = new MutationObserver(records => {
    for (const record of records) {
      if (record.type === "childList") {
        for (const node of record.addedNodes) localize(node);
        if (record.target === notes) notice.hidden = !notes.textContent.trim();
      } else replace(record.target, record.attributeName || "");
    }
  });
  function render() {
    observer.disconnect();
    root.lang = locale(current);
    root.style.setProperty("--updated-label",JSON.stringify(label("Updated")+" "));
    open.querySelector("span").textContent = current.toUpperCase();
    notice.hidden = !notes?.textContent.trim() || current === "en";
    notice.firstChild.textContent = original ? "English" : label("Machine translation");
    notice.lastChild.textContent = label(original ? "Show translation" : "Show original");
    if (notes) notes.lang = original ? "en" : root.lang;
    const date = new Intl.DateTimeFormat(current === "en" ? "en-GB" : locale(current), { dateStyle:"medium" });
    for (const el of document.querySelectorAll("time[datetime]")) {
      const value = new Date(el.dateTime);
      if (!Number.isNaN(value.getTime())) el.textContent = news ?
        new Intl.DateTimeFormat(window.siteLocale,{dateStyle:"medium",timeZone:"UTC"}).format(value) : date.format(value);
    }
    localize(document.body);
    if (current !== "en") observer.observe(document.body, {subtree:true, childList:true, characterData:true, attributeFilter:attributes});
    document.dispatchEvent(new Event("site-language"));
  }
  async function applyLanguage() {
    const code = selected();
    window.siteLocale = locale(code);
    const version = ++revision;
    let pack;
    if (code !== "en") {
      try {
        const request = await fetch(new URL("locales/" + code + ".json", base));
        if (!request.ok) throw new Error("Language pack unavailable");
        pack = await request.json();
      } catch { /* Keep English available if a pack is offline. */ }
    }
    if (version !== revision) return;
    ui = pack?.ui || {};
    content = pack?.content || {};
    current = pack ? code : "en";
    original = false;
    render();
  }
  for (const opt of document.querySelectorAll("option:not([value])")) opt.value = opt.text;
  for (const input of document.querySelectorAll('#issues input[type="checkbox"]')) input.dataset.issue = input.labels[0].textContent.trim();
  show(settings);
  open.lastChild.textContent = selected().toUpperCase();
  applyLanguage();
  if (!get("accountButton")) refresh();
})();
