// Render player-supplied text literally, including any links or Markdown.
function literal(text) {
  return "`" + text.replaceAll("`", "'").replace(/[\p{Cc}\p{Cf}\p{Zl}\p{Zp}]/gu, " ") + "`";
}

export async function notifyDiscord(webhook, { id, name, resolution, antiCheat, dashboard }) {
  try {
    const url = new URL(webhook);
    url.searchParams.set("wait", "true");
    const response = await fetch(url, {
      method: "POST",
      redirect: "manual",
      signal: AbortSignal.timeout(8000),
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        allowed_mentions: { parse: [] },
        embeds: [{
          title: `Review game request #${id}`,
          url: dashboard,
          color: 0x73deef,
          fields: [
            { name: "Game", value: literal(name) },
            { name: "Resolution", value: literal(resolution), inline: true },
            { name: "Anti-cheat", value: antiCheat, inline: true },
          ],
        }],
      }),
    });
    if (response.ok) return true;
    console.warn(`Discord notification for request #${id} returned HTTP ${response.status}.`);
  } catch {
    // A fetch error can contain the webhook URL and its token.
    console.warn(`Discord notification for request #${id} failed.`);
  }
  return false;
}
