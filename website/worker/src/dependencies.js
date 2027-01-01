// Shortest paths keep direct dependencies first and count each listing once.
export function dependencyPaths(edges, start) {
  const seen = new Set([start]);
  const paths = [[start]];
  for (const path of paths) {
    for (const next of edges.get(path.at(-1)) || []) {
      if (!next || seen.has(next)) continue;
      seen.add(next);
      paths.push([...path,next]);
    }
  }
  return paths.slice(1);
}
