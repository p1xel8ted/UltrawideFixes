import { lookupOwnership } from "./library.js";

// Player input stays inside inline code so it cannot format links or mentions.
function literal(text) {
  return "`" + text.replaceAll("`", "'").replace(/[\p{Cc}\p{Cf}\p{Zl}\p{Zp}]/gu, " ") + "`";
}

const noMentions = { parse: [] };
const userAgent = "DiscordBot (https://github.com/p1xel8ted/UltrawideFixes, 1.0)";
const decisions = { approve: "Requested", decline: "Declined", close: "Closed" };

function configured(env) {
  return env.DISCORD_APP_ID && env.DISCORD_PUBLIC_KEY && env.DISCORD_GUILD_ID &&
    env.DISCORD_CHANNEL_ID && env.DISCORD_USER_ID;
}

function buttons(id) {
  const button = (action, label, style) => ({
    type: 2, style, label, custom_id: `request:${id}:${action}`,
  });
  return [{
    type: 1,
    components: [
      button("approve", "Approve", 3), button("decline", "Decline", 4),
      button("close", "Close", 2), button("review", "Review", 1),
    ],
  }];
}

function summary({ id, name, resolution, antiCheat, dashboard }) {
  return {
    title: `Review game request #${id}`, url: dashboard, color: 0x73deef,
    fields: [
      { name: "Game", value: literal(name) },
      { name: "Resolution", value: literal(resolution), inline: true },
      { name: "Anti-cheat", value: antiCheat, inline: true },
    ],
  };
}

export async function notifyDiscord(env, item) {
  const embed = summary(item);
  try {
    if (configured(env) && env.DISCORD_BOT_TOKEN) {
      // Only the checklist goes on the card. The moderator can request the full report privately.
      const issues = item.problem.split(/\r?\n\r?\n/, 1)[0].split(/\r?\n/);
      if (issues.length <= 14 && issues.every(line => /^• .{1,56}$/.test(line))) {
        embed.fields.push({ name: "Issues", value: issues.map(line => literal(line.slice(2))).join("\n") });
      }
      embed.footer = { text: "Approve opens voting · Decline is public · Close keeps it private" };
      const response = await fetch(`https://discord.com/api/v10/channels/${env.DISCORD_CHANNEL_ID}/messages`, {
        method: "POST", redirect: "manual", signal: AbortSignal.timeout(8000),
        headers: { "Content-Type": "application/json", "User-Agent": userAgent, Authorization: "Bot " + env.DISCORD_BOT_TOKEN },
        body: JSON.stringify({ allowed_mentions: noMentions, embeds: [embed], components: buttons(item.id) }),
      });
      if (response.ok) return;
      console.warn(`Discord bot for request #${item.id} returned HTTP ${response.status}.`);
    }
  } catch {
    console.warn(`Discord bot for request #${item.id} failed.`);
  }

  // Keep basic dashboard alerts available during setup or if the bot cannot post.
  if (!env.DISCORD_WEBHOOK_URL) return;
  try {
    const url = new URL(env.DISCORD_WEBHOOK_URL);
    url.searchParams.set("wait", "true");
    const response = await fetch(url, {
      method: "POST", redirect: "manual", signal: AbortSignal.timeout(8000),
      headers: { "Content-Type": "application/json", "User-Agent": userAgent },
      body: JSON.stringify({ allowed_mentions: noMentions, embeds: [summary(item)] }),
    });
    if (!response.ok) console.warn(`Discord webhook for request #${item.id} returned HTTP ${response.status}.`);
  } catch {
    // A fetch error can contain the webhook token.
    console.warn(`Discord webhook for request #${item.id} failed.`);
  }
}

