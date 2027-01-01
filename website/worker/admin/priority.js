// Rank a listing, not a game. A linked Nexus/GitHub pair is one inbox entry.
export function priority(row, entries) {
  const open = entries.filter(i => i.page === row.page && !i.players && i.open);
  const factors = [];
  const add = (label, points) => { if (points > 0) factors.push({label,points}); };
  const result = queue => ({queue,open,factors,score:factors.reduce((sum,f) => sum + f.points,0)});
  if (row.queue === "Inactive") return result("Inactive");

  const reports = (row.feedback || []).filter(f => f.current && f.status !== "working");
  const problems = reports.reduce((sum,f) => sum + f.total,0);
  const broken = reports.some(f => f.status === "broken");
  if (problems) add("Current player reports", Math.min(40,(broken ? 36 : 24) + 4 * (problems-1)));
  if (open.length) add("Open issues", Math.min(24,14 + 5 * (open.length-1)));
  // One Steam patch can produce both a news item and a build.
  const updates = Math.max(row.posts,row.builds);
  add("Game updates", Math.min(16,4 * updates));
  add("Updated dependencies", Math.min(6,3 * row.changed.length));
  if (!factors.length) return result(row.queue);

  // Age and reach can increase priority only when there is something to investigate.
  add(row.verified ? "Time since verification" : "Time since release", Math.min(6,Math.floor(row.age / 30)));
  add("Downloads", Math.min(5,Math.floor(Math.log10(row.downloads || 1))));
  add("Other listings requiring this", Math.min(3,row.usedBy.length));
  const ranked = result("Changed");
  if (ranked.score >= 24 || (row.age >= 90 && updates >= 4)) ranked.queue = "Review first";
  return ranked;
}

export function comparePriority(a,b) {
  return Number(a.queue === "Inactive") - Number(b.queue === "Inactive") ||
    b.score - a.score || b.open.length - a.open.length ||
    Math.max(b.posts,b.builds) - Math.max(a.posts,a.builds) ||
    (b.downloads || 0) - (a.downloads || 0) || a.name.localeCompare(b.name);
}
