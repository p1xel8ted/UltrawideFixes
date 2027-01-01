// Public metadata comes only from approved snapshots. Member text is plain text.
const collectionStates = {
  draft:"Draft", submitted:"Awaiting review", changes:"Changes requested",
  rejected:"Rejected", published:"Published", unpublished:"Unpublished"
};

function memberText(parent,tag,text) {
  const node = guideElement(parent,tag,text);
  node.translate = false;
  return node;
}

function collectionWarning(parent,item,listings) {
  if (!item.issues.length) return;
  const warning = guideElement(parent,"p","","guideWarning");
  guideElement(warning,"span","Mods or dependencies changed. Check versions before installing.");
  memberText(warning,"small",item.issues.map(id=>listings.find(m=>m.page===id)?.name || id).join(", "));
}

function shareControls(line,row) {
  const controls = guideElement(line,"div","","shareControls");
  const share = guideElement(controls,"button",row.shared ? "Replace private link" : "Create private link","control");
  const revoke = guideElement(controls,"button","Revoke link","control");
  revoke.hidden = !row.shared;
  const area = guideElement(line,"div","","sharedAddress");
  guideElement(area,"small","Anyone with the link can view this snapshot and your GitHub username.");
  const input = guideElement(area,"input","","control");
  input.readOnly = true;
  input.setAttribute("aria-label","Private link");
  const copy = guideElement(area,"button","Copy link","control");
  const status = guideElement(area,"span");
  status.setAttribute("role","status");
  input.hidden = copy.hidden = true;
  copy.onclick = async () => {
    try {
      await navigator.clipboard.writeText(input.value);
      status.textContent = "Copied!";
    } catch { input.select(); }
  };
  async function update(action) {
    share.disabled = revoke.disabled = true;
    try {
      const data = await profile.collections({id:row.id,revision:row.revision,action});
      const active = !!data.token;
      input.value = active ? pageURL({shared:1}).href + "#" + data.token : "";
      input.hidden = copy.hidden = revoke.hidden = !active;
      share.textContent = active ? "Replace private link" : "Create private link";
      status.textContent = active ? "Copy this link now. Replacing it disables the old link." : "Link revoked";
      if (active) input.select();
    } catch (error) { status.textContent = error.message; }
    finally { share.disabled = revoke.disabled = false; }
  }
  share.onclick = () => update("share");
  revoke.onclick = () => update("revoke");
}

async function openCommunity(listings) {
  const signed = !!profile?.account;
  const root = $("community"), status = $("communityStatus");
  root.hidden = false;
  if (params.has("shared")) {
    try {
      const response = await fetch($("accountButton").dataset.api+"/shared",{
        method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify({token:location.hash.slice(1)}),
        cache:"no-store",referrerPolicy:"no-referrer"
      });
      if (!response.ok) throw new Error();
      const item = await response.json();
      const picks = item.pages.map(id=>listings.find(m=>m.page===id && !m.ultrawidePage)).filter(Boolean);
      if (!picks.length) throw new Error();
      showStarter(picks[0].domain,picks,listings,item);
      root.hidden = true;
      collectionWarning($("collectionInfo"),item,listings);
      if (picks.length!==item.pages.length) $("saveStarter").hidden = true;
    } catch {
      $("createCollection").hidden = true;
      status.textContent = "Collection unavailable.";
    }
    return;
  }
  document.title = "Community collections | p1xel8ted";
  const create = $("createCollection");
  create.onclick = () => {
    if (!signed) return $("accountButton").click();
    location.assign(pageURL({create:1}));
  };
  if (!signed) create.textContent = "Sign in with GitHub";
  if (params.has("create") && signed) return editCollection(listings);
  let data;
  try {
    if (signed) data = await profile.collections();
    else {
      const response = await fetch($("accountButton").dataset.api + "/collections",{cache:"no-store"});
      if (!response.ok) throw new Error();
      data = await response.json();
    }
  } catch {
    status.textContent = "Couldn’t load collections. Try again.";
    return;
  }
  if (params.has("edit") || params.has("create")) {
    if (!signed) status.textContent = "Sign in to create a collection.";
    else {
      const row = data.mine.find(r=>r.id===params.get("edit"));
      if (row) return editCollection(listings,row);
      status.textContent = "Collection unavailable.";
    }
  }
  if (params.has("collection")) {
    const item = data.published.find(c=>c.id===params.get("collection"));
    const picks = item?.pages.map(id=>listings.find(m=>m.page===id && !m.ultrawidePage)).filter(Boolean);
    if (picks?.length) {
      root.hidden = true;
      showStarter(picks[0].domain,picks,listings,item);
      collectionWarning($("collectionInfo"),item,listings);
      if (picks.length !== item.pages.length) $("saveStarter").hidden = true;
      return;
    }
    status.textContent = "Collection unavailable.";
  }
  if (data.mine.length) {
    const mine = $("myCollections");
    guideElement(mine,"h2","My collections");
    for (const row of data.mine) {
      const line = guideElement(mine,"div","","ccMine");
      const link = memberText(line,"a",row.draft.title);
      link.href = pageURL({edit:row.id});
      guideElement(line,"span",collectionStates[row.state]);
      if (row.feedback) memberText(line,"p",row.feedback);
      collectionWarning(line,row.draft,listings);
      shareControls(line,row);
    }
  }
  const directory = $("publicCollections");
  guideElement(directory,"h2","Published");
  if (!data.published.length) guideElement(directory,"p","No community collections have been published yet.");
  for (const item of data.published) {
    const link = guideElement(directory,"a","","ccEntry");
    link.href = pageURL({collection:item.id});
    const mod = listings.find(m=>item.pages.includes(m.page));
    if (mod) {
      const image = guideElement(link,"img");
      image.alt = "";
      image.loading = "lazy";
      image.onerror = () => artwork(image,mod);
      image.src = gameArt(mod.steam);
    }
    const body = guideElement(link,"div");
    if (item.featured) guideElement(body,"strong","Featured");
    memberText(body,"small",item.game+" · @"+item.login+" · ♥ "+item.likes);
    memberText(body,"h3",item.title);
    memberText(body,"p",item.description);
    collectionWarning(body,item,listings);
  }
}

