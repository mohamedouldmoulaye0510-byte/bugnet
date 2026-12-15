# Cloud bug net — continuous fuzzing on GitHub, nothing on your Mac

This repo runs coverage-guided fuzzers for in-scope Meta open-source targets on
GitHub's cloud runners, on a schedule, using **ClusterFuzzLite**. It saves any
crash it finds as a downloadable artifact. Your laptop can be off.

Currently wired up: **facebook/zstd** decompression (one-shot, streaming,
dictionary). Slots for `mcrouter`, `fizz`, and `mvfst` are marked in
`.clusterfuzzlite/build.sh` — ask Claude to fill in a harness + build block for
each to widen the net.

## What runs where

- `cflite_batch.yml` — every 6 hours, GitHub spins up runners and fuzzes for
  ~5 hours each (a single Actions job can't exceed 6h, so "24/7" = back-to-back
  scheduled batches). With a corpus repo configured, each batch resumes where
  the last left off.
- `cflite_build.yml` — rebuilds the fuzzers on every push so you catch a broken
  build immediately.

## Your side — one-time setup (~10 min)

1. Create a **free GitHub account** if you don't have one.
2. Make a **new empty repo** (e.g. `bugnet`) and push these files to it:
   ```sh
   git init && git add . && git commit -m "bug net"
   git branch -M main
   git remote add origin https://github.com/YOUR_USER/bugnet.git
   git push -u origin main
   ```
3. In the repo: **Settings → Actions → General →** allow workflows to run.
4. (Recommended) Turn on corpus persistence so progress survives between
   batches:
   - create a second empty repo `bugnet-corpus`;
   - make a **classic Personal Access Token** with `repo` scope;
   - add it to the fuzzing repo as a secret named `CORPUS_TOKEN`
     (**Settings → Secrets and variables → Actions → New repository secret**);
   - uncomment the `storage-repo:` lines in `cflite_batch.yml` and put your
     username in the URL.
5. Push. The build check runs immediately; the batch fuzzer runs on the next
   6-hour mark (or trigger it now from the **Actions** tab → *ClusterFuzzLite
   batch fuzzing* → *Run workflow*).

## Your side — ongoing (a few minutes, when it finds something)

- A crash shows up as an **artifact** on the batch run in the **Actions** tab
  (and, if the corpus repo is set up, as a `crashes/` entry there).
- Download it, then reproduce and minimize it **locally** with the standalone
  harness from the other package:
  ```sh
  ./zstd_repro <crashfile>                 # see the ASan/UBSan stack
  ```
- If the stack shows `heap-buffer-overflow` / `use-after-free` /
  `global-buffer-overflow` / `SEGV`, that's a real memory bug — write it up and
  submit **by hand** via https://www.facebook.com/whitehat/report/ (one issue
  per report).
- An `oom-*` or `timeout-*` alone is a DoS class — not payable by Meta. Skip it.

## Honest caveats

- I could not run GitHub Actions from where I built this, so treat the workflow
  files as a starting point — check them against the current ClusterFuzzLite
  quickstart (`google.github.io/clusterfuzzlite`) and expect to tweak a line or
  two on the first push.
- zstd is heavily fuzzed already by OSS-Fuzz; a fresh crash is unlikely. The net
  earns its keep once you add **younger, less-fuzzed** in-scope targets to
  `build.sh`.
- **Never auto-submit.** This net finds candidates; you verify and submit each
  one yourself. Mass automated reports get programs closed and researchers
  banned — it's why Google paused its OSS bounty.
