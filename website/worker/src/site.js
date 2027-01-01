export function siteOrigin(request, env) {
  const origin = request.headers.get("Origin");
  const allowed = (env.SITE_ORIGINS || env.SITE_ORIGIN).split(",").map(value => value.trim()).filter(Boolean);
  return allowed.includes(origin) ? origin : null;
}
