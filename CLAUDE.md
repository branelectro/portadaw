# Rules for working on PORTADAW 414 MKII

Read `HANDOFF.md` first. These rules are standing instructions from the owner.

## Publishing: every approved update goes out

After the owner approves an update to the app (they have tried it or said to go
ahead), publish it so the public copies are never behind:

1. Make sure `make test` (and `node web/test_loopback.mjs` / `web/test_browser.mjs`
   if the browser version changed) pass, then commit.
2. Push to GitHub: `git -c credential.helper='!gh auth git-credential' push origin main`.
   This redeploys the website (https://portadaw.app: landing page, the browser
   app at `/app/`, the Linux page at `/linux/`) through `.github/workflows/pages.yml`,
   which runs on pushes that touch `src/`, `web/`, `landing/`, the manuals,
   `docs/INSTALL.md`, `VERSION` or `version.sh`. Check the run succeeded
   (`gh run list --workflow pages.yml --limit 1`). If it fails with
   "multiple artifacts", start a new run with `gh workflow run pages.yml`; do
   not re-run the failed job.
3. If the Linux app changed (`src/`, `packaging/`, `Makefile`, `VERSION`), also
   publish a new Linux release so the download and one-line installer are
   current: `git tag -a v$(./version.sh) -m "..." && git push origin v$(./version.sh)`
   (the tag must equal `v$(./version.sh)`; `.github/workflows/release.yml` builds it).
   Check that the run succeeded.
4. Tell the owner what went out and the version number.

Do not publish work the owner has not approved. Do not push experiments.
If a change touches the manuals, rebuild the PDF first
(`docs/manual/make_manual.py`) and commit it; the site serves the PDFs from `docs/`.

## Other standing rules

* Never put the owner's real email, name or home path in commits or published
  files. Commits use `branai@localhost`.
* Do not publish `docs/reference/` (TEAC manuals) or the reference photo.
* Do not touch the owner's tapes or settings; do not open windows, play audio or
  record the mic unless asked (see HANDOFF.md section 8).
* Branding: on the website "Branelectro" appears only as the maker, in the
  footer. The product name PORTADAW 414 MKII stands alone.
* Keep HANDOFF.md up to date after each change.
