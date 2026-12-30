# Game requests

Cloudflare serves the moderation dashboard at the Worker root and the public API
at `/requests`. GitHub Pages still serves the game library. Only the Worker
connects to D1. The browser loads Turnstile when someone votes or submits.

## Review submissions

Sign in at the Worker root with the moderator token. The dashboard keeps the
token in memory until sign-out or reload. Expand a pending report to read it,
then approve it or choose a different status. Approval sets the status to Requested.
Planned and In progress also accept votes. Declined remains visible without
voting. Closed and Pending stay private. Merge moves distinct votes to another
open request and deletes the source report and its screenshot. Delete removes a
report permanently.

Each browser stores a random identifier and the IDs it voted for. Clearing
browser data loses this association. This is a popularity signal, not proof
of one vote per person. Turnstile and hourly limits help reduce spam.
The Worker limits a network address to 5 submissions and 120 vote changes per
hour using an hourly hash. Repeated names and store links are checked on the
server, including Steam app IDs.

## Discord moderation

Install a dedicated server app with View Channels, Send Messages and Embed
Links. Set these Worker secrets with `npx wrangler secret put NAME -c wrangler.live.json`
from this directory. Enter each value at the prompt. Keep them out of Git,
Pages and local test settings.

- `DISCORD_APP_ID` and `DISCORD_PUBLIC_KEY` come from General Information in the Developer Portal.
- `DISCORD_BOT_TOKEN` comes from the Bot page.
- `DISCORD_GUILD_ID`, `DISCORD_CHANNEL_ID` and `DISCORD_USER_ID` are the numeric IDs
  of the private server, requests channel and individual moderator.

Set the application's Interactions Endpoint URL to the deployed Worker origin
followed by `/discord/interactions`. Discord checks the endpoint with a signed
ping. Every button click requires a valid signature and the configured app,
server, channel and user. No Discord role grants moderation access.

After D1 saves the request and its first vote, the bot posts the game,
resolution, anti-cheat answer and selected issues. The title opens the
dashboard. Review shows the report, store link and existing fixes in a reply
visible only to the moderator. Approve opens voting. Decline publishes a
declined listing with voting disabled. Close keeps the request private.
Only pending requests can change status through a button. The dashboard still
works with its separate moderator token.

The optional `DISCORD_WEBHOOK_URL` secret provides a dashboard link without
buttons if the bot is unavailable. Each delivery attempt times out after eight
seconds. Discord failures do not roll back requests. Check the moderation
queue if delivery fails.

## Local checks

Use Node 24 or newer. In this directory run `npm ci`, `npm test` and
`npm run migrate:local`. Put the official Turnstile test secret
`TURNSTILE_SECRET=1x0000000000000000000000000000000AA` and a throwaway
`ADMIN_TOKEN` of at least 32 characters in the ignored `.dev.vars` file.
Start `npm run local`. The dashboard runs at http://127.0.0.1:8787/.

In a separate PowerShell session at the repository root run

```powershell
$env:REQUESTS_API = 'http://127.0.0.1:8787'
$env:TURNSTILE_SITE_KEY = '1x00000000000000000000AA'
python website/generate.py build
python -m http.server 58648 --bind 127.0.0.1 --directory website/_site
```

Open http://127.0.0.1:58648/#requests and submit a game. Check that it appears
only in moderation until approval. Refresh the public list, remove the initial
vote and vote again. Test keys are restricted to loopback on both ends.

## Deployment

The tracked Wrangler configuration is for local development. Use the ignored
`wrangler.live.json` for production. To reconstruct it, copy `wrangler.json`,
set `database_id` from `npx wrangler d1 list` for `ultrawide-requests` and set
`SITE_ORIGIN` to `https://p1xel8ted.github.io`. Keep the existing Worker name.

Run `npx wrangler d1 migrations apply DB --remote -c wrangler.live.json` before
`npx wrangler deploy -c wrangler.live.json`. Worker deployment is separate
from Pages. For a new Worker, set `TURNSTILE_SECRET` and a randomly generated
`ADMIN_TOKEN` as Worker secrets. Use a managed Turnstile widget restricted to
`p1xel8ted.github.io`. Never publish either secret in Pages, logs or Git.

The Pages workflow reads only two public GitHub repository variables,
`REQUESTS_API` (the HTTPS Worker origin) and `TURNSTILE_SITE_KEY`.
To return to GitHub-only requests, remove both variables and rebuild Pages.

## Older reports

New requests are text only. The moderator can still view screenshots on older
reports. Keep any existing private R2 binding while reports reference its files.
D1 attachments remain accessible without R2.
