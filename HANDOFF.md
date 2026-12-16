# PORTADAW 414 MKII (BRANELECTRO): project handoff

Read this first, then `CLAUDE.md` (standing rules, including how approved updates are published). It is written so that a model (or person) with no memory of the
original chat can continue the work. Last updated 2026-12-15.

Project folder: `Portastudio DAW` (wherever the owner keeps it).
The project was first built in `Portastudio DAW (2)`, and the owner's messages
below use that name. It has since moved here, so their instruction to ignore
`Portastudio DAW` no longer applies.

---

## 1. The original request, word for word

~~~~text
I want you to create a Digital Audio Workstation app that will run on Linux (fedora specifically but ideally would run on all linux distros). I want it to be based on the Tascam Portastudio 414 cassette multitrack recorder. I want all of the knobs, sliders, and switches to do exactly what they are supposed to do on the original unit, so you will have to do some research and see as much information as you can find on the values and everything of the potentiometers and everything used. I want it to be a 1:1 re-creation of the original hardware unit, but all of it put into a digital audio workstation that will function similarly. furthermore, sound-wise I want it to sound exactly like a cassette mulitrack recorder when the audio is processed. Make it sound exactly like a cassette. Also, the inputs, give them the exact sound that the preamps on the original portastudio would have. Make the eq have the same values as the original and function identically. so when it's all done, the workflow would be identical to the actual hardware unit, from the input (find a clever way to integrate the audio unit channel selection so that any audio interface can connect an easily route to the tracks on the daw). Make it maximum 4 tracks simultaneous recording, or however many the 414 would allow. Any other features like bounce or bus tracks, make them function identically too. I have started a folder in my documents folder called "portastudio daw (2)" ignore the other folder labeled "Portastudio DAW" and have placed an image in there for a gui reference, feel free to build the daw in that folder. please ask for any clarification if needed. Also, can we make the eject button the way that you export the finished stereo track?
~~~~

## 2. Later messages from the owner, word for word

~~~~text
run the app so I can try it out
~~~~

~~~~text
I think it looks phenomenal. Can you create a document of some sort in the project folder that summarizes this whole chat as well as the scope of the project, including my original prompt word for word, so that if I want to make changes at any point I can simply point any model to the document and it will know exactly where to pick up from?
~~~~

~~~~text
yes, set up git
~~~~

~~~~text
yes, update the paths and commit
~~~~

~~~~text
when I run the app, it doesn't seem like record functions properly. I assume it's supposed to be like press record, then it goes into standby, then press play and it starts recording, however when I press record it goes into standby and when i press play it just starts playing and record becomes disengaged. check and make sure it's functioning properly. Also, how do I record-enable tracks? I can't figure it out
~~~~

~~~~text
yes, add the "No track armed" message and then launch the app
~~~~

~~~~text
it seems right. could you create an operational manual in a pdf document for how to use the plugin and make it look like an old portastudio manual just for fun, but I also want it to cover everything the original manual covers so that people will know exactly how to use the app
~~~~

~~~~text
it looks great. Let's go through and adjust the branding a bit to separate it from the original unit. Update the manual as well as the app itself. Change "TASCAM" to "BRANELECTRO" and change all of the Portastudio information to say "PORTADAW 414 MKII" and the version number of the app right after that. Make the version number automatically update with each new update of the app.
~~~~

~~~~text
you don't need to add the version number to the manual, it can just be updated as a whole if there are major updates ever to the app, otherwise the manual can stay as is
~~~~

~~~~text
[photo of the 414 MkII] instead can we make it all uppercase in PORTADAW just like the original, and can we sort of copy the typeface of the original in this photo?
~~~~

~~~~text
I think I like how the text in the manual looked better before, can you change the typeface and style back to the way it was before but keep the new text
~~~~

~~~~text
can we include instructions on how to install the app in the beginning of the manual
~~~~

~~~~text
I think I'm fine with the current branding, it is different enough and since it will be free  I'm not too worried about it being taken down. Even so, we can change it then if that happens. go ahead and change DBX to BDX. I will set up a github repo and I will send you the info when I have it
~~~~

~~~~text
ok so I think I would like to release this app to the public. How best should we do this? I want to make it as easy to download and install as possible. what about a simple shell command that can download the app and create an icon in the app library of the machine so that it appears just like any other app? Is that possible? Do we need to create a github account?
~~~~

~~~~text
why is my gmail account included? Where did that come from?
~~~~

~~~~text
rewrite the history to use branai@localhost
~~~~

~~~~text
yes, remove the photo from the history too
~~~~

~~~~text
yes, trim the personal details in HANDOFF.md
~~~~

~~~~text
yes, scrub the history
~~~~

~~~~text
can you change the "bdx" under the tape deck to be in lower case and sort of have the same style as the dbx logo on that photo that I sent earlier?
~~~~

~~~~text
ok make it slightly smaller, make the "noise reduction..." part slightly bigger, and make it lower so that the bottom of the letters line up with the bottom of the bdx logo
~~~~

~~~~text
is everything necessary updated in the project folder so that i can easily handoff to another model?
~~~~

~~~~text
use GPL-3.0
~~~~

~~~~text
let's design the app icon, the little icon to appear in the apps collection on the pc. I'm thinking a little cassette tape with the red, orange, yellow, and blue from the manual on the same off-white background
~~~~

~~~~text
what if instead of a cassette we try to do a super simplistic rendition of the portastudio 414 mkii? just like 4 tracks and the cassette spot would be enough to sell the look, is it too small for that?
~~~~

~~~~text
make the recorder bigger and chunkier
~~~~

~~~~text
I'm almost thinking make the portastudio itself all one color and have the colored stripes from the manual in the background, unless you think that would be too busy
~~~~

~~~~text
I think I made a mistake at some point, prev6 is the one we should go with (prev6 = recorder at 80% size on off-white, four thin stripes of 9 units behind it; now packaging/portadaw414.svg)
~~~~

~~~~text
how difficult will it be to make mac and windows versions? Will I just have to load claude code onto a mac and a windows pc?
~~~~

~~~~text
yes, add it to the plan in HANDOFF.md
~~~~

~~~~text
so for the github repo, if I plan to make other variations of this idea, maybe with 8 tracks someday, should I make one repo called "portadaw" and store all the versions in there, or should I make a different repo for each app, like "portadaw414" and "portadaw424" or something like that?
~~~~

~~~~text
yes, add the one-repo plan to HANDOFF.md and please walk me through the rest of the configuration for the github repo, what I need to enter
~~~~

~~~~text
ok I set up the gh thing, what else do you need? The github repo is https://github.com/branelectro/portadaw
~~~~

~~~~text
yes, remove the old manual and upload it
~~~~

~~~~text
yes, start on the installer
~~~~

~~~~text
test the installer
~~~~

~~~~text
I'm curious if it's possible to make this daw browser based instead of something that you download and install?
~~~~

~~~~text
yes please, add it to the handoff but don't start the test, I'd like to hand this off to a new chat to start fresh
~~~~

~~~~text
ok so I'd like to create a browser based version that can run entirely in the browser. I believe the handoff should reflect this, but let me know if you need more information. Basically I'd just like to not have to download and install the app and just be able to run it directly in the browser
~~~~

~~~~text
So there are currently two versions of the app, a linux-only downloadable version and a browser based version. I would like to create a landing page for both of these, that looks simple but professional like an app would typcially have. I want it to land where you can choose which version, linux or browser, and then it will take you either to the download page for the linux version that also includes the manual and a readme with all of the install instructions separately from the manual as well. If they select the browser version, just take them to the app directly, but let's include a little link somewhere on the page to open the browser version manual pdf in a new tab. let me know if you need access to the github or anything, and my domain I purchased for this project is portadaw.app
~~~~

~~~~text
also please include a link somwehere to my buymeacoffee if anyone wants to donate since this is a free project - buymeacoffee.com/branasaurus
~~~~

