# Publish Transit Display Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Convert the local Transit Display snapshot into a public personal GitHub repository with clean, atomic, in-order commit history.

**Architecture:** Treat the existing directory as the source snapshot, add only repository hygiene and public-facing documentation, then initialize git and commit coherent layers in logical project order. Exclude local secrets, generated builds, virtualenvs, duplicate packages, and redistributability-risky binaries from the public history.

**Tech Stack:** Git, GitHub CLI, ESP-IDF 5.4.x, Python 3, GTFS-Realtime, nanopb, Waveshare ESP32-S3 PhotoPainter.

## Global Constraints

- Create the GitHub repository under the personal `amolv0` GitHub account, not a Samsara organization.
- Public repository is acceptable.
- Keep Wi-Fi credentials and API tokens out of every commit.
- Commit design artifacts and the overall project plan.
- Preserve source files and design outputs as-is unless a hygiene change is required for public release.

---

### Task 1: Public Repository Hygiene

**Files:**
- Modify: `.gitignore`
- Create: `README.md`
- Create: `docs/PROJECT_PLAN.md`
- Create: `docs/superpowers/plans/2026-06-16-publish-transit-display.md`

**Interfaces:**
- Consumes: Existing project snapshot.
- Produces: Public repo metadata and ignore rules used by all later commits.

- [x] **Step 1: Expand ignore rules**

Add rules for local credentials, SD-card config, Python caches, ESP-IDF build output, generated `sdkconfig`, duplicate zip bundles, and factory firmware binaries.

- [x] **Step 2: Add public README**

Document the repository map, hardware target, configuration flow, build command, Python tools, and design source of truth.

- [x] **Step 3: Add overall project plan**

Capture product direction, implementation shape, public hygiene, and near-term work in `docs/PROJECT_PLAN.md`.

- [ ] **Step 4: Commit**

```bash
git add .gitignore README.md docs/PROJECT_PLAN.md docs/superpowers/plans/2026-06-16-publish-transit-display.md
git commit -m "chore: initialize public repository"
```

### Task 2: Design And Research History

**Files:**
- Add: `research/`
- Add: `design/`
- Add: `handoff/`
- Add: `handoff-board/`
- Add: `panel-test/`

**Interfaces:**
- Consumes: Repository hygiene from Task 1.
- Produces: Design source of truth, reference renders, panel bitmaps, and API findings.

- [ ] **Step 1: Commit research**

```bash
git add research
git commit -m "docs: add transit API research"
```

- [ ] **Step 2: Commit design brief and tooling**

```bash
git add design
git commit -m "design: add e-paper board design assets"
```

- [ ] **Step 3: Commit firmware handoff specs**

```bash
git add handoff handoff-board panel-test
git commit -m "design: add firmware handoff references"
```

### Task 3: Firmware History

**Files:**
- Add: `shared/components/`
- Add: `apps/transit/components/`
- Add: `apps/transit/main/`
- Add: `apps/transit/CMakeLists.txt`
- Add: `apps/transit/partitions.csv`
- Add: `apps/transit/sdkconfig.defaults`
- Add: `apps/transit/config.json`
- Add: `tools/`
- Add: `requirements.txt`
- Add: `reference/photopainter-pinmap.h`

**Interfaces:**
- Consumes: Board design contracts and reference images from Task 2.
- Produces: ESP-IDF firmware, reusable components, data pipeline, and utility scripts.

- [ ] **Step 1: Commit hardware support components**

```bash
git add shared/components/epd_driver shared/components/i2c_bus shared/components/net_http shared/components/sd_storage shared/components/time_sync shared/components/wifi_mgr reference/photopainter-pinmap.h
git commit -m "feat: add PhotoPainter hardware components"
```

- [ ] **Step 2: Commit render core**

```bash
git add shared/components/render_core
git commit -m "feat: add grouped-board renderer"
```

- [ ] **Step 3: Commit transit data pipeline**

```bash
git add apps/transit/components/gtfs-rt apps/transit/components/nanopb apps/transit/components/transit_data
git commit -m "feat: add GTFS realtime data pipeline"
```

- [ ] **Step 4: Commit firmware app**

```bash
git add apps/transit/CMakeLists.txt apps/transit/main apps/transit/partitions.csv apps/transit/sdkconfig.defaults apps/transit/config.json
git commit -m "feat: add transit display firmware app"
```

- [ ] **Step 5: Commit tools**

```bash
git add tools requirements.txt
git commit -m "tools: add preview and config utilities"
```

### Task 4: Publish

**Files:**
- Modify: `.git/config`

**Interfaces:**
- Consumes: Completed local history.
- Produces: Public GitHub repository under `amolv0`.

- [ ] **Step 1: Verify no secrets are tracked**

```bash
git status --short
git ls-files | grep -E '(^apps/transit/main/secrets\.h$|sd_config|sdkconfig$|\.venv|build/)'
```

Expected: clean status and no matching tracked secret/generated files.

- [ ] **Step 2: Create and push repository**

```bash
gh repo create amolv0/transit-display --public --source=. --remote=origin --push
```

- [ ] **Step 3: Verify remote**

```bash
git remote -v
gh repo view amolv0/transit-display --json nameWithOwner,visibility,url
```
