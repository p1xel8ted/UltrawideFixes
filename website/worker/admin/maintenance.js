import { issueInbox } from "./inbox.js";
import { priority, comparePriority } from "./priority.js";
const $ = id => document.getElementById(id);
const bugs = "Nexus bugs";
const players = "Player reports";
const queues = ["All", "Issues", "Review first", "Changed", "Quiet", "Unknown", "Inactive", players, bugs];
const feedback = row => (row.feedback || []).filter(entry => entry.current);
const issues = row => feedback(row).reduce((sum,entry) => sum + (entry.status === "working" ? 0 : entry.total), 0);
const matchesQueue = (row,key) => key === players ? row.feedback?.length : key === "All" || row.queue === key;
const labels = {new:"new", investigating:"investigating", needs_more_info:"need more info",
  known_issue:"known", fixed:"fixed", duplicate:"duplicate", not_a_bug:"not a bug", wont_fix:"won’t fix"};

function history(rows, counts) {
  const listings = new Map(rows.map(row => [row.page, row]));
  return Object.entries(counts).map(([key, data]) => {
    const [domain, id] = key.split("/");
    const page = "mod:" + key;
    const url = "https://www.nexusmods.com/" + domain + "/mods/" + id + "?tab=bugs";
    const open = (data.new || 0) + (data.investigating || 0) + (data.known_issue || 0) + (data.needs_more_info || 0);
    const closed = (data.fixed || 0) + (data.duplicate || 0) + (data.not_a_bug || 0) + (data.wont_fix || 0);
    const row = listings.get(page) || {page, project:page, name:key === "cuisineer/1" ? "Cuisineer Tweaks" : key,
      source:"Nexus", kind:"mod", changed:[], usedBy:[], url, age:null, posts:0, builds:0,
      partial:true, status:data.hidden ? "hidden" : "unlisted", queue:"Unknown"};
    row.bugs = {url, open, closed, data};
    return row;
  }).sort((a,b) => b.bugs.open - a.bugs.open || b.bugs.closed - a.bugs.closed);
}
const title = row => row.game && !row.name.toLowerCase().includes(row.game.toLowerCase())
  ? row.game + " · " + row.name : row.name;
const release = row => [row.source, row.release, row.loader].filter(Boolean).join(" · ");
const date = time => time ? new Date(time * 1000).toISOString().slice(0, 10) : "unavailable";
const count = (n, noun) => n + " " + noun + (n === 1 ? "" : "s");
const downloads = row => (row.approximate ? "≈" : "") + row.downloads.toLocaleString("en-US") + " downloads";
function element(tag, text, className = "") {
  const el = document.createElement(tag);
  el.textContent = text;
  el.className = className;
  return el;
}

function link(text, url) {
  const a = element("a", text + " ↗");
  a.href = url;
  a.target = "_blank";
  a.rel = "noopener noreferrer";
  return a;
}

