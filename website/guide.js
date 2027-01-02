// Shared by both classic scripts. Read installation text from the same allowlisted
// release notes the player sees, so copied steps follow the selected language.
let activeGuide;

function guideElement(parent, tag, text = "", className = "") {
  const el = document.createElement(tag);
  el.textContent = text;
  if (className) el.className = className;
  parent.append(el);
  return el;
}

function guideLink(parent, name, url) {
  const link = guideElement(parent,"a",name);
  link.href = url;
  link.target = "_blank";
  link.rel = "noopener noreferrer";
  return link;
}

function guideWarnings(page, group) {
  const ids = new Set([page,...(group?.items.keys() || []),...(group?.final.map(m => m.page) || [])]);
  const alerts = [];
  if (ids.has("mod:sunhaven/30"))
    alerts.push(["Sun Haven · Vortex","Skip the outdated loader bundled by Vortex. Use the Sun Haven pack instead.","/mods/?mod=sunhaven%2F30"]);
  if (ids.has("VampireSurvivors") || ids.has("mod:vampiresurvivors/79"))
    alerts.push(["Vampire Survivors","The ASI fix replaces the BepInEx fix. For other mods use BepInEx 6.0.0-be.794 or later."]);
  if (ids.has("mod:pharaohanewera/1"))
    alerts.push(["Pharaoh: A New Era","The game now supports ultrawide without this fix."]);
  for (const req of group?.items.values() || []) {
    if (["deprecated","retired"].includes(guideInfo[req.page]?.status))
      alerts.push([req.name,"This dependency is retired. Check the project page before installing."]);
  }
  return alerts;
}

function showGuideWarnings(container, alerts) {
  for (const [name,text,url] of alerts) {
    const line = guideElement(container,"p","","guideWarning");
    if (url) guideLink(line,name,url);
    else guideElement(line,"bdi",name);
    guideElement(line,"span",text);
  }
}

// Match explicit package labels only. An unlabelled build is never proof of support.
function guidePackages(files, store, os, loader) {
  const label = pattern => new RegExp("(?:^|[^a-z0-9])(?:" + pattern + ")(?![a-z0-9])","i");
  const tags = {steam:label("steam|steamepic|epicsteam"), xbox:label("game[ ._-]?pass|xbox"),
    gog:label("gog"), epic:label("epic|steamepic|epicsteam")};
  const systems = {windows:label("win(?:dows|32|64|steamdeck)?(?:proton)?"),
    deck:label("win(?:dows)?(?:proton|steamdeck)?|proton|steam[ ._-]?deck"),
    mac:label("mac(?:os)?"), linux:label("linux|unix")};
  const choices = files.filter(({name}) => {
    if (store && Object.values(tags).some(r => r.test(name)) && !tags[store].test(name)) return false;
    if (os && Object.values(systems).some(r => r.test(name)) && !systems[os].test(name)) return false;
    if (loader && /melonloader|bepinex/i.test(name) && !name.toLowerCase().includes(loader.split(" ")[0].toLowerCase())) return false;
    return true;
  });
  const explicit = choices.filter(({name}) => (!store || tags[store].test(name)) && (!os || systems[os].test(name)));
  return explicit.length ? explicit : choices;
}

function guideDifficulty({info,files,group,alerts}) {
  if (info.status === "deprecated" || info.status === "retired") return "Retired";
  if (group?.cycle || /patcher|3DMigoto| \/ /.test(info.loader) || group?.items.size >= 3) return "Advanced";
  if (alerts.length || group?.items.size || group?.warnings.size || files.length > 1 ||
      /Vortex|MelonLoader|Godot/.test(info.loader) || info.redirect) return "Moderate";
  return "Easy";
}

function resetGuide() {
  $("guide").close();
  $("guideOpen").hidden = $("guideAlert").hidden = true;
  $("guideAlert").replaceChildren();
  activeGuide = null;
}

function setupGuide(item,files = [],group) {
  resetGuide();
  const info = guideInfo[item.page] || item;
  const alerts = guideWarnings(item.page,group);
  activeGuide = {item,info,files,group,alerts};
  const level = guideDifficulty(activeGuide);
  $("guideLevel").textContent = level === "Retired" ? "" : level;
  $("guideOpen").hidden = level === "Retired";
  showGuideWarnings($("guideAlert"),alerts);
  $("guideAlert").hidden = !alerts.length;
  const loader = $("guideLoader");
  loader.replaceChildren();
  // Tormented Souls selects its loader by storefront. Drova offers a real choice.
  if (/BepInEx.* \/ MelonLoader/.test(info.loader))
    for (const name of info.loader.split(" / ")) loader.add(new Option(name,name));
  loader.parentElement.hidden = !loader.length;
  $("guideStore").value = $("guideOS").value = "";
  $("guideHelp").open = false;
}

