# Game requests

Cloudflare serves the moderation dashboard at the Worker root and the public API
at `/requests` and `/reactions/<page>`. GitHub Pages serves the collection of fixes.
Only the Worker connects to D1. The browser loads Turnstile when someone submits
or votes on a request.

## Review submissions

The [roadmap](https://www.p1xel8ted.dev/UltrawideFixes/manage/#roadmap) is restricted
to the signed-in GitHub owner. Migration 0016 creates an empty table. Keep actual
tasks in D1, outside public assets, migrations and fixtures. Each checkbox saves
only its own task and revision. Refresh after a conflicting edit on another device.

The [owner dashboard](https://www.p1xel8ted.dev/UltrawideFixes/manage/) opens
from **Manage projects** in the signed-in account menu. GitHub sign-in uses the
existing site callback and the shared 30-day login. Existing dashboard-only
cookies remain scoped to management and logout. The Worker checks the authenticated
numeric GitHub identity for every `/account/manage/` request. The site copy
does not accept moderator credentials. The Worker root retains the token option.

The dashboard calculates a retest priority for each listing when it loads or refreshes.
Review first includes scores of 24 or higher. The 90-day reminder also flags listings
with four or more Steam posts or builds since release or verification, even below that score.
Retired and deprecated listings stay inactive. A zero score only means that the
available data provided no reason to prioritise a retest.

After testing an active catalogue listing, select **Mark as verified**. The owner
dashboard records the release, latest known public Steam build and server time in D1.
Age, Steam activity and dependency changes then count from that check. Open issues
and current player reports still count. A new release or **Undo verification**
returns the listing to its release date. **Verify again** replaces the previous check.

| Evidence | Points |
| --- | --- |
| Current player reports | 36 if any broken, otherwise 24 for partial, plus 4 per additional problem, capped at 40 |
| Mapped open issues | 14 for the first, 5 per additional issue, capped at 24. A linked pair follows GitHub and counts once |
| Game updates | 4 times the larger count of posts or observed builds since release, capped at 16 |
| Updated dependencies | 3 each, capped at 6 |
| Release age | 1 per 30 days, capped at 6 |
| Listing downloads | 1 at 10 downloads, another at each power of ten, capped at 5 |
| Dependent listings | 1 each, capped at 3 |

The last three factors apply only if at least one of the first four contributed.
Reviewing an inbox entry does not close an issue or change its score.

For fallback access, sign in at the Worker root with the moderator token. The dashboard keeps the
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

## Game reactions

`GET /reactions` returns nonzero on-site totals for all cards in one request.
`GET /reactions/<page>` returns the on-site totals for that game. Missing counts
mean zero. The site adds these counts to the GitHub totals for display.
Two games sharing a GitHub release each have their own on-site counts.

Guest reactions work with one tap, without a Turnstile challenge. `POST` to the same
path requires the configured site origin and a JSON body containing a browser
ID (`voter`), a `reaction` key (`+1`, `heart`, `hooray` or `rocket`) and a boolean
`active`. Setting the same state twice has no effect on the totals.
Each browser can add each emoji once per game. D1 stores a separate hash of
the browser ID for each game. The hourly limit is 120 reaction changes per
network address, counted separately from request votes.

The Worker checks game IDs against `/UltrawideFixes/reaction-pages.json` on
the configured site before saving changes. Workers cache this public list
for five minutes. New games become eligible automatically after publication.

## Mod reactions

Game Mods uses the same four reactions. Counts and selections stay on this
site, separate from Nexus endorsements and GitHub releases. The public
`/reactions` totals include mods under their `mod:<domain>/<id>` keys.

Guests use `/reactions/mod:<domain>/<id>` with the same browser ID as for fixes.
Signed-in visitors use `/account/reactions/mod:<domain>/<id>` with their site
session. Both GET and POST on the signed-in route return combined on-site
totals and the current account's selections. POST takes `reaction` and `active`.
The Worker checks the public mod catalog before recording a reaction.

## GitHub sign-in

Register a GitHub App with `https://www.p1xel8ted.dev/` as its only production
callback URL. Leave wildcard matching off. The app needs no webhook,
repository installation or private email permission. Set the public client ID in the
repository variable `UW_LOGIN_CLIENT_ID`. Without it the Pages build omits
sign-in. Set the Worker secret `GITHUB_LOGIN` with Wrangler using a JSON
object containing `clientId`, `clientSecret` and `encryptionKey` (32 random
bytes in standard Base64). Keep the secret out of Pages and Git.

The browser checks OAuth state and sends the code and PKCE verifier to
`POST /account/login`. The Worker exchanges the code, checks the GitHub
profile and sets a Secure, HttpOnly, partitioned cookie for 30 days.
The Worker accepts credentialed site requests only from the configured origin.
D1 stores session digests and encrypted GitHub credentials. Release reactions
renew expiring access on demand when GitHub supplies a refresh token. Renewal
does not extend the 30-day login. If permission is revoked, users can reconnect
GitHub for release reactions while continuing to use the rest of the site.
Browsers that reject the cookie fall back to a tab session of up to eight hours.
Logout removes the linked sessions. The daily job removes expired records.

Saved fixes and mods use the same account, with separate lists on each page.
Guests keep their bookmarks in the current browser. The Worker checks new
mod saves and follows against the public `/UltrawideFixes/mods.json` list using
`mod:<domain>/<id>` keys. Opening an updated page marks that version as seen.
The account badge uses `follow-pages.json` for updates in the other collection.
Sign-in from Game Mods uses the same root callback and returns to `/mods/`
with the original filters, mod and section.

Signed-in visitors use `/account/reactions/<page>` to read and change their
public GitHub reactions. The Worker resolves the release ID using the site's
`/UltrawideFixes/reaction-releases.json`. It compares GitHub user IDs before
removing a reaction. A GitHub error never falls back to an anonymous write.

Requests and request votes still require Turnstile. Signed-in submissions
attach a stable account key to the request. Only the submitter sees their
own request history through `GET /account`. Deleting a report or merging it
into another removes the original from that list. Guests keep their local
identity and their previous activity stays separate.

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

## Private game library

**My Games** in moderation lists imported titles by store. Review in Discord
shows only the match for that request, in an ephemeral reply to the designated
moderator. The notification, fallback webhook, public API and Pages contain no
library data. The dashboard clears its lists and token on sign-out.

Steam is the primary source. The Worker calls
[GetOwnedGames](https://partner.steamgames.com/doc/webapi/IPlayerService#GetOwnedGames)
daily at 18:17 UTC and when a moderator selects **Sync Steam**. The request
excludes played free games. The Worker keeps titles, Steam app IDs, search
keys and sync times. It discards playtime and other Steam metadata.
Matching Steam app IDs take priority. Matching titles alone count as possible
matches, including games on other stores. The list groups identical titles on
the same store, preserving separate IDs for matching. A missing match only
means that neither import found the game.

Set `STEAM_LIBRARY` as a Worker secret containing a JSON object with string
fields `key` and `steamId` for the moderator's own Steam Web API key and
17-digit account ID. Send it on standard input to Wrangler. Never include it
in a command argument, the Wrangler configuration, client assets or Git.
Keep the daily trigger in the live Wrangler configuration. A failed, empty
or incomplete Steam response leaves the last successful import in place.

The [Playnite extension](../playnite) supplies other stores independently.
It sends only names and store labels. Set a separate random `LIBRARY_SYNC_TOKEN`
as a Worker secret for its write-only endpoint. Replacing one source leaves
the other intact. Each upload supports up to 20,000 games. Playnite sends
up to 500 entries per part. A new upload replaces any unfinished parts.
Only the last part publishes the snapshot. The dashboard flags imports
older than 48 hours. Check store sign-ins if a game is missing. Playnite
can retain games even after access expires.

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
python website/generate.py build --output website/_site/UltrawideFixes
python -m http.server 58648 --bind 127.0.0.1 --directory website/_site
```

Open http://127.0.0.1:58648/UltrawideFixes/#requests and submit a game. Check that it appears
only in moderation until approval. Refresh the public list, remove the initial
vote and vote again. Open a game from the library, toggle a reaction and
check its count after reloading. Test keys are restricted to loopback on both ends.

## Deployment

The tracked Wrangler configuration is for local development. Use the ignored
`wrangler.live.json` for production. To reconstruct it, copy `wrangler.json`,
set `database_id` from `npx wrangler d1 list` for `ultrawide-requests`, set
`SITE_ORIGIN` to `https://www.p1xel8ted.dev` and keep the existing Worker name.
The Worker uses this origin for Pages fetches and browser requests.

Run `npx wrangler d1 migrations apply DB --remote -c wrangler.live.json` before
`npx wrangler deploy -c wrangler.live.json`. Worker deployment is separate
from Pages. For a new Worker, set `TURNSTILE_SECRET` and a randomly generated
`ADMIN_TOKEN` as Worker secrets. Use a managed Turnstile widget restricted to
`www.p1xel8ted.dev`. Never publish either secret in Pages, logs or Git.

The Pages workflow reads three public GitHub repository variables,
`REQUESTS_API` (the HTTPS Worker origin), `TURNSTILE_SITE_KEY` and
`UW_LOGIN_CLIENT_ID` for optional GitHub sign-in.
To return to GitHub-only requests, remove both variables and rebuild Pages.

## Older reports

New requests are text only. The moderator can still view screenshots on older
reports. Keep any existing private R2 binding while reports reference its files.
D1 attachments remain accessible without R2.

## Developer test history

Maintenance checks default to private. Choosing a platform and pressing
**Verify and publish** adds a test to the listing. The project displays up
to 20 distinct public date, platform and version combinations. The date uses
UTC. An observed Steam build does not establish which build was tested.
Undoing the latest verification also removes its public entry. A new private
check keeps earlier published tests in history.