// Discord signs the timestamp followed by the original request bytes, before JSON parsing.
async function verified(headers, payload, key) {
  const timestamp = headers.get("X-Signature-Timestamp");
  const signature = headers.get("X-Signature-Ed25519");
  if (!/^\d{10}$/.test(timestamp) || Math.abs(Date.now() / 1000 - Number(timestamp)) > 300 ||
      !/^[a-f\d]{128}$/i.test(signature) || !/^[a-f\d]{64}$/i.test(key)) return false;
  const publicKey = await crypto.subtle.importKey("raw", Uint8Array.fromHex(key), "Ed25519", false, ["verify"]);
  const bytes = await new Blob([timestamp, payload]).arrayBuffer();
  return crypto.subtle.verify("Ed25519", publicKey, Uint8Array.fromHex(signature), bytes);
}

function privateReply(content, embeds = []) {
  return Response.json({ type: 4, data: { content, embeds, flags: 64, allowed_mentions: noMentions } });
}

function libraryStatus({ status, stores, syncedAt }) {
  const labels = {
    exact: "In your library", possible: "Possible match", missing: "Not found", unavailable: "Library unavailable",
  };
  let value = labels[status];
  if (stores.length) value += " · " + literal(stores.join(", ").slice(0, 256));
  if (syncedAt && Date.now() - Date.parse(syncedAt) > 48 * 60 * 60 * 1000) {
    value += `\nLast synced <t:${Math.floor(Date.parse(syncedAt) / 1000)}:R>`;
  }
  return value;
}

export async function handleInteraction(request, env, payload) {
  if (!await verified(request.headers, payload, env.DISCORD_PUBLIC_KEY)) {
    return new Response("Invalid Discord signature.", { status: 401 });
  }
  const event = JSON.parse(await payload.text());
  if (event.type === 1) return Response.json({ type: 1 });
  if (!configured(env) || event.application_id !== env.DISCORD_APP_ID ||
      event.guild_id !== env.DISCORD_GUILD_ID || event.channel_id !== env.DISCORD_CHANNEL_ID ||
      event.member?.user?.id !== env.DISCORD_USER_ID || event.message?.author?.id !== env.DISCORD_APP_ID) {
    return privateReply("Only the designated moderator can use these controls in the requests channel.");
  }

  const match = /^request:([1-9]\d*):(approve|decline|close|review)$/.exec(event.data?.custom_id);
  if (event.type !== 3 || event.data?.component_type !== 2 || !match || !Number.isSafeInteger(Number(match[1]))) {
    return privateReply("Unrecognized request action.");
  }
  const id = Number(match[1]);
  const action = match[2];
  const dashboard = new URL("/", request.url).href;
  if (action === "review") {
    const row = await env.DB.prepare("SELECT name, problem, fixes, store, store_key FROM requests WHERE id = ? AND status = 'Pending'")
      .bind(id).first();
    if (!row) return privateReply("This request is no longer pending.");
    const report = text => "```\n" + text.replaceAll("`", "'").replace(/\p{Cf}/gu, "") + "\n```";
    const [ownership] = await lookupOwnership(env.DB, [row]);
    const embeds = [{
      title: `Request #${id} · Open dashboard`, url: dashboard, description: report(row.problem),
      fields: [{ name: "My Games", value: libraryStatus(ownership) }],
    }];
    if (row.fixes) embeds.push({ title: "Existing fixes", description: report(row.fixes) });
    return privateReply(literal(row.name) + "\n" + literal(row.store), embeds);
  }

  // A second click or a dashboard decision must never be overwritten by a stale button.
  const changed = await env.DB.prepare("UPDATE requests SET status = ? WHERE id = ? AND status = 'Pending' RETURNING name")
    .bind(decisions[action], id).first();
  if (!changed) return privateReply("This request is no longer pending. Check the dashboard for its current status.");
  const outcome = { approve: "Approved · Voting open", decline: "Declined · Voting closed", close: "Closed · Private" };
  return Response.json({
    type: 7, data: {
      allowed_mentions: noMentions, components: [],
      embeds: [{ title: `Request #${id} · ${outcome[action]}`, url: dashboard, description: literal(changed.name) }],
    },
  });
}