// Subheadings inherit both their section and any platform or loader restriction.
function guideNodes(os, loader, help) {
  const stack = [], result = [];
  for (const node of notes.children) {
    const text = node.textContent.trim();
    if (/^H[1-6]$/.test(node.tagName)) {
      const level = Number(node.tagName[1]);
      while (stack.length && stack.at(-1).level >= level) stack.pop();
      const parent = stack.at(-1);
      const id = node.id.replace(/^release-/,"");
      const platforms = [];
      if (/^(windows|win32|win64)/.test(id)) platforms.push("windows","deck");
      if (/steam-?deck|proton/.test(id)) platforms.push("deck");
      if (/macos|^mac\b/.test(id)) platforms.push("mac");
      if (/linux|unix/.test(id)) platforms.push("linux");
      const engine = /^(bepinex|melonloader)\b/.exec(id)?.[1];
      const blocked = parent?.blocked || (os && platforms.length && !platforms.includes(os)) ||
        (engine && !loader.toLowerCase().includes(engine));
      let section = parent?.section;
      if (/^(warnings?|important|precautions?|before-installing|recovery)\b/.test(id)) section = "both";
      else if (/^(known-issues|troubleshooting|incompatibilities|compatibility$)/.test(id)) section = "help";
      else if (/^(installation|install\b|automatic-install|manual-install|first-time-setup|step-by-step-instructions|supported-stores)/.test(id))
        section = "steps";
      else if (!section && (platforms.length || engine)) section = "steps";
      stack.push({level,section,blocked});
    }
    const {section,blocked} = stack.at(-1) || {};
    if (blocked || !text) continue;
    if (section !== "both" && section !== (help ? "help" : "steps")) {
      // Some releases have just a placement paragraph below the game title.
      if (section || help || stack.at(-1)?.level > 1 || node.tagName !== "P" ||
          !/^(copy|extract|unzip|place|put|drop|move|merge|unpack|install|restore|back up)\b/i.test(text)) continue;
    }
    if (!help && section !== "both" && os) {
      const exe = /\.exe\b/i.test(text), app = /\.app\b/i.test(text);
      if (exe !== app && (exe ? os === "mac" : os !== "mac")) continue;
    }
    result.push(node);
  }
  return result;
}

function guideSections(parent, nodes, orderLinks = new Map()) {
  let count = 0;
  for (const node of nodes) {
    const heading = /^H[1-6]$/.test(node.tagName);
    if (heading) {
      guideElement(parent,"h4",node.textContent);
      continue;
    }
    const copy = node.cloneNode(true);
    copy.removeAttribute("id");
    for (const el of copy.querySelectorAll("[id]")) el.removeAttribute("id");
    for (const el of copy.querySelectorAll("img,video,iframe,button")) el.remove();
    // Rebirth lists the same prerequisites in its installation bullets.
    // Keep the author's links and qualifiers in the numbered plan.
    for (const row of copy.querySelectorAll("li")) {
      const link = row.querySelector(":scope > a:only-child");
      const target = link && (orderLinks.get(link.href) || orderLinks.get(link.textContent.trim()));
      if (target && link.href.startsWith("https://")) {
        target.replaceWith(...row.childNodes);
        row.remove();
      }
    }
    for (const el of copy.querySelectorAll("a")) {
      if (!el.textContent.trim()) el.remove();
      else if (!el.href.startsWith("https://")) el.replaceWith(el.textContent);
    }
    if (copy.textContent.trim()) { parent.append(copy); count++; }
  }
  return count;
}