export function maintenance({ api, run, message }) {
  let rows = [];
  let tracked = [];
  let checked;
  let queue = location.hash === "#issues" ? "Issues" : "All";
  const review = $("review");
  const filters = [$("project-search"), $("kind"), $("source")];
  const inbox = issueInbox({api,run,message,element,link,title,inspect,render});
  const criteria = $("criteria").textContent;
  const sort = $("priority-sort");
  let coverage = "";
  let periods, revision = 0;
  const digest = $("digest"), period = $("digest-period");
  function renderAlerts() {
    const alerts = $("breakage");
    alerts.replaceChildren();
    for (const row of rows) {
      const broken = feedback(row).find(item => item.status === "broken");
      if (!(broken?.recent >= 2) || row.queue === "Inactive") continue;
      if (!alerts.childElementCount) alerts.append(element("strong","Possible breakage · last 7 days"));
      const link = element("button",title(row)+" · "+row.source+" · "+broken.recent+" players reported this build broken");
      link.onclick = () => inspect(row);
      alerts.append(link);
    }
  }
  function renderDigest() {
    const data = periods?.[period.value];
    const body = $("digest-body");
    body.replaceChildren();
    $("digest-dates").textContent = "";
    if (!data) {
      body.textContent = "Daily snapshots are unavailable.";
      return;
    }
    const stamp = time => new Date(time*1000).toISOString().slice(0,10);
    $("digest-dates").textContent = (data.start ? stamp(data.start)+" → " : "Baseline · ") + stamp(data.at)+" UTC";
    const summary = [];
    if (data.open != null) summary.push(data.open+" open");
    if (data.closed != null) summary.push(data.opened+" new",data.reopened+" reopened",data.closed+" closed");
    if (data.start) summary.push(count(data.checks,"listing")+" verified");
    body.append(element("p",summary.join(" · ") || "Issue history unavailable."));
    const counts = Object.entries(data.searches || {}).sort((a,b)=>b[1].searches-a[1].searches);
    if (counts.length) {
      const totals = counts.reduce((sum,[,row])=>[sum[0]+row.searches,sum[1]+row.empty],[0,0]);
      body.append(element("p",totals[0]+" opt-in catalogue searches in "+data.days+" days · "+totals[1]+" without results"));
      body.append(element("p",counts.map(([lang,row])=>lang.toUpperCase()+" "+row.searches+" ("+row.empty+" empty)").join(" · ")));
    }
    if (data.synced && data.at-data.synced > 10800) body.append(element("p","Issue data was over three hours old at capture."));
    if (!data.start) body.append(element("p","Daily tracking has started. Comparisons appear after the next snapshot."));
    else body.append(element("p","Issue counts compare the two snapshots. Changes between them may not appear. Player report changes compare matching versions and builds only."));
    const indexed = new Map(rows.map(row => [row.page,row]));
    const change = n => n == null ? "—" : (n>0 ? "+" : "") + n.toLocaleString();
    const items = data.pages.filter(item => indexed.has(item.page));
    const list = element("div","","digest-list");
    const labels = ["Downloads Δ","Working Δ","Problems Δ","Problems now"];
    const add = (name,values) => {
      const row = element("div","","digest-row");
      row.append(name,...values.map((v,i)=>{
        const cell = element("span",v);
        if (list.childElementCount) cell.prepend(element("small",labels[i]+" "));
        return cell;
      }));
      list.append(row);
    };
    add(element("strong","Listing"),labels);
    const visible = items.filter(r => r.downloads || r.positive || r.delta || r.reports)
      .sort((a,b) => (b.delta||0)-(a.delta||0) || b.reports-a.reports || (b.downloads||0)-(a.downloads||0));
    for (const entry of visible) {
      const row = indexed.get(entry.page);
      const button = element("button",title(row)+" · "+row.source);
      button.onclick = () => inspect(row);
      add(button,[(entry.approximate && entry.downloads != null ? "≈" : "") + change(entry.downloads),
        change(entry.positive),change(entry.delta),String(entry.reports)]);
    }
    if (visible.length) {
      body.append(list,element("p","Problems include partial and broken reports. A dash means no comparable data. Download totals that fell are excluded."));
    } else if (data.start) body.append(element("p","No changes or current problems to show."));
  }
  async function loadDigest() {
    const id = ++revision;
    $("digest-body").textContent = "Loading trends…";
    const data = await api("/trends").catch(error => {
      if ([401,403].includes(error.status)) throw error;
      return null;
    });
    if (id !== revision) return;
    periods = data;
    renderDigest();
    message("");
  }
  digest.ontoggle = () => { if (digest.open && !periods) run(loadDigest); };
  period.onchange = renderDigest;

  function render() {
    const unified = queue === "Issues";
    $("criteria").textContent = unified ?
      "Imported reports appear once. GitHub determines whether a linked issue is open. Reviewing an entry only changes this dashboard." :
      queue === bugs ? "Nexus shows the original report statuses. Priority uses the GitHub status for linked reports." : criteria;
    sort.hidden = unified || queue === bugs || queue === players;
    $("kind").hidden = $("source").hidden = unified;
    $("issue-state").hidden = $("issue-source").hidden = !unified;
    filters[0].placeholder = unified ? "Search issues or games" : "Search games, mods or loaders";
    filters[0].setAttribute("aria-label",filters[0].placeholder);
    const term = filters[0].value.trim().toLowerCase();
    const matches = row => (!filters[1].value || filters[1].value === row.kind) &&
      (!filters[2].value || filters[2].value === row.source) &&
      [title(row), row.project, row.page, row.engine, row.steam, release(row)].join(" ").toLowerCase().includes(term);
    const matching = rows.filter(matches);
    const reports = tracked.filter(matches);
    const total = field => reports.reduce((sum,row) => sum + row.bugs[field], 0);
    for (const button of $("queues").children) {
      const key = button.value;
      button.setAttribute("aria-pressed", key === queue);
      button.lastChild.textContent = key === "Issues" ? inbox.count() : key === bugs ? (checked ? total("open") + " open" : "—") :
        matching.filter(row => matchesQueue(row,key)).length;
    }
    if (unified) return inbox.show(term);
    const shown = queue === bugs ? reports : matching.filter(row => matchesQueue(row,queue));
    if (queue === players) shown.sort((a,b) => issues(b)-issues(a) || feedback(b).length-feedback(a).length);
    if (!sort.hidden && sort.value !== "priority") {
      shown.sort((a,b) => sort.value === "name" ? title(a).localeCompare(title(b)) :
        sort.value === "open" ? b.open.length - a.open.length :
        (b[sort.value] ?? -1) - (a[sort.value] ?? -1));
    }
    $("count").textContent = count(new Set(shown.map(row => row.project)).size, "project");
    $("project-summary").textContent = shown.length ?
      count(shown.length, "listing") + " · Select a listing for its score breakdown." + coverage :
      "No matches. Try another filter.";
    if (queue === bugs) {
      $("project-summary").textContent = !checked ? "Nexus history unavailable." : !shown.length ?
        "No Nexus reports match these filters." : total("open") + " open · " + total("closed") + " closed · " +
        reports.reduce((sum,row) => sum + (row.bugs.data.fixed || 0), 0) + " fixed · " +
        reports.reduce((sum,row) => sum + (row.bugs.data.private || 0), 0) + " private · Checked " +
        new Date(checked * 1000).toLocaleString();
    }
    $("project-rows").replaceChildren(...shown.map(row => {
      const button = element("button", "", "project-row");
      const left = element("span", title(row));
      left.append(element("small", release(row) + (row.bugs?.data.hidden ? " · Hidden" : "")));
      button.onclick = () => inspect(row);
      if (queue === bugs) {
        const {open, closed, data} = row.bugs;
        button.append(left, element("span", open + " open", open ? "Review" : ""),
          element("span", closed + " closed · " + (data.fixed || 0) + " fixed"),
          element("span", data.private ? data.private + " private" : "", "impact"));
        return button;
      }
      const changes = [];
      if (row.feedback?.length) {
        const counts = feedback(row).map(r => r.total + " " + r.status);
        changes.push(counts.join(" · ") || "Past reports only");
      }
      if (row.open.length) changes.push(count(row.open.length,"open issue"));
      if (row.posts) changes.push(count(row.posts, "update post"));
      if (row.builds) changes.push(count(row.builds, "observed build"));
      if (row.changed.length) changes.push(row.changed.length === 1 ? "1 dependency changed" : row.changed.length + " dependencies changed");
      const signal = element("span", changes.shift() || (row.partial ? "Limited data" : "No changes found"));
      if (changes.length) signal.append(element("small", changes.join(" · ")));
      const age = element("span", row.age === null ? "No date" : count(row.age, "day") + " ago", "impact");
      if (row.verified) age.textContent = "Verified " + date(row.verified.checked);
      if (row.downloads != null) age.append(element("small", downloads(row)));
      if (row.usedBy.length) age.append(element("small", "Required by " + count(row.impact ?? row.usedBy.length,"project")));
      const rank = element("span",row.queue,row.queue);
      if (row.queue !== "Inactive") {
        const score = element("strong",String(row.score),"priorityScore");
        score.setAttribute("aria-label","Priority " + row.score + " out of 100");
        rank.prepend(score);
      }
      button.append(left, rank, signal, age);
      return button;
    }));
  }

  function verification(row, body) {
    const {verified, current} = row;
    const hint = element("p", verified
      ? "Verified " + date(verified.checked) + (verified.build ? " · Steam build " + verified.build : "")
      : "Start tracking changes from today. Open issues and player reports still count.");
    const status = element("div","");
    status.setAttribute("role","status");
    body.append(hint);
    if (current.build && current.build !== verified?.build)
      body.append(element("p","Latest known Steam build " + current.build));
    function action(label, payload) {
      const button = element("button",label,"verify");
      button.onclick = () => run(async () => {
        status.textContent = "Saving…";
        try {
          await api("/maintenance/verify","POST",{page:row.page,...payload});
          await load();
        } catch (error) {
          status.textContent = error.message;
          throw error;
        }
        review.close();
        $("queues").querySelector("button[value='" + queue + "']").focus();
        const updated = rows.find(r => r.page === row.page);
        message([title(row), payload.undo ? "Verification removed" : "Verified", updated?.queue].filter(Boolean).join(" · "));
      });
      body.append(button);
      return button;
    }
    const platform = element("select","");
    platform.setAttribute("aria-label","Publish tested platform");
    platform.add(new Option("Private check",""));
    for (const name of ["Windows","Linux","Steam Deck","Proton","macOS"])
      platform.add(new Option("Publish · "+name,name));
    body.append(platform);
    const payload = {released:row.updated || "",...current};
    const label = verified ? "Verify again" : "Mark as verified";
    const save = action(label,payload);
    platform.onchange = () => {
      payload.publishPlatform = platform.value || undefined;
      save.textContent = platform.value ? "Verify and publish" : label;
    };
    if (verified) action("Undo verification",{undo:verified.checked});
    body.append(status);
  }

  function inspect(row, item) {
    $("review-name").textContent = title(row);
    $("review-release").textContent = [release(row), row.engine, row.updated?.slice(0, 10), row.status !== "listed" && row.status].filter(Boolean).join(" · ");
    const body = $("evidence");
    body.replaceChildren();
    if (item) inbox.details(item, body);
    if (!item && row.queue !== "Inactive") {
      if (row.current) verification(row,body);
      body.append(element("h3","Priority " + row.score + " / 100"));
      for (const factor of row.factors) {
        const line = element("div",factor.label,"scoreLine");
        line.append(element("strong","+" + factor.points));
        body.append(line);
      }
      if (!row.score) body.append(element("p","No priority signals in the available data."));
      if (row.queue === "Review first" && row.score < 24) {
        body.append(element("p","Flagged by the 90-day reminder after four or more game updates."));
      }
      if (row.downloads != null) body.append(element("small", downloads(row)));
      if (row.partial) body.append(element("p","Steam history is incomplete for this listing."));
      if (coverage) body.append(element("small",coverage.slice(3)));
    }
    if (!item && row.open.length) {
      body.append(element("h3",count(row.open.length,"open issue")));
      for (const issue of row.open) {
        const url = issue.github ? "https://github.com/p1xel8ted/" + issue.github.replace("#","/issues/") : row.bugs?.url || row.url;
        body.append(link((issue.github || "Nexus #" + issue.nexus) + " · " + issue.heading,url));
      }
    }
    if (row.feedback?.length) {
      body.append(element("h3","Player reports"));
      for (const entry of [...row.feedback].sort((a,b) => Number(b.current)-Number(a.current))) {
        body.append(element("p", [entry.current ? "Current" : "Previous", entry.version,
          entry.build && "Steam build " + entry.build, entry.total + " " + entry.status].filter(Boolean).join(" · ")));
      }
      body.append(element("small","Steam builds reflect public updates, not the player's installed build."));
      const notes = element("div","");
      body.append(notes);
      const actions = body.querySelectorAll(".triage, .verify");
      for (const action of actions) action.disabled = true;
      run(async () => {
        const items = await api("/feedback/" + row.page).catch(error => {
          if (error.status === 401 || error.status === 403) throw error;
          notes.textContent = "Couldn’t load private notes.";
          return [];
        });
        message("");
        if (!items.length) return;
        notes.append(element("h3","Private notes · latest 100"));
        for (const item of items) {
          notes.append(element("small", [date(item.updated),item.status,item.version,item.build && "Build " + item.build]
            .filter(Boolean).join(" · ")), element("p",item.note));
        }
      }).finally(() => { for (const action of actions) action.disabled = false; });
    }
    if (row.url && row.url !== row.bugs?.url) body.append(link("Open project", row.url));
    if (item) { review.showModal(); review.scrollTop = 0; return; }
    if (row.bugs) {
      const {open, closed, data, url} = row.bugs;
      body.append(element("h3", "Nexus reports · " + open + " open · " + closed + " closed"),
        element("p", Object.entries(labels).filter(([key]) => data[key]).map(([key,label]) =>
          data[key] + " " + label).join(" · ")), link("View reports on Nexus", url));
      if (data.private) body.append(element("small", count(data.private, "private report") + " included. Sign in on Nexus to read them."));
      if (!row.queue) { review.showModal(); review.scrollTop = 0; return; }
    }
    if (row.steam && (row.updated || row.verified)) {
      const news = "https://store.steampowered.com/news/app/" + row.steam;
      const since = row.verified ? "verification" : "release";
      body.append(element("p", "Since " + since + ", we found " + count(row.posts, "update post") + " and observed " +
        count(row.builds, "public build") + ". These can overlap."));
      if (row.build) body.append(element("p", "Latest public build " + row.build[1] + " · " + date(row.build[0])));
      if (row.latest.length) body.append(element("h3", "Latest update posts"));
      for (const [when, gid, name] of row.latest) body.append(link(date(when) + " · " + name, news + "/view/" + gid));
      body.append(link("Steam news", news), element("small",
        "Posts checked " + date(row.newsAt) + " · Builds checked " + date(row.buildAt)));
      if (row.partial) body.append(element("p", "History is incomplete or out of date. Counts may be low."));
    } else {
      body.append(element("p", "No Steam game or release date available for comparison."));
    }
    for (const [label, items] of [[row.verified ? "Dependencies updated since verification" : "Dependencies updated since release", row.changed], ["Required by", row.usedBy]]) {
      if (!items.length) continue;
      body.append(element("h3", label + " (" + items.length + ")"));
      for (const item of items) {
        const other = rows.find(candidate => candidate.page === item.page);
        if (!other) continue;
        const path = item.via?.length ? "via " + item.via.join(" → ") : "Direct";
        const signals = [path, other.queue, other.open?.length && count(other.open.length,"open issue"),
          issues(other) && count(issues(other),"player report")].filter(Boolean);
        const entry = link(item.name,other.url);
        entry.append(element("small",signals.join(" · ")));
        body.append(entry);
      }
    }
    review.showModal();
    review.scrollTop = 0;
  }

  async function load() {
    const [projects, snapshot, entries] = await Promise.all([api("/maintenance"), api("/bugs").catch(() => null),
      api("/issues").catch(() => null)]);
    rows = projects;
    checked = snapshot?.checked;
    tracked = history(rows, snapshot?.counts || {});
    // Hidden mods with reports are absent from the public registry.
    rows.push(...tracked.filter(row => !rows.includes(row)));
    const reports = inbox.load(entries, rows, tracked);
    coverage = !entries?.checked ? " · Issue data unavailable" :
      Date.now()/1000 - entries.checked > 10800 ? " · Issue data over three hours old" : "";
    if (!rows.some(row => row.downloads != null)) coverage += " · Download counts unavailable";
    for (const row of rows) Object.assign(row,priority(row,reports));
    rows.sort(comparePriority);
    renderAlerts();
    periods = null;
    if (digest.open) await loadDigest();
    render();
    message("");
  }

  function clear() {
    revision++;
    periods = null;
    digest.open = false;
    $("breakage").replaceChildren();
    $("digest-body").replaceChildren();
    $("digest-dates").textContent = "";
    inbox.clear();
    review.close();
    rows = [];
    tracked = [];
    checked = null;
    queue = "All";
    sort.value = "priority";
    for (const input of filters) input.value = "";
    for (const button of $("queues").children) button.lastChild.textContent = "";
    for (const id of ["review-name", "review-release", "evidence", "project-rows", "project-summary"])
      $(id).replaceChildren();
    $("maintenance").hidden = true;
  }
  for (const key of queues) {
    const button = element("button", key);
    button.value = key;
    button.append(element("span", ""));
    button.onclick = () => {
      if ((queue === "Issues") !== (key === "Issues")) filters[0].value = "";
      if (key === "Issues" || location.hash === "#issues") {
        window.history.replaceState(null,"",location.pathname + location.search + (key === "Issues" ? "#issues" : ""));
      }
      queue = key;
      render();
    };
    $("queues").append(button);
  }
  filters.forEach(input => input.oninput = render);
  sort.onchange = render;
  $("reload-projects").onclick = () => run(load);
  $("dismiss").onclick = () => review.close();
  return { load, clear };
}