~~~~text
I love it, but how it reads now it looks like branelectro is part of the app name. I only want Branelectro reflected on the website as the app maker, but I want PORTADAW 414 MKII to live on it's own and it be the main focus of the page. Also, eventually I will have a separate Branelectro page but for now it does not exist
~~~~

~~~~text
and on the browser download section, where it says browser version manual, can you instead make it look a bit more clickable with some little manual type icon and just say Download The Manual
~~~~

~~~~text
update the handoff with the landing page, can you also make a rule in the project folder so that any model will know that after every official approved update of the app, a new version gets pushed out to the github and to the website so that it is always on the most current version?
~~~~

~~~~text
portadaw.app is a site that I own, and we have been building this site together in another session. Can you do a comprehensive security check of the website and check for obvious vulnerabilities as this site will be available live?
~~~~

~~~~text
add the CSP meta tags and the createElement fix, also where do I update those 2fa settings in github?
~~~~

~~~~text
how can I now make this findable? Should I post it somewhere? Is there a way to make it show up in google searches?
~~~~

~~~~text
yes, add the SEO tags and sitemap, then push it all
~~~~

~~~~text
can you double check the download version for any and all personal information that might lead back to me?
~~~~

~~~~text
in the google search additions, where do I add the txt to my dns settings?
~~~~

~~~~text
tag and release v1.0.13
~~~~

~~~~text
yes, add the v1.0.13 line to the handoff
~~~~

~~~~text
regenerate the PDFs with UTC dates
~~~~

~~~~text
check whois privacy on portadaw.app
~~~~

~~~~text
add a CAA record suggestion to the handoff
~~~~

~~~~text
check whether the Google Search Console verification worked
~~~~

~~~~text
submit the sitemap and request indexing
~~~~

~~~~text
Invalid sitemap address
Please enter a valid path to a sitemap in your site. I got that when trying to add sitemap.xml
~~~~

~~~~text
ok done with all the indexing steps
~~~~

~~~~text
add the Search Console line to the handoff, also can you make sure that search terms like "tascam" and "portastudio" turn up my page as well
~~~~

~~~~text
rather than you writing my drafts, can you just give me a list of places to upload this to in a document or something that I can view at my leisure?
~~~~

~~~~text
The preamps on the old portastudios are pretty well known and sort of beloved in a lo-fi sense, can you make sure that they react exactly like the preamps on the original unit? When they're pushed for instance they distort or color the sound in the same way?
~~~~

~~~~text
pull the NJM2068 datasheet swing curves and model the clipping from those, in the future I may acquire an actual unit but for now we need to go off of anything we can source factually
~~~~

~~~~text
yes please
~~~~

~~~~text
can you launch it so I can test it
~~~~

~~~~text
publish it
~~~~

~~~~text
also on the website, I noticed the example image shows the version number, instead of having to update this every time you can remove it from the image itself so that it can remain a static image until any major gui changes occur. Just make the image say "portadaw 414mkII" and the actual app can show the version number
~~~~

~~~~text
close the app window
~~~~

~~~~text
add the NJM4565 stages to the handoff next steps
~~~~

~~~~text
pull the NJM4565 lighter-load datasheet figure
~~~~

~~~~text
what do you think? I'd like to keep it as circuit accurate as possible, but I don't want to mess anything up
~~~~

~~~~text
apply it locally and launch it so I can try it
~~~~

~~~~text
i accidentally closed it please run it again
~~~~

~~~~text
I think it works, I'm not too familiar with the unit itself but it sounds good to me
~~~~

~~~~text
publish it. also can we add a small disclaimer on the website that the browser version will have latency on monitoring, use the linux version for zero latency or something like that?
~~~~

~~~~text
yes close it. So everything is uploaded and good to go now?
~~~~

~~~~text
write the Bing Webmaster Tools steps into the handoff
~~~~

~~~~text
everything else is confirmed security wise
~~~~

~~~~text
go ahead and continue
~~~~

~~~~text
give me the steps for the missing items
~~~~

~~~~text
what does protect main mean?
~~~~

~~~~text
I added the ruleset, can you re-check it?
~~~~

~~~~text
I believe I did everything, check
~~~~

~~~~text
I already did bing can you check
~~~~

~~~~text
it's not listed in sitemaps
~~~~

~~~~text
yes, add the Bing note to the handoff
~~~~

~~~~text
I submitted the sitemap in Bing
~~~~

~~~~text
add the sitemap submission to the handoff
~~~~

~~~~text
can you make sure everything is updated in the handoff to continue with another model from here directly
~~~~

~~~~text
read the current HANDOFF.md and get up to speed on the project
~~~~

~~~~text
I know it's not on the original, but on the top of the gui next to the patch bay button theres an open dead space before it says "rear panel - click any jack to patch it" I was thinking we could add a little button like some electronic devices have where you would stick like a paper clip in to "factory reset" the device, if you want to just start over completely from scratch and wipe all the memory you can just click that little button
~~~~

~~~~text
if the app is running can you close it please
~~~~

~~~~text
i see the microphone icon in my top bar, what is running?
~~~~

~~~~text
launch the linux app so I can try the reset
~~~~

~~~~text
publish it
~~~~

---

## 3. Where things stand

**Current state (end of the Dec 2026 session; re-check anything that may have moved):**
* **Factory reset pinhole (published as v1.0.17, Dec 2026, approved by the owner).**
  A "RESET" hole on the rear strip, left of PATCH BAY, in both versions (`factoryReset` in
  `src/gui.cpp` and `web/app.js`). After a confirmation it restores every control, the setup
  and the patching, and inserts a blank C-60. **Saved tapes are kept (owner's choice).**
  The browser version does it by clearing its settings and reloading. Website panel pictures
  were redrawn to show it.
* Everything is published; at the time of writing the working tree was clean and local
  `main` equalled `origin/main`. Check with `git status -sb`, `./version.sh` and
  `gh release list --limit 1`. Latest Linux release then: **v1.0.17**. The version is
  automatic (`./version.sh`, see section 4), so it rises with each commit that touches
  `src/`, `packaging/`, `Makefile` or `VERSION`.
* Live: <https://portadaw.app> (landing), `/app/` (browser version), `/linux/` (download
  page). Repo: <https://github.com/branelectro/portadaw> (public, GPL-3.0). `gh` is logged
  in as `branelectro`. Push with
  `git -c credential.helper='!gh auth git-credential' push origin main`.
* Two products from one engine: the Linux app (`src/`, GTK + JACK) and the browser app
  (`web/`, the same engine compiled to WebAssembly). `CLAUDE.md` is the standing rulebook
  (what to run before publishing, how to publish, privacy rules). Read it first.
* Before publishing run `make test`, `node web/test_wasm.mjs`, `node web/test_loopback.mjs`
  (needs `sh web/build.sh`, which uses podman/docker) and, if the browser version changed,
  `web/test_browser.mjs` (needs `playwright-core`: `npm i playwright-core` in a scratch
  folder, then `NODE_PATH=<that>/node_modules CHROMIUM=/usr/bin/chromium-browser node
  web/test_browser.mjs`). The Linux app needs dev packages that are not installed here:
  use the no-root recipe in section 6.
* **Known flake:** the Pages deploy sometimes fails with "No artifacts named github-pages
  were found" although nothing is wrong. Start a fresh run with `gh workflow run pages.yml`
  (wait a minute and repeat if it fails again); do not re-run the failed job. It took three
  tries once.
* Owner-side items are all reported done (2FA, WHOIS privacy, auto-renew, Search Console,
  Bing). Verified by Claude from outside: branch ruleset, CAA record, Dependabot, TXT
  record, certificate. What remains is promotion: the owner has a doc of places to post,
  titled "Where to share PORTADAW 414 MKII", in their Claude Docs (private, so no link is
  kept in this public file), and wanted a list, not drafts.
