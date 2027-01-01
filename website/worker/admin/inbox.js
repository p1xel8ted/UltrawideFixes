const $ = id => document.getElementById(id);
const openNexus = new Set(["new","investigating","needs_more_info","known_issue"]);
const nexusLabel = item => item.status.replaceAll("_"," ").replace("wont fix","won’t fix");
const githubURL = item => "https://github.com/p1xel8ted/" + item.github.replace("#","/issues/");
function nexusURL(item) {
  const [domain,id] = item.page.slice(4).split("/");
  return "https://www.nexusmods.com/" + domain + "/mods/" + id + "?tab=bugs";
}

export function combine(snapshot, rows, tracked, title) {
  const listings = new Map([...rows,...tracked].map(row => [row.page,row]));
  const entries = [...(snapshot?.items || [])];
  for (const row of rows) {
    const problems = row.feedback?.filter(f => f.status !== "working") || [];
    if (!problems.length) continue;
    const current = problems.filter(f => f.current);
    const latest = Math.max(...problems.map(f => f.updated || 0));
    entries.push({id:"p:" + row.page, page:row.page, similar:[], players:true,
      title:current.map(f => f.total + " " + f.status).join(" · ") || "Previous compatibility reports",
      state:current.length ? "open" : "closed", updated:new Date(latest*1000).toISOString(),
      context:current.map(f => [f.version,f.build,f.status,f.total].join("/")).join(",")});
  }
  return entries.map(item => {
    const row = listings.get(item.page);
    const project = row ? title(row) : item.page?.replace(/^mod:/,"") || item.github.split("#")[0];
    const open = item.state ? item.state === "open" : openNexus.has(item.status);
    const different = !!(item.github && item.nexus && open !== openNexus.has(item.status));
    const revision = [item.updated,item.state,item.status,item.github,item.context].join("|");
    const reviewed = snapshot?.reviews?.[item.id] === revision;
    const sources = [item.github && "GitHub",item.nexus && "Nexus",item.players && "Players"].filter(Boolean);
    const heading = item.title || "Private Nexus report";
    const search = [heading,project,item.github,item.nexus,item.page,item.status,item.state].join(" ").toLowerCase();
    return {...item,heading,row,project,open,different,revision,reviewed,sources,search};
  }).sort((a,b) => Number(b.open)-Number(a.open) || Date.parse(b.updated)-Date.parse(a.updated));
}

export function issueInbox({api,run,message,element,link,title,inspect,render}) {
  const state = $("issue-state"), source = $("issue-source");
  state.onchange = source.onchange = render;
  let entries = [], checked;
  function load(snapshot, rows, tracked) {
    checked = snapshot?.checked;
    entries = combine(snapshot,rows,tracked,title);
    return entries;
  }
  function clear() {
    entries = [];
    checked = null;
    state.value = "active";
    source.value = "";
  }
  const active = item => item.open && !item.reviewed;
  function show(term) {
    const filter = {active, open:i => i.open, different:i => i.different, duplicates:i => i.similar.length,
      reviewed:i => i.reviewed, closed:i => !i.open, all:() => true}[state.value];
    const shown = entries.filter(i => filter(i) && (!source.value || i.sources.includes(source.value)) &&
      term.replace(/^#/,"").split(/\s+/).every(t => i.search.includes(t)));
    $("count").textContent = shown.length + (shown.length === 1 ? " entry" : " entries");
    const stamp = checked ? "GitHub and Nexus checked " + new Date(checked * 1000).toLocaleString() :
      "GitHub and Nexus unavailable. Showing player feedback only.";
    $("project-summary").textContent = stamp + (shown.length ? "" : " · No matching entries");
    $("project-rows").replaceChildren(...shown.map(item => {
      const button = element("button","","project-row issue");
      const heading = element("span",item.heading);
      heading.append(element("small",[item.project,item.github,item.nexus && "Nexus #" + item.nexus].filter(Boolean).join(" · ")));
      const status = element("span",item.players ? (item.open ? "Current" : "Previous") :
        item.github ? (item.open ? "Open" : "Closed") : nexusLabel(item),item.open ? "Changed" : "Quiet");
      if (item.github && item.nexus) {
        status.textContent = "GitHub " + item.state;
        status.append(element("small","Nexus " + nexusLabel(item)));
      }
      const flags = [item.different && "Status differs",item.similar.length && "Possible duplicate",
        item.reviewed && "Reviewed"].filter(Boolean);
      button.append(heading,status,element("span",flags.join(" · ") || item.sources.join(" + "),
        item.different || item.similar.length ? "Review" : ""),element("span",item.updated.slice(0,10),"impact"));
      button.onclick = () => inspect(item.row || {name:item.project},item);
      return button;
    }));
  }
  function details(item,body) {
    $("review-name").textContent = item.heading;
    $("review-release").textContent = item.project + " · " + item.updated.slice(0,10);
    if (item.github) body.append(link(item.github + " · " + item.state,githubURL(item)));
    if (item.nexus) body.append(link("Nexus #" + item.nexus + " · " + nexusLabel(item),nexusURL(item)));
    if (item.different) body.append(element("p","GitHub and Nexus have different statuses.","Review"));
    if (item.players) {
      const related = entries.filter(i => i.page === item.page && !i.players && i.open);
      if (related.length) body.append(element("h3","Open issues for this listing"));
      for (const other of related) body.append(link((other.github || "Nexus #" + other.nexus) + " · " + other.heading,
        other.github ? githubURL(other) : nexusURL(other)));
    }
    if (item.similar.length) {
      body.append(element("h3","Possible duplicates"));
      for (const other of entries.filter(i => item.similar.includes(i.id))) {
        body.append(link((other.github || "Nexus #" + other.nexus) + " · " + other.heading,
          other.github ? githubURL(other) : nexusURL(other)));
      }
    }
    const action = element("button",item.reviewed ? "Undo review" : "Mark reviewed","triage");
    action.onclick = async () => {
      action.disabled = true;
      await run(async () => {
        await api("/issues/review","POST",{id:item.id,revision:item.reviewed ? "" : item.revision});
        item.reviewed = !item.reviewed;
        $("review").close();
        render();
        message(item.reviewed ? "Marked reviewed." : "Review removed.");
      });
      action.disabled = false;
      if (!$("review").open) state.focus();
      else action.textContent = "Save failed. Retry";
    };
    body.append(action);
  }
  return {load,clear,show,details,count:() => entries.filter(active).length};
}
