// Separate browser-only history from signed-in data on shared devices.
function browserList(key) {
  try {
    const values = JSON.parse(localStorage.getItem(key));
    return Array.isArray(values) ? values : [];
  } catch { return []; }
}
function viewSettings(section) {
  if (profile?.account) return profile.account.views?.[section] || {};
  try { return JSON.parse(localStorage.getItem("uwf-view-"+section)) || {}; }
  catch { return {}; }
}

const pendingViews = new Map();
function rememberView(section, query, sort, layout = "grid", game = "") {
  const data = {query:query.slice(0,180),sort,layout,game};
  if (!profile?.account) {
    try { localStorage.setItem("uwf-view-"+section,JSON.stringify(data)); } catch {}
    return;
  }
  (profile.account.views ||= {})[section] = data;
  clearTimeout(pendingViews.get(section)?.timer);
  function write() {
    pendingViews.delete(section);
    profile.personal({action:"view",section,...data}).catch(profile.report);
  }
  pendingViews.set(section,{write,timer:setTimeout(write,450)});
}
function flushViews() {
  for (const entry of pendingViews.values()) entry.write();
}
window.addEventListener("pagehide",flushViews);
document.addEventListener("click",event=>{
  if (event.target.closest?.("a[href]")) flushViews();
},true);

function rememberProject(page) {
  if (profile?.account) {
    profile.personal({action:"recent",page}).catch(profile.report);
  } else {
    const recent = browserList("uwf-recent").filter(r=>r?.page && r.page!==page);
    recent.unshift({page,viewed:Date.now()});
    try { localStorage.setItem("uwf-recent",JSON.stringify(recent.slice(0,30))); } catch {}
  }
}

function collectionRefs() {
  return new Set(profile?.account ? profile.account.collections : browserList("uwf-collections"));
}
async function setCollectionRef(ref, active) {
  const refs = collectionRefs();
  if (active) refs.add(ref);
  else refs.delete(ref);
  if (profile?.account) {
    await profile.personal({action:"collection",ref,active});
    profile.account.collections = [...refs];
  } else localStorage.setItem("uwf-collections",JSON.stringify([...refs]));
}

function guestPages(pages) {
  const fixes = new Set(browserList("uwf-bookmarks")), mods = new Set(browserList("uwf-mod-bookmarks"));
  return pages.filter(p=>p.page.startsWith("mod:") ? mods.has(p.page) : fixes.has(p.name));
}

async function offerImport() {
  if (!profile?.account || location.hash === "#manage" || new URLSearchParams(location.search).has("shared")) return;
  const targets = ["uwf-bookmarks","uwf-mod-bookmarks","uwf-collections"];
  if (!targets.some(k=>browserList(k).length)) return;
  try {
    const pages = await (await fetch("follow-pages.json")).json();
    const ids = guestPages(pages).map(p=>p.page).filter(id=>!profile.account.saved.includes(id));
    const refs = browserList("uwf-collections").filter(ref=>!collectionRefs().has(ref));
    if (!ids.length && !refs.length) return;
    const box = document.createElement("div");
    box.id = "importBookmarks";
    box.className = "wrap";
    guideElement(box,"span","Bookmarks in this browser");
    guideElement(box,"bdi",ids.length+refs.length);
    const add = guideElement(box,"button","Import to my account","control");
    const skip = guideElement(box,"button","Not now");
    const state = JSON.stringify([profile.account.login,ids,refs]);
    const library = new URLSearchParams(location.search).has("library");
    if (!library && sessionStorage.getItem("uwf-skip-import")===state) return;
    skip.onclick = () => {
      box.remove();
      sessionStorage.setItem("uwf-skip-import",state);
    };
    add.onclick = async () => {
      add.disabled = skip.disabled = true;
      try {
        if (ids.length) await profile.personal({action:"import",pages:ids});
        for (const ref of refs) await setCollectionRef(ref,true);
        // Leave the shared browser's bookmarks intact, even on partial failure.
        sessionStorage.setItem("uwf-skip-import",state);
        location.reload();
      } catch (error) {
        add.disabled = skip.disabled = false;
        profile.report(error);
      }
    };
    $("accountError").after(box);
  } catch { /* Another visit can retry when the catalog is available. */ }
}