function renderGuide() {
  if (!activeGuide) return;
  const {item,info,files,group,alerts} = activeGuide;
  const store = $("guideStore").value, os = $("guideOS").value;
  let loader = $("guideLoader").value || info.loader || "";
  if (item.page === "TormentedSouls") {
    if (store === "gog") loader = "BepInEx 5";
    if (store === "steam" || store === "epic") loader = "BepInEx 6";
  }
  const steps = $("guideSteps"), help = $("guideHelp").querySelector("div");
  steps.replaceChildren();
  help.replaceChildren();
  $("guideStatus").textContent = "";
  $("guideText").hidden = true;
  $("guideName").textContent = item.game && !item.name.includes(item.game) ? item.game+" · "+item.name : item.name;
  const meta = guideElement(steps,"div","","guideMeta");
  guideElement(meta,"bdi",[info.engine,loader].filter(Boolean).join(" · "));
  guideElement(meta,"span",guideDifficulty(activeGuide));
  showGuideWarnings(steps,alerts);
  const paths = {steam:"Steam → Library → Manage → Browse local files",gog:"GOG Galaxy → Manage installation → Show folder",
    epic:"Epic Games → Library → Manage → 📁",xbox:"Xbox → Manage → Files → Browse"};
  if (store && loader !== "Vortex") guideElement(steps,"p",paths[store]);
  const choices = guidePackages(files,store,os,loader);
  const orderLinks = new Map();
  if (files.length && !choices.length) {
    guideElement(steps,"p","No matching download. Check the supported versions.","guideWarning");
  } else {
    if (store || os) guideElement(steps,"p","Check store and platform support before downloading.");
    if (group?.items.size || group?.warnings.size) {
      guideElement(steps,"h4","Installation order");
      for (const {name,conflict,minimum} of group.warnings.values()) {
        const warning = guideElement(steps,"p","","guideWarning");
        guideElement(warning,"bdi",name);
        guideElement(warning,"span",minimum ? "Version too old" : "Incompatible with");
        guideElement(warning,"bdi",conflict || minimum);
      }
      if (group.cycle) guideElement(steps,"p","Circular dependency. Check the mod instructions.","guideWarning");
      else {
        const order = guideElement(steps,"ol");
        for (const req of group.items.values()) {
          if (req.included) continue;
          const line = guideElement(order,"li");
          const link = requirementLink(req);
          line.append(link);
          if (item.page === "mod:cultofthelamb/8") {
            orderLinks.set(req.name,link);
            if (req.url) orderLinks.set(req.url,link);
          }
          if (req.minimum) guideElement(line,"bdi"," ≥ "+req.minimum);
          for (const notes of req.parents.values()) for (const note of notes) guideElement(line,"p",note);
        }
        const pack = group.bundled.get(item);
        if (pack) {
          const bundled = guideElement(steps,"p");
          guideElement(bundled,"span","Included in");
          guideElement(bundled,"bdi"," "+pack);
        } else guideLink(guideElement(order,"li"),item.name,$("files").href);
      }
    }
    const nodes = guideNodes(os,loader,false);
    const inlineDownload = choices.length === 1 && nodes.some(node => node.querySelector(".archiveStep"));
    if (files.length && !inlineDownload) {
      guideElement(steps,"h4","Downloads");
      for (const file of choices) guideLink(guideElement(steps,"p"),file.name,file.url).translate = false;
    } else if (!files.length && (!group?.items.size || group.cycle)) {
      guideLink(guideElement(steps,"p"),info.redirect ? "Installation instructions" : "View on Nexus Mods",info.redirect || $("files")?.href || $("release").href);
    }
    const count = guideSections(steps,nodes,orderLinks);
    if (choices.length === 1) {
      const file = choices[0];
      for (const step of steps.querySelectorAll(".archiveStep")) {
        step.replaceChildren();
        guideElement(step,"span","Download");
        step.append(" ");
        guideLink(step,file.name,file.url).translate = false;
      }
    }
    if (!count && !info.redirect) {
      // Short Vortex descriptions have no heading. Potion Permit uses a bold
      // paragraph for its installation heading. Both may already be translated.
      let instructions;
      if (loader === "Vortex") instructions = notes.querySelector(":scope > p:first-child");
      if (item.page === "mod:potionpermit/4")
        instructions = notes.querySelector(":scope > p:has(> strong:only-child) + p");
      if (instructions) {
        guideElement(steps,"h4","Installation");
        steps.append(instructions.cloneNode(true));
      } else guideElement(steps,"p","Check the download page for installation instructions.");
    }
  }
  const checks = guideElement(help,"ul");
  if (loader.startsWith("BepInEx") || loader === "MelonLoader") {
    const log = guideElement(checks,"li","Check the loader log for missing dependencies.");
    guideElement(log,"code",loader === "MelonLoader" ? "MelonLoader/Latest.log" : "BepInEx/LogOutput.log");
  } else if (loader === "Vortex") guideElement(checks,"li","Check the active game in Vortex and deploy your mods.");
  else if (loader === "ASI") guideElement(checks,"li","Check that the ASI loader and plugin are in the folders specified by the release.");
  if (info.engine === "Unity" && loader.includes("BepInEx"))
    guideElement(checks,"li","Check that the loader matches the Unity build (Mono or IL2CPP).");
  if (group?.items.size) {
    const check = guideElement(checks,"li","Check the required versions.");
    for (const req of group.items.values()) if (!req.included)
      guideElement(check,"bdi",req.name+(req.minimum ? " ≥ "+req.minimum : ""));
  }
  if (os === "deck") guideElement(checks,"li","Check the Proton launch options in the release notes.");
  guideElement(checks,"li","Check the game version and look for an older copy of the mod.");
  guideSections(help,guideNodes(os,loader,true));
  if (!$("reportIssue").hidden) guideLink(help,"Report an issue on GitHub",$("reportIssue").href);
}

document.addEventListener("site-language", () => {
  if ($("guide").open) renderGuide();
});
$("guideOpen").onclick = () => {
  renderGuide();
  $("guide").showModal();
  $("guideBody").scrollTop = 0;
};
$("guideClose").onclick = () => $("guide").close();
for (const key of ["guideStore","guideOS","guideLoader"]) $(key).onchange = renderGuide;
$("guideCopy").onclick = async () => {
  const lines = [$("guideName").textContent];
  for (const select of $("guideOptions").querySelectorAll("select"))
    if (select.value) lines.push(select.selectedOptions[0].textContent);
  for (const el of $("guideSteps").children) {
    if (el.matches("ol,ul")) {
      for (const [i,li] of [...el.children].entries()) lines.push((i+1)+". "+li.innerText.trim());
    } else lines.push(el.innerText.trim());
  }
  lines.push(...new Set([...$("guideSteps").querySelectorAll("a[href]")].map(a => a.href)));
  const text = lines.join("\n");
  try {
    await navigator.clipboard.writeText(text);
    $("guideStatus").textContent = "Copied!";
  } catch {
    const box = $("guideText");
    box.hidden = false;
    box.value = text;
    box.select();
  }
};