* Nothing is waiting on the owner for a decision. Do not publish anything the owner has not
  approved (they test the Linux app themselves first; launch it for them when asked).

* The owner reported that recording did not work: every RECORD FUNCTION switch
  was on SAFE, so RECORD + PLAY only played (correct per the manual). A
  "No track armed" note was added at their request. A real take on their
  interface is still unconfirmed.
* The app is built and runs. After the first delivery the owner ran it and said
  it "looks phenomenal".
* **Not yet confirmed by anyone:** how it compares with a real 414 (nobody has one to
  compare against), and overdub timing on the real interface. The owner tried the
  preamp and mix-stage clipping changes in the Linux app (Dec 2026) and said it
  "sounds good". Ask before assuming anything else is fine.
* Engine tests and the off-screen UI test passed on the last change to the code.
* The project is a git repository (branch `main`, remote `origin` on GitHub, protected
  by a ruleset that blocks deletion and force pushes). Commit each finished change once
  the tests pass. Publishing approved updates is a standing rule: see `CLAUDE.md` (push to
  GitHub, redeploy the site, tag a Linux release). `build/` and `docs/reference/` are
  deliberately ignored; `web/portadaw.wasm`, `web/version.js` and `web/manual.pdf` are
  build outputs.
* **Security hardening (Dec 2026):** every page has a Content-Security-Policy `<meta>`
  tag (GitHub Pages cannot set headers). The app allows only its own files plus
  `wasm-unsafe-eval` and inline styles; the landing pages allow only their own
  files, so no inline scripts: the Linux page's Copy-button script lives in
  `landing/linux/copy.js`. Anything new that loads from another site, or uses an
  inline `<script>`, needs the policy changed. Device lists in the patch bay are
  built with `setOptions()` (DOM calls), never `innerHTML`.