function editCollection(listings,row) {
  const form = $("collectionEditor"), select = $("ccGame"), error = $("ccError");
  const draft = row?.draft;
  $("community").querySelector("h1").textContent = draft ? "Edit collection" : "Create collection";
  $("createCollection").hidden = true;
  form.hidden = false;
  $("ccTitle").value = draft?.title || "";
  $("ccDescription").value = draft?.description || "";
  $("ccConfig").value = draft?.configuration || "";
  if (row?.feedback) memberText($("communityStatus"),"span",row.feedback);
  const mods = listings.filter(m=>!m.ultrawidePage && guideInfo[m.page]?.status==="listed" && m.domain!=="site");
  const games = new Map(mods.map(m=>[m.domain,m.game]));
  for (const [domain,name] of [...games].sort((a,b)=>a[1].localeCompare(b[1]))) {
    if (mods.filter(m=>m.domain===domain).length >= 2) select.add(new Option(name,domain));
  }
  const fromSaved = params.get("from")==="saved";
  const domain = draft?.pages[0].slice(4).split("/")[0] || requestedGame ||
    (fromSaved && mods.find(m=>saved.has(m))?.domain);
  if ([...select.options].some(o=>o.value===domain)) select.value = domain;
  if (draft) select.disabled = true;
  const chosen = new Set(draft?.pages || (fromSaved ? [...saved].map(m=>m.page) : []));
  const plan = $("savedRequirements");
  $("ccConsent").before(plan);
  const picks = () => mods.filter(m=>m.domain===select.value && chosen.has(m.page));
  function preview() {
    const items = picks();
    $("ccTotal").textContent = items.length + " / 24";
    showSavedRequirements(items,listings,{collection:row?.id || "preview"});
    for (const link of plan.querySelectorAll("a")) {
      link.target = "_blank";
      link.rel = "noopener noreferrer";
      if (link.origin === location.origin) {
        const url = new URL(link.href);
        url.searchParams.delete("collection");
        link.href = url.href;
      }
    }
  }
  function draw() {
    $("ccOptions").replaceChildren();
    for (const mod of mods.filter(m=>m.domain===select.value).sort(compare.name)) {
      const option = guideElement($("ccOptions"),"button");
      option.type = "button";
      memberText(option,"span",mod.name);
      if (saved.has(mod)) guideElement(option,"small","Saved");
      pressed(option,chosen.has(mod.page));
      option.onclick = () => {
        if (chosen.has(mod.page)) chosen.delete(mod.page);
        else chosen.add(mod.page);
        pressed(option,chosen.has(mod.page));
        preview();
      };
    }
    preview();
  }
  select.onchange = draw;
  draw();
  if (draft && picks().length !== draft.pages.length)
    error.textContent = "Mods or dependencies changed. Check versions before installing.";
  form.onsubmit = async event => {
    event.preventDefault();
    const action = event.submitter?.value || "save";
    const pages = picks().map(m=>m.page);
    if (!pages.length || pages.length > 24 || (action==="submit" && pages.length<2)) {
      error.textContent = "Choose 2–24 mods from one game. Requirements are added automatically.";
      return;
    }
    if (!$("ccTitle").value.trim() || (action==="submit" && !$("ccDescription").value.trim())) {
      error.textContent = "Add a title and description before submitting.";
      return;
    }
    form.querySelector("fieldset").disabled = true;
    try {
      await profile.collections({action,pages,id:row?.id,revision:row?.revision,title:$("ccTitle").value,
        description:$("ccDescription").value,configuration:$("ccConfig").value});
      location.assign(pageURL({community:1}));
    } catch (e) {
      form.querySelector("fieldset").disabled = false;
      error.textContent = e.message;
    }
  };
}

function communityHeader(item) {
  document.title = item.title+" · "+item.game+" | p1xel8ted";
  $("stats").translate = false;
  $("heading").textContent = item.title;
  $("heading").translate = false;
  $("allGames").textContent = "Community collections";
  $("allGames").href = pageURL({community:1});
  const info = $("collectionInfo");
  info.hidden = false;
  const bar = guideElement(info,"div","","ccButtons");
  const author = memberText(bar,"a","@"+item.login);
  author.href = "https://github.com/"+encodeURIComponent(item.login);
  if (!item.id) {
    guideElement(bar,"span","Private link");
  }
  const message = guideElement(info,"span");
  message.setAttribute("role","status");
  for (const [action,property] of item.id ? [["follow","following"],["like","liked"]] : []) {
    const button = guideElement(bar,"button","","control");
    function refresh() {
      pressed(button,!!item[property]);
      button.textContent = action==="like" ? "♥ "+item.likes : item.following ? "Following" : "Follow updates";
      if (action==="like") button.setAttribute("aria-label","Like collection");
    }
    refresh();
    button.onclick = async () => {
      if (!profile?.account) return $("accountButton").click();
      button.disabled = true;
      try {
        await profile.collections({action,id:item.id,active:!item[property]});
        item[property] = !item[property];
        if (action==="like") item.likes += item.liked ? 1 : -1;
        refresh();
        message.textContent = "";
      } catch (error) { message.textContent = error.message; }
      finally { button.disabled = false; }
    };
  }
  if (item.configuration) {
    guideElement(info,"h3","Recommended settings");
    memberText(info,"p",item.configuration);
  }
}
