async function myLibrary() {
  const root = $("myLibrary"), notice = $("shelfNotice"), items = $("shelfItems");
  const signed = !!profile?.account;
  root.hidden = true;
  document.title = "My Library | p1xel8ted";
  async function read(url) {
    const result = await fetch(url);
    if (!result.ok) throw new Error();
    return result.json();
  }
  const [pages,registry,history] = await Promise.all([
    read("follow-pages.json"),read("project-registry.json"),
    signed ? profile.personal() : {recent:browserList("uwf-recent"),likes:[],reactions:{}}
  ]);
  const recent = new Map(history.recent.filter(r=>r?.page).map(r=>[r.page,r.viewed]));
  const refs = collectionRefs();
  const bookmarks = new Set(signed ? profile.account.saved : guestPages(pages).map(p=>p.page));
  const rows = pages.map(p=>{
    const mod = p.page.startsWith("mod:");
    const steam = registry.projects[registry.pages[p.page]?.project]?.steam;
    const reactions = signed ? history.reactions[p.page] : browserList("uwf-reactions-"+p.page);
    return {name:p.name,game:p.game,steam,page:p.page,type:mod ? "mod" : "fix",
      url:mod ? pageURL({mod:p.page.slice(4)}) : "/#game/"+encodeURIComponent(p.page),
      reactions:reactions || [],updated:Date.parse(p.updated) || 0};
  });
  for (const [domain,entry] of Object.entries(starterPicks)) {
    const page = "starter:"+domain;
    if (!refs.has(page)) continue;
    const first = pages.find(p=>p.page==="mod:"+domain+"/"+entry.ids[0]);
    if (!first) continue;
    rows.push({page,steam:entry.steam,name:first.game,type:"collection",starter:true,
      reactions:[],url:pageURL({starter:domain}),updated:Date.parse(first.updated)});
  }
  let unavailable = false;
  if (history.likes.length || [...refs].some(key=>key.startsWith("community:"))) {
    try {
      const data = await read($("accountButton").dataset.api+"/collections");
      for (const item of data.published) {
        const page = "community:"+item.id;
        if (!refs.has(page) && !history.likes.includes(item.id)) continue;
        const steam = registry.projects[registry.pages[item.pages[0]]?.project]?.steam;
        rows.push({page,name:item.title,game:item.game,steam,type:"collection",updated:item.published,
          reactions:history.likes.includes(item.id) ? ["heart"] : [],url:pageURL({collection:item.id})});
      }
    } catch { unavailable = true; }
  }
  for (const ref of refs) bookmarks.add(ref);
  const prefs = viewSettings("library");
  const search = $("shelfQuery"), type = $("shelfType"), sort = $("shelfOrder");
  search.value = prefs.query || "";
  type.value = prefs.game || "";
  sort.value = prefs.sort || "recent";
  let layout = prefs.layout || "grid", tab = "saved";
  const tabs = root.querySelectorAll("[data-shelf]");
  const labels = {mod:"Game Mods",fix:"Ultrawide fixes",collection:"Community collections"};
  const time = r => tab==="recent" ? recent.get(r.page) : r.updated;
  const dates = new Intl.DateTimeFormat(window.siteLocale,{dateStyle:"medium"});
  function render() {
    const term = normalize(search.value);
    for (const button of tabs) pressed(button,button.dataset.shelf===tab);
    pressed($("shelfGrid"),layout==="grid");
    pressed($("shelfList"),layout==="list");
    items.classList.toggle("compact",layout==="list");
    type.querySelector('[value="collection"]').disabled = tab==="recent";
    if (tab==="recent" && type.value==="collection") type.value="";
    $("clearRecent").hidden = tab!=="recent" || !recent.size;
    const matches = rows.filter(row=>
      (tab==="saved" ? bookmarks.has(row.page) : tab==="recent" ? recent.has(row.page) : row.reactions.length) &&
      (!type.value || type.value===row.type) && normalize(row.name+" "+(row.game || "")).includes(term));
    matches.sort((a,b)=> (sort.value==="recent" && time(b)-time(a)) || a.name.localeCompare(b.name));
    notice.textContent = unavailable ? "Couldn’t load collections. Try again." :
      !matches.length ? (term || type.value ? "No matching projects." : "Nothing here yet.") :
      tab==="reactions" && signed ? "GitHub reactions refresh when you open a fix." : "";
    items.replaceChildren();
    for (const row of matches) {
      const article = guideElement(items,"article");
      const link = guideElement(article,"a");
      link.href = row.url;
      const img = guideElement(link,"img");
      img.alt = "";
      img.loading = "lazy";
      img.onerror = () => { img.onerror = null; img.src = fallback; };
      img.src = row.steam ? gameArt(row.steam) : fallback;
      const body = guideElement(link,"div");
      guideElement(body,"small",row.starter ? "Starter collection" : labels[row.type]);
      memberText(body,"h2",row.name);
      if (row.game && row.game!==row.name) memberText(body,"span",row.game);
      if (tab==="recent") memberText(body,"time",dates.format(time(row)));
      if (tab==="reactions") memberText(body,"bdi",row.reactions.map(key=>emoji[key]?.[0]).join(" "));
      if (tab==="saved") {
        const remove = guideElement(article,"button","×");
        remove.setAttribute("aria-label","Remove from saved");
        const heading = body.querySelector("h2");
        heading.id = "shelf-"+items.childElementCount;
        remove.setAttribute("aria-describedby",heading.id);
        remove.onclick = async () => {
          remove.disabled = true;
          try {
            if (row.type==="collection") await setCollectionRef(row.page,false);
            else if (signed) await profile.save(row.page,false);
            else {
              const key = row.type==="fix" ? "uwf-bookmarks" : "uwf-mod-bookmarks";
              localStorage.setItem(key,JSON.stringify(browserList(key).filter(v=>v!==(row.type==="fix"?row.name:row.page))));
            }
            for (const mod of saved) if (mod.page===row.page) saved.delete(mod);
            refreshBookmarks();
            bookmarks.delete(row.page);
            render();
            (items.querySelector("button") || search).focus();
          } catch { remove.disabled=false; notice.textContent="Couldn’t save changes."; }
        };
      }
    }
  }
  function change() {
    render();
    rememberView("library",search.value,sort.value,layout,type.value);
  }
  search.oninput = type.onchange = sort.onchange = change;
  $("shelfGrid").onclick = () => { layout="grid"; change(); };
  $("shelfList").onclick = () => { layout="list"; change(); };
  for (const button of tabs) button.onclick = () => { tab=button.dataset.shelf; render(); };
  $("clearRecent").onclick = async () => {
    try {
      if (signed) await profile.personal({action:"clear"});
      else localStorage.removeItem("uwf-recent");
      recent.clear();
      render();
      root.querySelector('[data-shelf="recent"]').focus();
    } catch { notice.textContent="Couldn’t save changes."; }
  };
  root.hidden = false;
  render();
}