* **Findability (Dec 2026):** landing pages carry canonical, Open Graph, Twitter card
  tags (preview image `landing/share.png`, 1200x630, the whole panel on the dark
  background) and JSON-LD `SoftwareApplication` data on the home page;
  `landing/sitemap.xml` and `landing/robots.txt` are copied to the site root by
  `pages.yml`. New public pages must be added to the sitemap.
  **Done by the owner (Dec 2026):** Google Search Console Domain property verified
  (TXT record in Porkbun DNS; keep it), sitemap `https://portadaw.app/sitemap.xml`
  submitted (a Domain property needs the full URL), indexing requested. Bing: the
  owner says it is done (Dec 2026); Claude cannot see Bing's dashboard. No Bing
  verification record, meta tag or BingSiteAuth.xml exists on the site, which fits the
  Google Search Console import route (no new record needed). Steps kept below.
  **Bing sitemap (Dec 2026):** the Search Console import did not bring the sitemap over
  (Bing's Sitemaps page was empty), so it has to be submitted by hand: Bing Webmaster
  Tools, Sitemaps, Submit sitemap, `https://portadaw.app/sitemap.xml` (full URL). Claude
  checked that nothing on the site blocks it: with a bingbot user agent the sitemap and
  `robots.txt` return 200 and `robots.txt` names the sitemap. Status may stay "Pending"
  for a day or two; if it says it cannot be fetched after that, look at the exact message.
  **The owner reports it submitted `https://portadaw.app/sitemap.xml` in Bing (Dec 2026).**
  Claude cannot see the dashboard, so that rests on the owner's word; the thing to
  look for is status Success with 3 discovered URLs after a few days.
* **Bing Webmaster Tools (owner reports done; also feeds DuckDuckGo and others).** Steps
  kept in case it has to be redone. The menu names may have changed, so go by the intent:
  1. Open <https://www.bing.com/webmasters> and sign in with a Microsoft, Google or
     Facebook account.
  2. Easiest route: choose **Import** (from Google Search Console), allow access, pick
     the `portadaw.app` property and import it. Bing then treats the site as verified
     and brings the sitemap with it.
  3. If importing is not offered: **Add a site** with `https://portadaw.app`, and verify
     with a DNS record. Bing gives a CNAME (or TXT) record; add it at Porkbun under DNS
     Records for `portadaw.app`, then click Verify. Do not touch the existing A, AAAA,
     CNAME and Google TXT records. A meta-tag verification also works if it is added to
     `landing/index.html` (the page CSP does not block a meta tag), but DNS keeps the
     page clean.
  4. Under **Sitemaps**, make sure `https://portadaw.app/sitemap.xml` is listed; submit it
     if not (full URL).
  5. Optional: use **URL Submission** for `https://portadaw.app/`, `/app/` and `/linux/`.
  6. Check back after a few days: Sitemaps should show success and Search Performance
     starts filling in over the following weeks. Keep the verification record in DNS.
* **Searches for "Tascam" / "Portastudio":** the home page has a visible "A software
  Portastudio" section saying the app is an independent tribute modelled on the
  TASCAM Portastudio 414 MKII, with a trademark note, and the meta description says
  the same. Keep it truthful and visible: no hidden text, no keyword lists, never
  imply it is made or endorsed by TASCAM. Ranking for those brand names is not
  guaranteed (the brand's own pages and big sites dominate); the exact product name
  and long phrases such as "free software portastudio" are the realistic targets.
* **Linux releases:** v1.0.13 (CSP and SEO changes) and later were published in Dec 2026
  (see the current state block above for the latest). The v1.0.13 tarball was searched for the owner's name, username,
  email and home path and is clean; it is built on a GitHub runner, so files are
  owned by `runner`. DNS is hosted at Porkbun (the Search Console TXT record goes
  there). Before this, the latest release had fallen behind at v1.0.9, so tag a
  release whenever `src/`, `packaging/`, `Makefile` or `VERSION` change.
* **Preamp clipping (Dec 2026, published in Linux v1.0.15 and the site; the owner tried it before approving):**
  the MIC/LINE preamp now clips asymmetrically (+3.8 V / -3.0 V) from the NJM2068
  datasheet's swing curve at the 414's 9 V supply, instead of a generic symmetric
  3.5 V, and the NJM4565 stages (EQ, buses, master, effects, monitor copies) clip at
  +3.9 V / -3.2 V, the datasheet's RL = 400 ohm graph (+3.2 / -2.6) corrected to a light load (an estimate; v1.0.15 shipped the uncorrected 3.2 / 2.6, v1.0.16 onwards the corrected
  values). Evidence and what is
  still assumed (knee shape, the 400 ohm load, tape amps, guitar input, LA6515
  headphone amp) are in `docs/MODEL.md`, "Preamp clipping". The owner wants the model to
  follow only factually sourced data until they can measure a real unit.
* **Latency note on the landing page:** the Browser version card says browsers add audio
  delay and points to the Linux version for the lowest latency. Do not promise "zero"
  latency: the browser round trip was measured at about 100 ms on the owner's machine,
  and the Linux version still has the interface's own delay.
* **Website images carry no version number.** `landing/panel.png` is rendered with
  `./build/portadaw414 --screenshot landing/panel.png --no-version` (use a throwaway
  `HOME`), and `landing/share.png` is that panel letterboxed on #10141a at 1200x630.
  The image only needs redoing after a real GUI change; the app itself still shows its
  version in the wordmark and title bar.
* **Rebuilding the manuals:** run `TZ=UTC python3 docs/manual/make_manual.py` (and with
  `--browser`, then copy that PDF to `web/manual.pdf`). ReportLab stamps the local
  timezone into the PDF dates, which hints at the owner's location; UTC does not.
* **CAA DNS record (done; verified Dec 2026)** at Porkbun, DNS Records for
  `portadaw.app`: type CAA, host blank (root), flag `0`, tag `issue`, value
  `letsencrypt.org`. It limits which certificate authorities may issue certificates
  for the domain; GitHub Pages uses Let's Encrypt, so the site is unaffected. Check
  it with `dig +short CAA portadaw.app`, and afterwards confirm the HTTPS
  certificate still renews (Settings, Pages in the repo shows its state). Other
  owner-side items: Porkbun WHOIS privacy and auto-renew (domain expires
  2027-12-15), and 2FA on GitHub and Porkbun.
  **Security status (Dec 2026):** the owner said the security items are confirmed. Claude
  cannot see account settings, so 2FA, WHOIS privacy and auto-renew rest on the owner's
  word (the public registry record does show no registrant data). Checked from outside
  and verified (Dec 2026): a branch ruleset "protect main" (active, default branch, blocks deletion and force pushes,
  no bypass list, no pull-request requirement so normal pushes work); check with
  `gh api repos/branelectro/portadaw/rulesets`. Also in place: a CAA record
  `0 issue "letsencrypt.org"` at Porkbun (`dig +short CAA portadaw.app`; the HTTPS
  certificate is Let's Encrypt and valid to 2027-03-15, so if it ever fails to renew
  look at this record first), and Dependabot alerts and security updates enabled.

## 4. Scope

A Linux DAW (Fedora first, any distro ideally) that is a 1:1 software version of
the Tascam Portastudio 414 cassette 4-track:

| Requirement (from the prompt) | How it is met |
|---|---|
| Every knob, slider, switch does what the hardware does | All panel controls are live; see `src/engine.cpp` |
| Researched values | Factory service manual schematics; see `docs/MODEL.md` |
| Sounds like a cassette multitrack | Tape, dbx, wow/flutter, noise model in `src/tape.*` |
| Original preamp sound on inputs | Circuit model of MIC/LINE, XLR, GUITAR stages |
| EQ same values and behaviour | Actual EQ network solved by nodal analysis |
| Same workflow, bounce, buses | Record function, tape cue, ping-pong, punch-in, zero return |
| Any audio interface routes to tracks | Every jack is a JACK/PipeWire port; click a jack to patch |
| Max simultaneous tracks as on the 414 | 4 (direct recording) |
| Eject exports the stereo track | EJECT key: whole-tape render or last playback pass |
| GUI from the reference image | the owner's reference photo (local only, git-ignored); drawn in Cairo |

### Decisions made by the assistant (the owner did not choose these)

Change any of them if the owner asks.

* Modelled the **414 MkII**, because the photo is one. The original 414 lacks the
  XLR and guitar inputs.
* **EQ follows the schematic** (about +/-13 dB at 100 Hz, +/-14 dB at 10 kHz),
  not the spec sheet's "+/-10 dB". The owner was told and offered a limit; no
  answer yet.
* **EJECT key added** next to PAUSE (the hardware has none).
* A **rear-panel strip** was added above the photo's layout for POWER, XLR,
  GUITAR IN + TRIM and PATCH BAY.
* Fast wind runs at the real speed (115 s for a C-60). Default tape is C-60.
* No phantom power, no built-in effects (the sends are audio ports).
* Branding (owner's request): maker "BRANELECTRO", product "PORTADAW 414 MKII",
  version after the name on the panel, window title and app menu. The manual
  carries no version number and does not name the original maker. Developer docs
  (this file, `docs/MODEL.md`) still name the Tascam unit that was modelled.
* Version is `./version.sh`: `VERSION` file + count of commits touching `src`,
  `packaging`, `Makefile`, `VERSION` (+1 while those are uncommitted). Rebuild
  after committing is not needed. Edit `VERSION` for a major update, and only
  then does the manual need a new edition (unless behaviour changes).
* Files from the old name are carried over on first run: settings copied from
  `~/.config/portastudio414`, tape folder "Portastudio Tapes" renamed.
* C++20, GTK3 + Cairo, JACK API, libsndfile.

## 5. Chat summary

1. Owner gave the request above.
2. Assistant looked at the reference photo, then found the official 414 MkII
   owner's manual and the service manual with full schematics and parts lists.
   The request invited questions; the assistant went ahead with defaults and
   reported the choices instead.
3. Wrote the circuit models, tape/dbx model, engine, export, JACK layer, panel,
   and two test programs.
4. Fixed during testing: EQ output sign; treble loss with dbx on (better tape
   interpolation, wider filters); overdub alignment ignoring PITCH; mixdown
   capture appending after a wind; a second app instance being able to overwrite
   settings.
5. Delivered, stating that the sound had not been judged by ear or compared with
   a real unit.
6. Owner asked to run it. It was launched and auto-patched to their USB audio
   interface (inputs 1-2 to MIC/LINE 1-2, PHONES to outputs).
   They were given a first-recording walkthrough.
7. Owner said it looks phenomenal and asked for this document.
8. Owner accepted the offer to set up git.
9. Later sessions (not summarised one by one here; section 2 has the owner's words): app
   renamed PORTADAW 414 MKII, Linux packaging and one-line installer, the browser version,
   the landing page and website at portadaw.app, the publish-every-approved-update rule in
   `CLAUDE.md`.
10. Dec 2026 session: security review of the site (CSP on every page, DOM-built menus, nothing
    sensitive found), privacy check of the Linux download and PDFs (UTC dates), SEO and
    findability work (sitemap, Open Graph, structured data, the "software Portastudio"
    wording), Search Console and Bing set up by the owner, a doc listing places to share
    the app, preamp and mix-stage clipping modelled from the NJM2068 and NJM4565
    datasheets (releases v1.0.13 to v1.0.16), versionless website images, a latency note
    on the Browser card, and owner-side security hardening confirmed and verified.

## 6. Build, run, test

    cd "<project folder>"
    ./build/portadaw414     # run the existing build
    make install               # add to the app menu (PREFIX=~/.local by default; `make uninstall` removes)
    ./build.sh                 # rebuild (needs the dev packages)
    make test                  # engine bench tests
    make uitest                # panel test on an off-screen display

A running copy does not pick up a rebuild: quit and relaunch it. Only one
instance runs at a time.

### Building without the dev packages

On this machine `gtk3-devel` and `pipewire-jack-audio-connection-kit-devel` were
**not installed**, and sudo needs the owner's password. If they are still
missing, either ask the owner to run the `dnf` line that `./build.sh` prints, or
unpack the headers into a temporary folder (no root needed):

```bash
T=$(mktemp -d); mkdir -p $T/rpms $T/sysroot $T/libs
dnf download --resolve --arch=x86_64 --arch=noarch --destdir $T/rpms gtk3-devel pipewire-jack-audio-connection-kit-devel
(cd $T/sysroot && for f in ../rpms/*.rpm; do rpm2cpio $f | cpio -idm --quiet; done)
for l in $T/sysroot/usr/lib64/*.so $T/sysroot/usr/lib64/pipewire-0.3/jack/*.so; do
  b=$(basename $l); real=$(ls /usr/lib64/$b.* /usr/lib64/pipewire-0.3/jack/$b.* 2>/dev/null | sort | head -1)
  [ -n "$real" ] && ln -sf $real $T/libs/$b
done
export PKG_CONFIG_LIBDIR=$T/sysroot/usr/lib64/pkgconfig:$T/sysroot/usr/share/pkgconfig:/usr/lib64/pkgconfig:/usr/share/pkgconfig
export PKG_CONFIG_SYSROOT_DIR=$T/sysroot
make all LDFLAGS=-L$T/libs      # same LDFLAGS for "make test" and "make uitest"
```

## 7. Code map

| File | Contents |
|---|---|
| `src/dsp.h` | biquads, noise, half-band 2x resampler, pot tapers, op-amp clipping |
| `src/circuits.h` | TRIM stages, XLR gain, `Equalizer` (nodal solve), pan law |
| `src/tape.h/.cpp` | `Tape` storage and file format, dbx, record/playback chains, wow/flutter, sinc read |
| `src/engine.h/.cpp` | controls, jacks, mixer, monitor, record select, transport, meters, counter, latency |
| `src/export.h/.cpp` | offline mixdown and WAV/FLAC/MP3 writing |
| `src/audio.h/.cpp` | JACK client, patching, latency query |
| `src/gui.h/.cpp` | panel drawing, mouse/keys, patch bay, tape and eject dialogs, settings, autosave |
| `src/wordmark.h` | the panel name badges as hand-built vector letters; `--logos prefix` writes them as PNGs (unused: the owner preferred the manual's own fonts) |
| `tests/test_engine.cpp` | figures from the manuals, recorder behaviour, 4-track, CPU load |
| `tests/test_ui.cpp` | includes `gui.cpp` and sends synthetic events |
| `docs/MODEL.md` | what is exact and what is approximated |
| `docs/PORTADAW 414 MKII Operation Manual.pdf` | retro-styled user manual (unofficial, original text) |
| `docs/PORTADAW 414 MKII Browser Manual.pdf` | the same manual for the browser version (own install/setup/tapes/export/care/troubleshooting/specs text) |
| `docs/manual/make_manual.py` | builds both PDFs: `python3 docs/manual/make_manual.py` (Linux) and `... --browser`; update it when behaviour changes, then rerun both. Needs the Linux build for the panel pictures. The Linux PDF must rebuild with identical text (`pdftotext`) when only browser wording changes |
| `docs/reference/` | copies of the owner's and service manuals |
| `README.md` | user guide |

### How the engine works

* Runs at 2x the interface rate (1x at 80 kHz and above). Tape is stored at
  48 kHz, 4 channels, with 1.0 = reference level ("0" on the meters).
* Signal path per channel: preamp -> INPUT switch -> fader -> EQ -> PAN, EFFECT 1,
  EFFECT 2/CUE, direct out. Buses -> master -> LINE OUT. A divided LINE OUT
  feeds the L/R record positions, so MASTER affects bus recording, not direct.
* Levels: 0 dBFS out = +6 dBV. TAPE OUT reference = -10 dBV. Record selector
  reference = -18 dBV. A -18 dBFS source arrives as -50 dBV (mic), -10 dBV
  (line) or -30 dBV (instrument).
* Overdub alignment: while recording, the write head and any TAPE-input channel
  are delayed by the interface round trip plus resampler delay.
* GUI to audio thread: controls are atomics, transport is a small command queue.
  Tape swaps go through `Audio::suspend()`.
* Panel coordinates are pixels of the reference photo scaled to 1600 px wide.

### Files the app writes

* Tapes: `~/Documents/PORTADAW Tapes/*.p414` (4-channel float WAV/RF64 with a
  metadata comment). About 46 MB per recorded minute. Saved when the transport
  stops and on quit.
* Settings and patching: `~/.config/portadaw414/settings.ini`.

These hold the owner's recordings and setup. Do not delete or overwrite them
during development. Changing the tape format or control names must stay
compatible with what is already saved.

## 8. Rules for testing on this machine

* `make uitest` uses a throwaway HOME and never auto-patches, so it records
  nothing from the owner's mic. Keep it that way.
* Do not open windows, play audio or record the mic without the owner asking.
* `--screenshot file.png` renders the panel without a display or audio:

      ./build/portadaw414 --screenshot /some/temp/panel.png

  It draws its own static version of the controls (in `runApp`), so a change to
  `onDraw` may need the same change there.

## 9. Known limits and possible next steps

Nothing here was requested; do not start on it unprompted.

* Sound is modelled to published figures, never matched to a real unit. Test
  tones and a sweep from a real 414 would allow tuning `src/tape.cpp`.
* dbx time constants and emphasis corners are estimates.
* **Clipping of the NJM4565 stages (EQ, buses, master, effects sends, monitor copies)** uses
  an estimated swing of +3.9 V / -3.2 V at +/-4.5 V. The datasheet plots swing only for
  a 400 ohm load (+3.2 V / -2.6 V), which is heavier than these stages drive.
  Possible follow-ups, all in `docs/MODEL.md`, "Preamp clipping":
  * no lighter-load figure exists in either datasheet revision (only +/-15 V data for
    other loads), so the +3.9 V / -3.2 V in the code is a derived estimate (see
    `docs/MODEL.md`); it is published in the Linux release and the site; replace it with
    a reading if one is ever found;
  * confirm from the mixer schematic (p. 26) that U152A/B are the effects buses, which
    was inferred;
  * the same treatment for the stages still on the old symmetric 3.5 V: the tape
    record and playback amps, the guitar input, the LA6515 headphone and MON OUT
    drivers (datasheets not pulled), and the DTC314TS emitter followers on the line
    and monitor outputs;
  * the knee shape of both chips is assumed, not in either datasheet;
  * if the owner gets a real unit, measure clip points and harmonics with test tones
    and replace these figures.
* Pot taper curves are assumed (15 % at centre).
* Wow and flutter has not been measured with a WRMS weighting.
* A sample-rate change while running is not handled.
* The footswitch is the F key only (no MIDI).
* The whole-tape export has no live or effect-return inputs, and uses the panel
  as currently set.
* No undo, as on tape.
* With the protect tabs out, RECORD + PLAY just plays.
* Built and tested only on Fedora 45. Other distros build from source.

## 10. Source documents

* Owner's manual: <https://cf.tascam.jp/wp-content/uploads/downloads/products/old/317/porta_414mkii_manual.pdf>
* Service manual: <https://audiopro.r-massive.com/Tascam/Tascam%20%28TEAC%29%20414%20%28mk2%29%20Service%20Manual.pdf>

Local copies are in `docs/reference/` (copyright TEAC; do not redistribute). The
service manual is scanned images, so render pages to read them, for example
`pdftoppm -r 220 -f 27 -l 27 -png docs/reference/414mkII-service-manual.pdf out`.

| Service manual PDF page | Contents |
|---|---|
| 2-4 | specifications |
| 8-10 | playback/record targets, response limits, crosstalk, noise |
| 17 | block diagram |
| 18, 22 | level diagrams |
| 19-20 | parts lists (pot types and values) |
| 26 | mixer PCB: buses, master, monitor, record select, meters |
| 27 / 28 | channels 1-2 / 3-4: preamp, EQ, pan, sends |
| 29-32, 35-36 | bottom PCB: record/playback amps, dbx, bias, transport |
| 33 | XLR and guitar input board |

## 10b. Public release notes

The owner publishes on GitHub (free, so a take-down risk is accepted; rename if it
happens). The repo is <https://github.com/branelectro/portadaw>. **It has been published
(Dec 2026): the text below is the history of how that was set up.**

Done so far: history rewritten so every commit uses `branai@localhost`; the
reference photo and personal details (home path, audio interface name) were
removed from all history (photo is local-only, git-ignored); the manual has an
install chapter; version is automatic (`./version.sh`, 1.0.7 when this was written; see section 3 for the current one).

Release packaging (written 2026-12-15; it has since run on GitHub for every release):
* `packaging/linux/build-bundle.sh` builds the download: on Ubuntu 22.04 it builds
  libsndfile 1.2.2 (the system one is too old for MP3), compiles the app, and
  uses linuxdeploy + its GTK plugin (both pinned by checksum) to collect GTK and
  other libraries into a folder, then packs `portadaw414-VERSION-linux-x86_64.tar.gz`
  (+ `.sha256`). libjack is deliberately NOT bundled (PipeWire/JACK supply it).
  `packaging/linux/AppRun` replaces linuxdeploy's AppRun symlink so the GTK hooks run.
  It is a tarball, not an AppImage, so no FUSE is needed.
* `install.sh` (also attached to each release): downloads the tarball from the
  latest release, verifies the checksum, unpacks it to `~/.local/share/portadaw414`,
  links `~/.local/bin/portadaw414`, writes the menu entry and icon, and warns if
  libjack is missing. `--uninstall` removes it. `PORTADAW_TAG` picks a version;
  `PORTADAW_BASE_URL` points it elsewhere (used for local tests with `file://`).
* `.github/workflows/release.yml`: on a pushed tag `vX.Y.Z` (must equal
  `v$(./version.sh)`) it builds on ubuntu-22.04 and creates the release with the
  tarball, checksum and install.sh; "Run workflow" only builds an artifact. The
  release is deliberately NOT marked pre-release, because GitHub's `latest`
  download URL ignores pre-releases; the notes call it a beta.
* Tested locally in a podman Ubuntu 22.04 container: the package builds, runs
  headlessly (`--screenshot`) with no GTK or libsndfile installed from the
  system, and `install.sh` installs, updates, rejects a bad checksum, reports a
  missing release, and uninstalls (throwaway HOME, `file://` base URL). The
  bundle needs only the basic desktop libraries every desktop has (libX11,
  fontconfig, freetype, harfbuzz, fribidi, xcb, wayland-client) and libjack.
  Not tested: a real GitHub release, a real audio session from the bundle, other distros.
* To release: commit, then `git tag v$(./version.sh) && git push origin main --tags`
  (ask the owner first; a release is public).
State at hand-off (2026-12-15): RELEASED. `v1.0.9` is published at
https://github.com/branelectro/portadaw/releases/tag/v1.0.9 (titled "(beta)", not
marked pre-release so the `latest` URL works). The workflow succeeded; the release
has `install.sh`, `portadaw414-linux-x86_64.tar.gz` (44 MB) and its `.sha256`. The
real command was tested from GitHub with a throwaway HOME on Fedora: it installed,
wrote the menu entry, and the installed copy rendered the panel. Not yet tested:
a clean Ubuntu/Debian/Arch machine or VM, real audio from the bundle, and the
owner's own menu. To publish a new version: commit, then
`git tag -a v$(./version.sh) -m ... && git push origin main v$(./version.sh)`.
Tools that need no setup: `gh` (logged in as `branelectro`), `podman` (Ubuntu 22.04
container test; see the build script), `inkscape` (renders the icon).
Remaining plan steps:
1. Done: license GPL-3.0.
2. Done: repo created and pushed.
3. Done as above; next is the first tagged release and a test of the real
   one-line command on a clean machine or VM.
4. Later, optionally Flathub. Its policy (as of late 2026) requires disclosing
   AI-generated material and forbids AI-written manifests/submission text, so the
   owner would write the manifest and submission themselves.

Browser version (owner asked 2026-12-15, then said in a fresh chat to go ahead: the goal is
to run the whole app in the browser with nothing to download or install).
STATUS 2026-12-15: proof of concept built and checked, in `web/`:
* `web/wasm_api.cpp`: flat C API over `ps::Engine` (also builds natively).
* `web/build.sh`: compiles engine + tape to `web/portadaw.wasm` (67 KB, standalone wasm,
  one trivial import) with the official emsdk container via podman/docker; no local
  Emscripten. The wasm is git-ignored (build it; CI should build it for Pages).
* `src/tape.cpp`: libsndfile load/save is skipped under `-DPORTADAW_WEB`; everything else
  is the unchanged engine, so the sound is the same code.
* `web/engine-host.js`: loads the wasm and mirrors the control/jack/command numbering of
  `src/engine.h` (it checks the counts at load; update it if `engine.h` enums change).
* `web/worklet.js` + `web/index.html`: AudioWorklet running the engine; one channel strip
  (mic or 440 Hz tone -> CH1 -> monitor/phones), trim/fader/master/monitor, BDX, record
  function, transport, meters (this POC page was replaced by the full panel above).
  Serve `web/` over http(s) to try it: `cd web && python3 -m http.server`, open `localhost:8000`
  in Chrome (run `./web/build.sh` first; needs podman or docker).
* Parity check: `web/parity.cpp` (native) and `web/test_wasm.mjs` (node) run the same
  record-then-playback scenario. Both print live -31.737, record -31.738, tape -30.942 dBV
  (identical to 3 decimals), and the wasm runs ~15x faster than real time in node.
  Native: `g++ -O2 -std=c++20 -DPORTADAW_WEB web/parity.cpp web/wasm_api.cpp src/engine.cpp src/tape.cpp`.
  Wasm: `./web/build.sh && node web/test_wasm.mjs`.
Findings / next steps for the port:
* DONE 2026-12-15, chunked tape store: `Tape` no longer has contiguous `data[]` arrays. It holds
  2 MB chunks per track (`kChunk` = 2^19 samples, 10.9 s) allocated on first non-silent write;
  a missing chunk is silence. Use `get/put/read/prepare/borrow` (`src/tape.h`), never raw
  pointers. Recording pre-allocates the current and next chunk (`startRecording`), so the audio
  thread rarely allocates. Writing 0 to a blank chunk allocates nothing. `changed[t][c]` marks
  chunks written since cleared, for saving only what changed. The Linux tape file format is
  unchanged. A full C-60 now costs 64 MB of wasm memory (was ~690 MB); a 3 s take on one track
  holds 2 of 83 chunks. New tests in `make test` ("Chunked tape store"); sound is bit-identical
  (parity numbers unchanged). Chunk access for JS is in `web/wasm_api.cpp` (`pd_tape_*`).
* DONE 2026-12-15, browser storage layer (`web/tape-store.js`, `web/tape-session.js`, worklet
  flush code, tape picker in `web/index.html`): tapes live in IndexedDB (key/value: a `meta`
  record with name, C-type, head position, counter zero, protect, used, plus one 2 MB record
  per written chunk of a track). IndexedDB was chosen over OPFS because it works in every
  browser; the worklet cannot reach it, so it posts changed chunks to the page, which stores
  them. While recording at most one chunk is sent every 2 s; when idle everything changed is
  sent. STOP, switching tape and reload all flush first. The last tape reopens automatically.
  Tests: `NODE_PATH=<dir with playwright-core> CHROMIUM=/usr/bin/chromium-browser node web/test_browser.mjs`
  runs the real page in headless Chromium: record 4.5 s, reload, tape reopens, plays back
  (meter 0.138 live vs 0.129 from tape), new C-90, switch tapes. All pass. (playwright-core
  was installed in the scratchpad, not in the repo; there is no package.json yet.)
  Limits: a tab closed or crashed mid-take loses at most the last ~2 s of the chunk being
  recorded; browser storage can be cleared by the user or evicted if `storage.persist()` is
  refused (the page requests it); no tape rename UI or tape-file import/export yet (needed
  so people can back up, share tapes, and for the Linux app to read them).
* DONE 2026-12-15, stereo export / EJECT (`web/export.js`, `render.js`, `wav.js`,
  `export-worker.js`, `mp3-worker.js`, capture in `worklet.js`, EJECT dialog in `index.html`):
  - "Whole tape through the mixer as set": a Web Worker with its own engine copy loads the
    saved tape from IndexedDB, plays it from the start with every record function on SAFE and
    no live inputs, and collects LINE OUT (the same job as `renderMixdown` in `src/export.cpp`,
    including its +0.5 s tail). The panel settings come from the worklet (`getControls`), so
    the live audio is not disturbed. Rendered at 48 kHz.
  - "Last playback pass": the worklet records LINE OUT while the transport is PLAY and not
    paused; a new pass starts when PLAY is pressed from another state; capped at 15 min.
    (Done in JS at block resolution, not in `Engine::capture`, which pre-allocates too much
    for wasm.)
  - Formats: WAV 24-bit, WAV 16-bit, MP3 192 kbps (lamejs 1.2.1, LGPL-3.0, vendored unmodified
    in `web/vendor/` with its licence) and the "raise peak to -1 dBFS" option. **FLAC is not
    done** (the Linux app has it); it needs an encoder (libFLAC to wasm or a small encoder).
  - Parity: `web/parity.cpp` (now linked with `src/export.cpp` + libsndfile; see the g++ line
    below) and `web/test_wasm.mjs` both give export frames 164613, L -44.737 dBFS, R -107.276
    dBFS; the WAV writer round-trips to 6e-8. `web/test_browser.mjs` clicks through the Eject
    dialog in headless Chromium and checks the downloaded last-pass WAV, whole-tape WAV 24/16
    (with normalise: peak -1.00 dBFS) and MP3 (header and size only; not decoded).
    Native parity build: `g++ -O2 -std=c++20 web/parity.cpp web/wasm_api.cpp src/engine.cpp
    src/tape.cpp src/export.cpp $(pkg-config --cflags --libs sndfile)` (no -DPORTADAW_WEB).
  - So in the browser: record on any tape (C-46/60/90), then EJECT to download the stereo mix
    of the whole tape, or of the last playback pass.
* DONE 2026-12-15, panel port (`web/panel.js`, `web/wordmarks.js`, `web/app.js`, `web/index.html`):
  the browser app now shows the full 414 MKII panel on a canvas, replacing the one-strip test
  page. `panel.js` is a 1:1 port of the Cairo drawing and input in `src/gui.cpp` (same
  coordinates, widgets, colours, knob/fader/switch/key behaviour, record latch and "No track
  armed" note, tooltips with dB readouts from wasm helpers, reels, counter, LEDs, keyboard
  shortcuts, drag/shift-fine/scroll/double-click). `wordmarks.js` ports `src/wordmark.h`.
  **Keep `panel.js`/`wordmarks.js` in step with `gui.cpp`/`wordmark.h` when the panel changes.**
  Rendered side by side with `./build/portadaw414 --screenshot` they match; the only visible
  difference is the browser's text font being slightly wider.
  - Controls: values live in the page (`panel.ctl`), pushed to the worklet, saved in
    localStorage (`portadaw.settings`) with the routing; defaults come from the engine
    (`pd_ctl_default`). POWER always starts on.
  - Audio routing replaces JACK: the worklet has a 16-channel input and 16-channel output bus.
    `setup.inMap[jack]` / `outMap[jack]` pick the bus channel for each of the 13 input and 9
    output jacks; click a jack for a menu (channel, "what is plugged in", level correction) or
    use PATCH BAY. "Power up and use my microphone / audio interface" asks for input at once;
    otherwise inputs open from the patch bay ("Use input"). Output device uses `setSinkId`
    (Chrome); PHONES L/R default to outputs 1-2. Channel counts are what the browser reports.
  - Menus: Tape (new C-46/60/90, insert saved, label, record-protect tabs, eject) and Setup
    (patch bay, overdub timing, test tone into MIC/LINE 1, zero controls, quick guide).
  - Delay (owner reported the first version "really bad"): the engine itself adds under 1 ms
    (half-band filters, 63 taps at 2x = ~0.65 ms in and out); the delay is the browser's audio
    path. Changes made: `AudioContext({latencyHint: 0})` (Chromium 159 base latency 2.7 ms vs
    10.7 ms for 'interactive'); input requested with `latency: 0`, `sampleRate` = the context's
    (no resampling), voice processing off; the output follows the input's interface by
    `groupId` (one device = one clock, no extra drift buffering; a toast says so); and
    `web/loopback.js` measures the true round trip (click out of one output channel, heard on
    one input channel: cable loopback or speaker-to-mic) inside the worklet, in frames. The
    result (stored per input|output|rate in `setup.measured`) is what `pd_latency` uses for
    overdub alignment instead of the browser's estimate, plus the user's extra offset. The
    Setup > Overdub timing dialog shows the browser's figures and runs the measurement.
    `web/test_loopback.mjs` checks the measurement against simulated delays (exact to a frame).
    MEASURED on the owner's machine (Fedora 45, Chromium 159, a 2-in/2-out USB interface, cable
    loop from output 1 to input 2, PipeWire quantum 1024): round trip about 99-116 ms, steady
    within a launch but different between launches; the browser reported ~41-49 ms output latency.
    `--audio-buffer-size=128` on Chromium and/or forcing PipeWire's quantum to 128 lowered it
    (click method, so indicative only: flag ~55-76 ms, quantum ~75 ms, both ~43-56 ms) but even then it is far from
    "immediate", and a web page cannot set either (the flag is a launch option, the quantum is a
    system setting). So for a live feel the app now has DIRECT MONITORING: `Engine::muteLiveMonitor`
    (engine.h; default false, so the Linux app is unchanged) leaves every live source (mic/guitar
    channels, stereo 5-8, sub in) out of the monitor mix (PHONES, MON OUT, monitor effects) while
    LINE OUT, the sends, meters and recording are unaffected; tape channels are still heard.
    The browser turns it on by default (Setup > "Direct monitoring", saved in settings; toast on
    first microphone use). Tests: `make test` ("Direct monitoring"), `web/test_wasm.mjs`.
    The input capture path through `getUserMedia` stays the largest part and cannot be made much
    smaller from a web page. The Linux app (PipeWire/JACK) was not measured with this loop.
    The measurement was rebuilt after real-hardware findings: a plain click detector missed clicks
    because the interface rings and hums after each one (only 4 of 7, then 0 of 7 heard). It now
    sends a 10 ms chirp and finds the delay by cross-correlation (`web/loopback.js`: `LoopbackMeter`
    in the worklet, `analyze()` in the page). On the owner's loop it hears 7 of 7 chirps at 60-80 dB
    above the noise, and `test_loopback.mjs` covers hum and noise bursts larger than the signal.
    The result differs between browser launches (88.4 or 99.1 ms here, steady within one launch),
    so measure again after reloading; the app stores the last measurement for the route.
    DEPLOYED (2026-12-15), now at https://portadaw.app/app/ (see "Website" below). `.github/workflows/pages.yml`
    builds the wasm with the emsdk container (`web/build.sh`), runs `test_loopback.mjs`, copies only
    the runtime files into `site/` (no tests or sources) and publishes with GitHub Pages
    (Settings > Pages > Source: GitHub Actions). It runs on every push to main that touches `src/`,
    `web/`, `VERSION` or `version.sh`. If a file is added that the page loads, add it to the copy
    list in that workflow. The wasm and `web/version.js` are git-ignored, so they only exist in
    the published site.
    "I can't hear the recording" (owner report, 2026-12-15): not a playback bug. Everything starts
    turned down as on the hardware (channel fader, MASTER, MONITOR level all 0), a channel whose
    INPUT switch is on MIC/LINE does not play tape, and direct monitoring silences live input in
    PHONES. `hearHint()` in app.js now toasts which of these is missing while a track has signal
    but is inaudible; the quick guide has a HEARING A RECORDING paragraph; `test_browser.mjs`
    listens at the PHONES output with an AnalyserNode (silent at MONITOR 0, -22 dBFS when raised).
    MANUALS (2026-12-15, owner asked for each version to carry its own): the browser edition is
    `docs/PORTADAW 414 MKII Browser Manual.pdf`, built by `make_manual.py --browser` (the
    `BROWSER` flag swaps the Linux-only text: install, patching, tape files, export folder, care,
    troubleshooting rows, specs). The page header has a Manual link to `manual.pdf` (copied from
    docs by `web/build.sh`, git-ignored, published by the Pages workflow, which also redeploys when
    the PDF changes). The Linux app got Setup > Operation manual (`openManual()` in gui.cpp finds
    the PDF under `$APPDIR/usr/share/doc/portadaw414` in the bundle, or `docs/` when run from the
    folder); `build-bundle.sh` puts the PDF in the bundle. Not released: the Linux changes ship with
    the next tag. The browser manual says what is not there yet: no tape file import/export, no
    FLAC, and no tape copy ("safety copy" advice differs).
    Hardware testing notes: Playwright adds `--mute-audio` in headless mode, so real output needs
    `ignoreDefaultArgs: ['--mute-audio']`; grant the microphone permission and use
    `--use-fake-ui-for-media-stream` without the fake device flag to reach the real interface.
    `pw-metadata -n settings 0 clock.force-quantum N` (0 = automatic) is a temporary,
    system-wide setting: always restore it.
  - Tests: `web/test_browser.mjs` now drives the real panel (mouse drag/scroll/double-click,
    switches, keys, menus, patch bay, record, reload, restore, playback, all export formats,
    tape menu). 45 checks pass in headless Chromium (with Chromium's fake audio device). Note it needs ~150 ms between key clicks
    (status feed is 40 Hz); a human is never that fast.
  - The version shown is `./version.sh` at build time (`web/version.js`, written by
    `web/build.sh`, git-ignored). `version.sh` does not count changes under `web/`.
* Not done: latency calibration by measurement, tape file import/export (backup and for the
  Linux app), FLAC export, PWA install, touch/mobile layout, Firefox/Safari and
  real-hardware testing (multi-channel interfaces, headphone output, mic latency, long takes).
* Only headless Chromium has run the browser app; the owner has not yet tried it on a real machine.
Original plan notes (still the design): Idea: a static web app on
GitHub Pages (free, no install, runs on Windows/Mac/Linux/Chromebook; installable
as a PWA with the new icon). It would likely replace steps 5-6 below as the way to
reach Mac and Windows users, while the Linux download stays the best-sounding build.
* Engine: compile `src/engine.*`, `tape.*`, `circuits.h`, `dsp.h` to WebAssembly
  (Emscripten), run in an AudioWorklet. Same DSP, so the same sound.
* Panel: `src/gui.cpp` is Cairo drawing; the canvas 2D API is close to it, so port
  `onDraw`, the control table and the wordmarks (`wordmark.h`) fairly directly.
  Event handling (drag, scroll, shift fine control, double-click reset, keys) moves to JS.
* Audio I/O: replace JACK with getUserMedia (device and channel choice) and
  AudioContext/`setSinkId` for output. The click-a-jack patching becomes a device/
  channel picker. Needs HTTPS (Pages has it). Overdub alignment needs a measured
  round-trip calibration step (browser latency is typically 10-40 ms and varies).
* Tapes: about 46 MB per minute; store in the Origin Private File System /
  IndexedDB (Chrome best); export WAV/FLAC/MP3 with libsndfile or lame compiled to wasm.
* Risks: latency and dropouts (background tabs), multi-channel input only solid
  in Chrome, Safari/Firefox quirks, memory for long tapes, sound can only be judged
  by the owner or testers on real machines.
* Suggested first step (the owner agreed in principle): a small proof of concept that
  compiles the engine to wasm and plays a test tone through the mixer in a page, to
  check latency and sound before committing to the full port. Keep the Linux source
  as is; put web files in their own folder (for example `web/`) so both build from
  one repo (see the one-repo plan).
Lessons that apply: `--screenshot` renders the panel without a display, useful for
checking a canvas port against the Cairo output; `make test` engine figures must
still pass for the wasm build.

Later, after the Linux release (discussed with the owner; not started, do not
begin unprompted):
5. Cross-platform audio. Only `src/audio.cpp` and `src/audio.h` (about 180 lines)
   touch JACK; the engine, tape, circuits, export and drawing code are portable
   (the only other Linux-specific bits are `<unistd.h>` in `audio.cpp`, `<sys/stat.h>`
   in `gui.cpp`, and the `~/.config` and `~/Documents` paths). Replace JACK with a
   cross-platform library (PortAudio or miniaudio) behind the same interface.
   This also helps Linux users without JACK/PipeWire. The click-a-jack patching
   needs its own routing screen (device inputs/outputs per jack) because it is
   modelled on JACK ports today.
6. Windows, then macOS. Build all three in GitHub Actions (free runners), so no
   Mac or PC is needed to build. Real hardware testers are needed for audio
   (crackle, device names, latency). Mac needs an app bundle and disk image, built
   for Intel and Apple Silicon. Signing is optional: Apple notarization costs
   about $99/year; a Windows certificate about $100-400/year; unsigned builds
   show security warnings, so the README would need a short note.
   Settings/tapes paths need per-OS locations.

PUBLISHED 2026-12-15: https://github.com/branelectro/portadaw (public, branch `main`,
remote `origin`; `gh` is logged in as `branelectro`; push with
`git -c credential.helper='!gh auth git-credential' push` to avoid changing global
git config). The old TASCAM-branded manual was removed from history before the
first push. Next: the one-line installer and releases (items 1-4 above; the
license item is done).

Repository plan (owner asked, assistant recommended, owner agreed): ONE public
GitHub repo named `portadaw` for every model (414 MKII first; an 8-track or others
later) so the engine, tape model, drawing and audio code are shared. Create it
empty (no README, license or .gitignore: the project has them). When a second model
appears, move the shared code into `core/` and each model into its own folder,
release per model (for example tag `414-v1.0.8`), and make `version.sh` count
changes per model. Do not restructure before then. GitHub can rename a repo
later and redirects the old links.

Naming notes: on-screen and manual text says "BDX" where the original says
"dbx" (code names such as `DBX_SW` and the saved setting key `dbx` are unchanged
on purpose). The mark under the tape deck is lowercase "bdx" drawn by
`wordmark::noiseRuns` (heavy rounded letters); the switch label stays "BDX".
PORTASTUDIO is TEAC's registered trademark; the owner accepted the risk.
Do not publish `docs/reference/` (TASCAM manuals; ignored) or the reference photo.

## 10c. Website (portadaw.app), added 2026-12-15

Owner bought `portadaw.app` (Porkbun) and asked for a simple, professional landing page.
* `portadaw.app/` (`landing/index.html`, `landing/style.css`, `landing/icon.svg`,
  `landing/panel.png`, a `--screenshot` of the panel): two cards, "Browser version"
  (Open the recorder -> `/app/`, plus a "Download the Manual" button that opens the
  browser manual PDF in a new tab) and "Linux version" (-> `/linux/`). Header and footer
  carry a Buy Me a Coffee link (buymeacoffee.com/branasaurus).
* `portadaw.app/linux/` (`landing/linux/index.html`): download button (latest release
  tarball), Operation Manual PDF, install README (`docs/INSTALL.md`, served as
  `linux/INSTALL.txt`), the one-line installer, start/remove/by-hand steps, troubleshooting.
* `portadaw.app/app/`: the browser app (moved from the site root; the old
  `branelectro.github.io/portadaw/` now shows the landing page). Saved tapes are kept
  (browser storage is per origin, not per path). All app paths are relative.
* Branding: the page headline is PORTADAW 414 MKII alone; "Made by Branelectro" is only in
  the footer (not linked: the owner will make a separate Branelectro page later).
  Look: cream paper, navy, and the red/orange/yellow/blue stripes of the icon and manual.
* Deploy: `.github/workflows/pages.yml` assembles `site/` (landing at root, app in `app/`,
  `linux/`, the Operation Manual PDF, a `CNAME` of `portadaw.app`). If you add a file a
  page loads, add it to the copy step. Custom domain is set in the repo's Pages settings
  (done, HTTPS enforced). DNS at Porkbun: four A records to GitHub Pages
  (185.199.108-111.153) and `www` CNAME to `branelectro.github.io`.
* Not checked: the live pages in other browsers or on a phone (only headless Chromium
  screenshots). Tag a new Linux release per `CLAUDE.md` whenever the owner approves a
  Linux change (the release had once fallen behind; check `gh release list`).

## 11. Keeping this file useful

After making changes, update sections 3, 4, 5 and 9, append the owner's new
requests to section 2 verbatim, and run both tests.
