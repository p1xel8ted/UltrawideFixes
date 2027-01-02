// Extra constraints from plugin declarations and distribution notes that Nexus
// doesn't expose as structured requirements. Keep IDs scoped to their game.
const installRules = {
  "mod:cultofthelamb/56": {incompatible:"Skip of the Lamb"},
  "mod:cultofthelamb/58": {incompatible:"Nothing Negative"},
  "mod:sunhaven/31": {included:"mod:sunhaven/30"},
};
// BepInDependency minimums, also present in the matching Thunderstore manifests.
for (const id of [1,8,15,58,59,63,64]) {
  const rule = installRules["mod:cultofthelamb/" + id] ??= {};
  rule.minimum = {"BepInEx Configuration Manager":"18.4.1"};
  if (id === 8) rule.minimum["COTL API"] = "0.3.1";
}

function compareVersions(left, right) {
  const parts = value => {
    const text = String(value).trim();
    if (!/^v?\d{1,9}(?:\.\d{1,9}){1,3}$/i.test(text)) return null;
    return text.replace(/^v/i,"").split(".").map(Number);
  };
  const a = parts(left), b = parts(right);
  if (!a || !b) return null;
  for (let i=0; i<4; i++) {
    const difference = (a[i] || 0) - (b[i] || 0);
    if (difference) return Math.sign(difference);
  }
  return 0;
}

function modRequirements(mod, mods) {
  const rule = installRules[mod.page];
  return mod.requirements.map(([name, notes, id]) => {
    const dependency = id && mods.find(m => m.domain === mod.domain && m.id === id);
    return { name, notes, dependency, page: dependency?.page, minimum:rule?.minimum?.[name], url: id
      ? "https://www.nexusmods.com/" + mod.domain + "/mods/" + id
      : mod.requirementUrls?.[name] };
  });
}

function combinedRequirements(matches, listings) {
  const groups = new Map(), visited = new Set(), visiting = new Set();
  function visit(mod) {
    if (visited.has(mod.page)) return;
    if (!groups.has(mod.domain)) groups.set(mod.domain, {
      game:mod.game, items:new Map(), warnings:new Map(), bundled:new Map(), final:[], cycle:false
    });
    const group = groups.get(mod.domain);
    if (visiting.has(mod.page)) {
      group.cycle = true;
      return;
    }
    visiting.add(mod.page);
    const conflict = installRules[mod.page]?.incompatible;
    if (conflict) group.warnings.set(mod.page,{name:mod.name, conflict});
    // Install local prerequisites before the external plugins that use them.
    const requirements = modRequirements(mod,listings).sort((a,b) => Number(!!b.dependency)-Number(!!a.dependency));
    for (const req of requirements) {
      if (req.dependency) visit(req.dependency);
      const id = req.page || req.url || req.name.trim().toLowerCase();
      if (!group.items.has(id)) group.items.set(id,{...req,parents:new Map()});
      const shared = group.items.get(id);
      if (req.minimum && (!shared.minimum || compareVersions(req.minimum,shared.minimum) > 0))
        shared.minimum = req.minimum;
      if (!shared.parents.has(mod)) shared.parents.set(mod,new Set());
      if (req.notes) shared.parents.get(mod).add(req.notes);
    }
    visiting.delete(mod.page);
    visited.add(mod.page);
  }
  const sorted = [...matches].sort((a,b) => a.name.localeCompare(b.name));
  for (const mod of sorted) visit(mod);
  for (const mod of sorted) {
    const group = groups.get(mod.domain);
    if (group.items.has(mod.page)) continue;
    const pack = group.items.get(installRules[mod.page]?.included);
    if (pack) group.bundled.set(mod,pack.name);
    else group.final.push(mod);
  }
  for (const group of groups.values()) {
    for (const req of group.items.values()) {
      req.included = group.items.get(installRules[req.page]?.included)?.name;
      if (req.minimum && req.dependency && compareVersions(req.dependency.version,req.minimum) === -1)
        group.warnings.set(req.page,{name:req.name + " " + req.dependency.version, minimum:req.minimum});
    }
  }
  return [...groups.values()].sort((a,b) => a.game.localeCompare(b.game));
}
