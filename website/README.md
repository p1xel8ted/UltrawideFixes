# Maintaining The Ultra-Wide Collection

[What’s new](https://www.p1xel8ted.dev/UltrawideFixes/whats-new/) publishes the latest
dated update per active listing in HTML, RSS and Atom. GitHub and Nexus versions
can differ. The public feeds contain no account data. Game follows are stored by
hub ID and expanded against the current registry when loading My Updates. Removing
a game follow preserves independent saves and follows. Apply Worker migration
0015 before deploying game follows.

The [library](https://www.p1xel8ted.dev/) and the [game index](../README.md)
use [games.json](games.json). Every game has a display name, an exact GitHub release tag,
engine, loader and the IDs of the current downloads. Two games can share a tag.
The first import records existing public asset IDs. Subsequent package changes require
a successful delivery check.

## Project registry

The collection build refreshes public Steam update history daily with
`python website/steam_history.py website/_site`. It reads the last published
snapshot, checks up to 100 recent Steam events per app, and records the public
branch build ID and timestamp from api.steamcmd.net. These are two overlapping
signals. The build count starts from the first observation and can miss interim
builds. Only public data goes into the snapshot. The Worker computes the private
[review queue](https://www.p1xel8ted.dev/UltrawideFixes/manage/) on demand.

The **Nexus bugs** tab shows open and closed reports, including private
counts. Fixed reports are a subset of closed reports. Select a listing for
the breakdown and a link to its Bugs tab. The checked time is the last
successful upload.

GitHub Actions checks the [Nexus team bug feed](https://api-docs.nexusmods.com/#tag/mod-bugs/operation/getMyModBugs)
hourly in UltrawideFixes, Game-Mods, Graveyard-Keeper-Mods and Sun-Haven-Mods.
Each workflow uses its own repository's issue permissions and encrypted
`NEXUS_API_KEY`. The three downstream workflows pin the importer to a commit
in UltrawideFixes. Update their checkout references when upgrading the script.
Only UltrawideFixes uploads counts, using the dedicated `BUG_SYNC_TOKEN`
shared with the Worker. No workflow writes to Nexus.

Use **Import Nexus reports** in Actions to preview matches. Select **Import
new reports** for a live run. Scheduled writes require the repository
variable `NEXUS_IMPORT_ENABLED` set to `true`. Issue bodies carry a Nexus ID
to prevent repeat imports. The importer checks open
and closed issues, then rechecks visibility and routing on Nexus. Only
explicitly non-private reports on published listings and the approved
Cuisineer listing qualify. GitHub gets the original date, status, a link to
the mod's Bugs tab and a filtered excerpt where available. Replies and
attachments stay on Nexus. Closed reports are closed on import. Later edits,
visibility changes and closures are independent on the two platforms.

Report links use the registry repository, page and version. For extensions
without a confirmed source repository the tracker defaults to Game-Mods.
The visitor reviews the draft on GitHub and chooses whether to submit.

The homepage repository builds [All games](https://www.p1xel8ted.dev/games/)
and a static hub for each game from the public registry. The two library search
boxes pass their current query to `/games/?q=…`. Detail pages link to
`/games/{Steam app ID}/` or the fix page key for games without a Steam ID.
Vortex extensions use their target game's hub while remaining under Modding Tools.
When adding a new domain or extension, check its mapping in `project-sources.json`.

Mod detail pages and game hubs share `public/checklist.js` to render linked
requirement lists with the original Nexus notes. The original requirements
triples stay intact. `requirementUrls` supplies external HTTPS links by name.
“Required by” uses only direct references within the same Nexus game.

[My Library](https://www.p1xel8ted.dev/mods/?library=1) brings saved projects
and collections together. Guest data stays in the browser. Signed-in users
can import bookmarks without removing the local copies. Search and display
choices are saved per view. The history retains the latest 30 distinct projects
and can be cleared. GitHub reaction selections refresh on opening a fix.

In My collections, create a private link to the last saved version of a draft.
Anyone with the link can see that snapshot and its author's GitHub username.
One link is active per collection. Replacing or revoking it invalidates the
previous link. Subsequent edits and public review are independent of that copy.

[Community collections](https://www.p1xel8ted.dev/mods/?community=1) are reviewed
in **Management → Collections**. A signed-in player can draft a list from
Saved or Game Mods, then submit 2–24 mods from one game. Only owner approval
replaces the public snapshot. Followers see approved updates in My updates.
Saving bookmarks the listed mods individually. A heart and a follow are separate
account actions. Version warnings compare registry pages and tracked dependencies
against the approved snapshot. External files and local installations are not checked.

The [starter collections](https://www.p1xel8ted.dev/mods/#starters) use ordered
Nexus IDs in `generate.py` under `starter_collections`. Each game has a shareable
`/mods/?starter=<domain>` page linked from its hub. A missing or retired pick
hides the collection. Save collection bookmarks the featured mods only. Their
dependencies appear in the same installation planner used by Saved mods.

On [Saved mods](https://www.p1xel8ted.dev/mods/?saved=1), Combined requirements
uses the visible bookmarks after game and search filters. It follows nested
requirements once per listing and groups them by Nexus domain. Each dependency
links back to its direct users with their individual notes. Saved indicates a
bookmark only. The panel uses the existing account or guest bookmark set.

Both collections build their installation guide from published instructions,
registry metadata and labelled downloads. Difficulty is an estimate. Multiple
loaders, patchers, cycles or three prerequisites indicate advanced setup.
Other dependencies, package choices and special warnings generally indicate
moderate setup. The remaining guides are marked easy. Filters narrow filenames
without verifying store or platform support. Keep replacement warnings in
`guideWarnings` scoped to the releases or packs that document them.

The installation order follows dependencies before their consumers. Items in
the last step can be installed in any order. A cycle suppresses the suggested
order for that game. Keep `install.js` aligned with the plugins’ BepInDependency
and BepInIncompatibility declarations and pack contents. The checker compares
numeric minimums with published or optionally entered versions. It cannot
inspect installed files. Entered versions stay in memory for the current page.
Individual mod pages use the same plan in the download sidebar without a
bookmark or login. The final mod link opens the Nexus files tab.
Run `node --test website/test_install.cjs` for the planner regression suite.

Every site build publishes [project-registry.json](https://www.p1xel8ted.dev/UltrawideFixes/project-registry.json).
Use this file for cross-collection lookups. It covers the collection, public Nexus
listings and the standalone tools selected in [project-sources.json](project-sources.json).
The public site still loads the smaller indexes for each screen.

Schema version 1 has two maps.

- `projects` groups distribution pages by stable project ID. Keys are
  `fix:<page>`, `mod:<domain>/<id>` and `tool:<repository>`. Vortex extensions
  keep their Nexus IDs and have kind `tool`. Use `steam` to find related projects.
  A repository identifies the owner’s public project collection. Missing information
  stays null. Status `listed` says nothing about compatibility with a game update.
- `pages` uses the exact bookmark and follow keys. Each entry links to its
  project, public page and description when available. Fix entries list the
  verified package IDs and filenames. A version is extracted per package when
  unambiguous. Nexus entries retain their own versions, visibility and
  requirements. A requirement gets a project link only for a matching listing
  in the same domain. Other authors’ mods and DLC retain their original labels.

An explicit `nexusMod` pairs the two editions under one fix project. For example,
`Moonlighter` and `mod:moonlighter/29` both belong to `fix:Moonlighter`. The
Graveyard Keeper fix points to Show Me Moar via `downloadPage`. Each remains
its own project. The build derives `follow-pages.json` from the registry and
keeps separate update dates for each page.

After a local build, run these commands from the repository root to inspect a
project, find everything using a dependency or list projects for a Steam app.

```powershell
python website/registry.py fix:Moonlighter
python website/registry.py mod:graveyardkeeper/79
python website/registry.py 599140
```

Use `--registry PATH` for a downloaded copy. Keep release details in
`games.json` through the usual sync process. Add public domain defaults,
individual listing overrides and standalone tools to `project-sources.json`.
Only public information belongs there. Descriptions continue through the
existing publication checks. Unknown Nexus listings appear automatically
without a source mapping. Unavailable listings follow the site's Nexus fallback.

## Release a game

After verifying a first release, run this from the repository root with the release
guard's evidence folder and the actual engine and loader.

```powershell
python website/generate.py sync --run "$run" --engine "Unity" --loader "BepInEx 5"
```

The default title comes from the GitHub release. Use `--name` if the display name differs.
A Steam header in the release supplies its app ID. Otherwise use `--steam` with the
verified app ID or `--cover` with a public HTTPS artwork URL. Missing images fall back
to a local illustration. Set `"artwork": false` to omit remote images for a game.
Use `"retired": "Reason"` for a retired fix.

For an update or repack, run `python website/generate.py sync --run "$run"`.
It checks the exact release, page, current packages and receipt before recording the
new IDs. It preserves both entries for shared tags. Pass engine or loader options only
if they changed. Never add the local evidence folder to Git.

Review and commit the catalog and any README change with the release. A push to
`main` triggers [the Pages workflow](../.github/workflows/collection.yml). For a title
correction or retirement, edit the catalog and run `python website/generate.py readme`.
Edit the introduction and credits outside the generated markers. [The gallery](../GALLERY.md)
preserves the original hand-picked images independently of the automated release galleries.

## Build and check

From the repository root, use Python 3.11 or later and GitHub CLI with read access.

```powershell
python -m pip install -r website/requirements.txt
python -m unittest discover -s website
python website/generate.py build
```

Open `website/_site/index.html` locally. Pages serves the static files from `public/`,
the generated `games.js`, the individual game pages in `releases/` and the README
badges in `downloads/`. The browser makes no GitHub API requests.

The [account homepage](https://github.com/p1xel8ted/p1xel8ted.github.io) loads the
collection from this project's Pages deployment. It reads the body of
`/UltrawideFixes/index.html` and loads `styles.css`, `games.js` and `library.js`
from the same directory. Keep those paths stable or update the homepage too.
Only direct browser visits to the old project page redirect to the root.
Both addresses use the same origin and the same saved games.
Links open in a new tab or window by default. Keep `target="_blank"` on
the `<base>` element in both pages because the homepage loads only the body
of the collection. Use `target="_self"` for jumps within the page, like Back to top.

### Shared detail pages

Edit `detail.html` for the shared page layout. The build keeps the blocks marked
`fixes` or `mods` only on their respective pages. The common styles are in
`public/styles.css`. The build prepends `detail.js` to both `library.js` and
`mods.js` so the two homepage loaders use the same section navigation, copy
button and screenshot viewer. Preview the built pages in `_site`.

### Game Mods

The homepage's Game Mods menu links to [the mod library](https://www.p1xel8ted.dev/mods/).
The account repository serves `mods/index.html` and loads `mods.html`, `mods.css`,
`mods.js` and the generated `mods.json` from this project's Pages deployment.
The game filter uses the Nexus domain, for example `/mods/?game=graveyardkeeper`.
Mod links include the game domain because Nexus mod numbers are unique only within a game.

Each build queries the public Nexus GraphQL API for p1xel8ted's uploads in creation order,
checks the uploader and keeps published, non-adult listings. No personal key is needed.
The five largest categories appear in the dropdown. Steam background IDs come from
`games.json` and domain mappings in `project-sources.json`. New games default to the Graveyard Keeper banner.
Downloads, galleries and logs stay on Nexus.

When a GitHub fix is also on Nexus, set `"nexusMod": "moonlighter/29"` in its
`games.json` entry, using the exact Nexus domain and mod ID for that fix.
While the fix has active GitHub packages, Game Mods omits that listing from
cards, search, filters and menu counts. Other mods for the same game stay
visible. Keep Nexus-only downloads such as Show Me Moar under `external`.
The full public index still supplies direct mod links, requirements and the
overall Nexus download total. Older game filters with only an ultrawide fix
open its collection page. Direct mod links keep their Nexus-specific instructions.

For the full descriptions, pass `--descriptions <checkout>` to the build command.
The collection workflow checks out the description repository's main branch with
the read-only `MOD_DESCRIPTIONS_READ_KEY` deploy key on each build. This includes
the six-hour refresh. Run the workflow manually for an earlier refresh.

The build matches the game domain, mod ID and UID against current public listings.
It takes the summary from `mod.json` and renders the corresponding Markdown below
the README title. Only the summary and sanitised body are published. Each detail
page requests its own file in `descriptions/<domain>/<id>.json`. Listings without
a matching README still link to Nexus. No credentials are sent to the browser.

If Nexus is unavailable the build warns and tries the last deployed index, without
publishing private content against stale data. If neither
source works, the profile link remains available. Run the collection workflow again
to refresh the catalogue or wait for the scheduled build.

### Game pages

Each game has a shareable URL such as [LIVE A LIVE](https://www.p1xel8ted.dev/#game/LiveALive).
The part after `#game/` defaults to the release tag. Set a unique, stable `page`
in `games.json` for games sharing a tag. **Copy link** copies the game URL.
The contents list also links to individual sections such as
[Installation](https://www.p1xel8ted.dev/#game/LiveALive/installation).

The build uses GitHub's rendered release descriptions. It keeps the supported
formatting and links and uses permanent public image URLs from the Markdown.
Only the selected game's notes and downloads load when a visitor opens a game.
The newest verified `01.` package sets the update date. Retired games show
the retirement reason and omit the download buttons. For a release hosted on
Nexus Mods, set `external` to its public mod URL.

Older versions lists uploaded `999.` ZIP and 7z packages by upload date, newest first.
Only active, single-game GitHub releases with current downloads qualify. The
installation guide and version checks continue to use the current packages.

Editing a release requests a fresh build from main. A refresh also runs every six
hours and can be triggered with `gh workflow run collection.yml --ref main`.

### Reactions

Library cards show nonzero reaction totals below the date. One request for
the whole library adds on-site totals to the GitHub counts from the Pages build.
Open a game to react or focus a button to see the breakdown. Signed-in game
pages read the current GitHub counts and update the corresponding card.

Guests can toggle each emoji once per browser per game. Clearing site data
loses the local selection. While signed in, the same buttons add or remove
**public GitHub reactions under the visitor’s username**. One tap writes to
one service only. Guest reactions stay separate from signed-in reactions.
A local file preview without the Worker shows the GitHub counts only.

### Optional sign-in

The [GitHub App](https://github.com/apps/p1xel8ted-ultrawide-collection)
provides identity for saved games, follows, request tracking and votes.
The account button opens the sign-in notice or the signed-in account panel.
Followed games show an update there when a newer package is published.
Opening that game marks the update as seen. The panel also shows the status
of requests submitted while signed in, including pending requests.

Guest saves and votes stay in the browser. They reappear on sign-out.
The site remembers GitHub sign-in for 30 days in this browser. Signing out
clears the session across the library, Game Mods and the owner dashboard.
Browsers that block the session cookie can still use a temporary tab login.
The site renews GitHub access for release reactions when possible. Account saves
and follows persist across sessions. See [Worker setup](worker/README.md#github-sign-in)
for the callback and credentials.

### Game requests

The [Requests tab](https://www.p1xel8ted.dev/#requests) combines approved
[on-site requests](worker/README.md) and open GitHub issues. Use the Worker
dashboard for on-site requests. The game name, status and total votes are public
after approval. The store link, resolution, anti-cheat answer, problem and
existing fixes are for moderators. Each submission starts with the submitter’s vote.

The GitHub form remains available if the Worker is offline. GitHub reports
are public. The list includes open issues labelled
`request`. The [game request form](../.github/ISSUE_TEMPLATE/game-request.yml)
applies that label. Keep the game name in the issue title after `[Game request]`.
The site shows the title without the prefix. Correct the title on GitHub if needed.

Add `planned`, `in progress` or `declined` to show a decision. The existing
`wontfix` and `unable to fix` labels also show as declined. Close the issue or
remove `request` to take it off the list.

For GitHub requests, the build writes only the game name, issue number, status and thumbs-up count
to `requests.json`. Only reactions on the original issue count. Older issues win
ties. Changes to requests trigger a rebuild. Votes update on the next build,
including the scheduled refresh every six hours.

For a local preview of requests, run `python -m http.server 8000 --bind 127.0.0.1 --directory website/_site`
and open [the local Requests tab](http://127.0.0.1:8000/#requests).
Opening the HTML directly may block loading JSON. If the list is unavailable,
the tab links to GitHub instead.

### Header backgrounds

The first `sync` for a new Steam game checks `library_hero.jpg` using the app ID
from the release header or `--steam`. If Pillow can decode a wide, high-resolution
JPEG, sync saves `"hero": true` in [games.json](games.json). A missing or unsuitable
image, a network error or missing Pillow skips the background and prints a warning.
The game and its cover still appear in the library.

Check the crop on desktop and mobile. Set `"hero": false` to exclude a background,
or `true` to add one later. Updates and repacks preserve that choice. Pages builds
use the catalog without fetching artwork or requiring Pillow.

The page picks a random background on each load and skips retired games. The
arrows follow catalog order. When local storage is available, `uwf-last-hero`
remembers the last image shown so the next visit starts with a different one.

### Download history

The README badges and the library use the same total for each release tag.
[downloads.json](downloads.json) preserves downloads when GitHub files are removed.
`prior` holds the count from earlier cleanups. Sea of Stars had only a rounded
2.1k on record, so its total carries an `approximate` flag.

For an approved cleanup, back up each archive and record its GitHub asset ID and
download count in the tag's `assets` object. Keep earlier entries. The build uses
GitHub's count while the ID is live and the saved count once it disappears.
Renaming a file to `999.` leaves its ID live. A routine release needs no changes
to this file. The release's Pre-Cleanup badge shows the sum for removed files
only. The adjacent live badge counts the files still on GitHub.

### My other projects

Pin, unpin or reorder repositories on [the GitHub profile](https://github.com/p1xel8ted).
Each site build reads the public repository pins in profile order, skips this collection
and writes the links into the published HTML. Changes appear on the next build.
Run the workflow manually to refresh sooner. No profile edits or extra credentials
are needed during releases.

Edit a repository's description in its GitHub About section. The sidebar uses that
text for every pin and omits it when blank. Only display names and icons can be
customised in [projects.py](projects.py). New pins use the repository name and a
folder icon. An empty or failed lookup hides just the pinned projects. A failed
lookup logs a workflow warning.

### Find me elsewhere

The profile links in [index.html](public/index.html) stay available even when
no GitHub projects are pinned. The Nexus Mods link
opens the Mods tab of the author profile. The Linktree, Ko-fi, Patreon and
GitHub Sponsors icons come from [Simple Icons](https://github.com/simple-icons/simple-icons).
All profile icons are served from [assets/profiles](public/assets/profiles).

### Release checks

If a release edit arrives during upload, the workflow waits for the catalog push by
skipping the early deployment. An unexpected tag or changed package set fails a
regular build and leaves the last deployment intact. Reconcile the specific release
and rerun sync with its verified evidence. If only deployment failed, rerun the
workflow without repeating any release writes.

## Personal updates

Signed-in users can open My updates from the header bell or account menu. Each saved or followed listing appears once, ordered by its latest release or current compatibility warning. The site previews up to three changes from the latest GitHub changelog and links Nexus listings to their Logs tab. Reports are public counts for the listed version and latest observed build only.

The unread badge counts listings. Opening an entry from the feed, choosing Mark as read or using Mark all as read stores the displayed timestamp in the account. Mark all includes filtered-out listings. Removing a listing from both Saved and Following clears its read status. Existing bookmarks start at the migration date. Existing follows keep their last viewed release date.

## Owner issue inbox

Open [Maintenance → Issues](https://www.p1xel8ted.dev/UltrawideFixes/manage/#issues) to review GitHub issues, Nexus reports and player feedback. The refresh workflow reads the six project repositories and Nexus hourly. Issue events in UltrawideFixes also trigger a refresh. The dashboard Refresh button reads the latest stored snapshot. A failed import leaves the previous snapshot in place.

An importer marker from the owner or Actions bot links a Nexus report to its GitHub copy. GitHub controls the open queue for these pairs. Status differences, possible duplicates and closed entries have separate filters. Private Nexus reports omit the title and body. Player problems are grouped by listing. Mark reviewed hides that revision from Needs review and can be undone. No dashboard action changes GitHub or Nexus.

## Compatibility reports

The fix and mod detail pages show public totals for each listing, listed version and latest observed Steam build. The release date identifies listings without a version. The Steam build is public context. The site cannot identify the installed game build.

Each signed-in account can replace or withdraw its current report. Only partial and broken reports accept a private note. The GitHub link opens a separate draft without the note. The owner dashboard’s Player reports tab retains earlier counts and shows the latest 100 notes per listing. Current partial or broken reports raise the [maintenance priority](worker/README.md#review-submissions).

## Public languages and accessibility

The globe button opens language and display settings. Auto follows each browser’s preferred supported language. Guests keep their settings on this device. Signing in restores account settings or imports existing local choices for a new account. Save and Reset followed by Save sync across devices. The owner dashboard stays in English.

New personal settings should sync through the signed-in account by default. Keep guest storage separate and preserve existing account choices when a new browser signs in.

English release notes and public mod descriptions are the source. The site build reads only rendered public content. Each language has an interface dictionary in `interface/` and a cache keyed by English text in `translations/`. Correct a translation by editing the corresponding JSON value. Keep the English key intact.

The Pages build checks all nine languages after translation. Open the workflow
summary for coverage or download `translation-report` for the affected strings.
Alerts include missing labels, repeated or unreadable labels, changes to numbers,
links or technical details, and stale published text. Unused cache entries are
reported separately because they never reach the site. Run
`python website/translation_audit.py` after a local build to reproduce the report.

After the normal site build, Actions translates new text locally on the runner with [Argos models](https://github.com/argosopentech/argospm-index) pinned by SHA-256 in `models.json`. Missing translations fall back to English. Code blocks are skipped and the original is available on detail pages. To refresh the checked-in cache, run these commands from the repository root after a **complete** site build with public descriptions included.

```sh
python -m pip install -r website/translation-requirements.txt
python website/translate_site.py --seed
```

Review the resulting changes before committing. The normal deployment writes only the generated language packs and never updates Nexus.

## Published catalogue audit

The [GitHub source inventory](github-sources.md) lists projects without a matching
public Nexus entry. The [tools library](https://www.p1xel8ted.dev/tools/) groups
standalone utilities and published Vortex extensions.

[Open the latest checks](https://github.com/p1xel8ted/UltrawideFixes/actions/workflows/catalog-audit.yml).
The weekly job reads the live public registry, release details and mod descriptions.
It compares current packages with GitHub and checks download headers, cover images,
installation notes, outgoing links and pinned dependencies. Retired downloads and
intentionally disabled artwork are excluded. It never edits a release or Nexus.
The public Nexus API verifies the author's listing IDs, URLs and versions.
External Nexus links are checked directly and may block automated requests.

The Actions summary previews findings. Download the `catalogue-audit` artifact for
the complete JSON report. Errors include repeat 404/410 responses and mismatched
assets. Check review suggestions against game compatibility before upgrading a
loader. Blocked or rate-limited requests are inconclusive. Findings do not stop Pages.

Choose **Run workflow** and enable full downloads to verify archive signatures,
byte counts and available SHA-256 digests. This can increment download statistics.
The weekly job uses HEAD for release downloads. Neither mode runs downloaded code.

### Screenshot comparisons

The NieR Replicant framing slider uses the existing public before and after
PNGs from `src/NierReplicant/Patcher`, scaled to 1920 by 600 as WebP.
To add another pair, use aligned screenshots at equal dimensions and add
the page ID and aspect ratio in `compareFraming`. Keep the two files in
`website/public/assets/comparisons` as `PAGE-before.webp` and `PAGE-after.webp`.

### Keyboard and narrow-screen checks

Run these after changing navigation, dialogs or project layouts. Check at 320 and
1366 CSS pixels with a keyboard, then repeat on a touch device when available.

- Tab from the skip link through the header, filters and project actions. Check
  visible focus, normal tab order and no page-wide horizontal scrolling.
- Open language settings, sign-in and both installation guides with Enter. Tab
  inside each dialog, press Escape and check focus returns to the opener.
- Check the libraries, saved views, collections, requests, roadmap, game hubs,
  search, tools, updates, API guide and management sign-in. Run axe WCAG A/AA
  checks on each view and on the open dialogs.
- In UIScales, verify the game link is underlined and the installation path
  wraps. In Nine Sols, check the inline 7-Zip link in the guide. In Neon Inferno,
  open Older versions by keyboard and tab to the archive download.

### Optional catalogue search counts

Language and accessibility settings include a browser-specific opt-in, off by
default. Global Privacy Control and Do Not Track disable it. After 1.5 seconds
without further input in the main fix or mod catalogue, an opted-in browser sends
the interface language and a boolean for zero matches. It omits credentials and
the referrer. No search text, Steam library, account or visitor identifiers are
included in this event. The endpoint stores daily totals by language, pruned by
the daily job after 30 days. The owner digest shows the last 7 or 30 UTC days
including today. These are approximate counts of searches, not unique people.
Saved views, requests, Steam matching and game hub searches are excluded.

### Browser notifications

Signed-in players can opt in from My updates on a supported browser. The
permission and last notified timestamp stay in that browser, separately for
each login. The site checks the feed every 15 minutes while open and when the
tab becomes visible. Browser background throttling can delay checks. Alerts
cover new unread updates for followed projects, omit project names and open
My updates when clicked. Enabling alerts skips the existing backlog.
