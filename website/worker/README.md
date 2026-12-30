# Game requests

Cloudflare serves the moderation dashboard at the Worker root and the public API
at `/requests`. GitHub Pages still serves the game library. Only the Worker
connects to D1. The browser loads Turnstile when someone votes or submits.

## Review submissions

Sign in at the Worker root with the moderator token. The dashboard keeps the
token in memory until sign-out or reload. Expand a pending report to read it,
view the screenshot and approve it. Approval changes its status to Requested.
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

## Discord notifications

To enable alerts, create a webhook in a private Discord channel. From this
directory run `npx wrangler secret put DISCORD_WEBHOOK_URL -c wrangler.live.json`
and paste its URL at the secret prompt. Keep the URL out of Git, Pages and
local test settings. Anyone with the URL can post to the channel.

After D1 saves a new request and its first vote, the Worker posts the game
name, resolution, anti-cheat answer and a link to the moderation dashboard.
The title opens the dashboard. Report text, screenshots and store links stay
out of Discord. Votes, duplicates and status changes send no alerts.

Delivery runs in the background with an eight-second timeout and no retries.
Check the moderation queue if Discord is unavailable. A failed delivery logs
the request number and HTTP status when available. Removing the secret turns
off alerts without disabling submissions.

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

## Screenshot budget

The browser converts one PNG, JPEG or WebP to JPEG, at most 1 MB and 2560
pixels on its longest side. The Worker checks the size and JPEG dimensions.
With `D1_SCREENSHOTS` enabled, the database reserves up to 250 uploads,
using at most about 334 MB for encoded image data. Text requests continue
when the budget runs out. Deletions and failed writes do not restore slots.

There is no R2 subscription requirement. If a private R2 bucket is deliberately
bound as `SHOTS`, new screenshots go there with a separate lifetime cap of
7,500 uploads. Existing D1 screenshots remain readable. Keep the binding while
any R2 screenshots remain. Account-wide usage from other projects counts
towards Cloudflare's limits.
