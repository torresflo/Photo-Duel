[![Build](https://github.com/torresflo/Photo-Duel/actions/workflows/build.yml/badge.svg)](https://github.com/torresflo/Photo-Duel/actions/workflows/build.yml)
![GitHub license](https://img.shields.io/github/license/torresflo/Photo-Duel.svg)
![GitHub release](https://img.shields.io/github/v/release/torresflo/Photo-Duel.svg)
![GitHub contributors](https://img.shields.io/github/contributors/torresflo/Photo-Duel.svg)
![GitHub issues](https://img.shields.io/github/issues/torresflo/Photo-Duel.svg)
[![PRs Welcome](https://img.shields.io/badge/PRs-welcome-brightgreen.svg)](http://makeapullrequest.com)

<p align="center">
  <h1 align="center">Photo Duel</h1>

  <p align="center">
    A desktop app that groups the near-duplicate photos of a folder and lets you keep the best of each group
    <br/>
    Keyboard first, fully local, nothing deleted until you say so
    <br/>
    <a href="https://github.com/torresflo/Photo-Duel/releases/latest">Download the latest release</a>
    ·
    <a href="https://github.com/torresflo/Photo-Duel/issues">Report a bug or request a feature</a>
  </p>
</p>

## Table of Contents

* [Introduction](#introduction)
  * [Grouping rules](#grouping-rules)
* [Getting Started](#getting-started)
  * [Building from source](#building-from-source)
* [Usage](#usage)
  * [Culling a folder](#culling-a-folder)
  * [Duel mode](#duel-mode)
  * [Applying decisions](#applying-decisions)
* [Development](#development)
* [Contributing](#contributing)

## Introduction

**Photo Duel** is an app for sorting out the bursts and near-identical shots that pile up after a trip or a photo session.
Open a folder: similar photos are grouped together, each one gets a sharpness score, and the sharpest is suggested with a ★.
You keep or reject photos from the keyboard, then move the rejected ones to the Recycle Bin in one go.

![Main window during a duel](docs/screenshots/1.png)

### Grouping rules

Two photos end up in the same group when they pass every enabled rule. Each rule can be switched off or tuned with a live slider in **Grouping Settings** (`S`).

| Rule | Default |
| --- | --- |
| **Time gap** | Taken at most 10 s apart. |
| **Distance** | Taken at most 30 m apart (when GPS data is present). |
| **Camera / Lens** | Same camera body and same lens. |
| **Zoom change** | Focal length changes by at most 1.3×. |
| **Orientation** | Same orientation; square within ±5 %. |
| **Shape difference** | Perceptual hash distance at most 30. |
| **Color difference** | Color histograms differ by at most 40 %. |
| **Exact copies** | Always grouped, whatever their time. |

## Getting Started

### Building from source

You need [Qt](https://www.qt.io/download-qt-installer) 6.8 or later (Core, Gui, Sql, Widgets, Concurrent, Test), CMake 3.25+ and a C++20 compiler. Clone the repo (`git clone https://github.com/torresflo/Photo-Duel.git`), then:

```bash
cmake --preset release
cmake --build --preset release
```

The app is built as `build/release/src/app/PhotoDuel.exe`.

> [!NOTE]
> The presets expect the MinGW kit of Qt 6.11.1 in `C:/Qt`. Edit the paths in `CMakePresets.json` if yours lives elsewhere.

## Usage

### Culling a folder

**Open a folder** with `Ctrl+O`. Photo Duel reads the JPEG and PNG photos at its top level; groups appear as soon as they are found.

**Decide.** Each photo is either undecided, kept or rejected. A group is *done* once every photo in it is decided; the list can show groups **To do**, **Done** or **All**.

| Key | Does |
| --- | --- |
| `1`–`9` | Keep photo N, reject the others, go to the next group |
| `Enter` | Keep the suggested ★, reject the others, go to the next group |
| `K` / `X` | Keep / reject the current photo |
| `Shift+K` / `Shift+X` | Keep / reject every undecided photo, go to the next group |
| `Backspace` | Reset every photo of the group to undecided |
| `↑` / `↓` | Previous / next group |
| `N` | Next group to do |
| `←` / `→` | Previous / next photo |
| `D` / `F` / `G` | Duel / single photo / grid view |
| Hold `B` | Blink to spot differences: swap the current photo with the next one (with the locked one in duel) |
| `Z` | Actual size / fit |
| `H` | Hide the photo overlays |
| `Ctrl+R` | Show the current photo in Explorer |
| `Ctrl+Z` / `Ctrl+Y` | Undo / redo |
| `F11` | Fullscreen |
| `?` | Show every shortcut |

> [!TIP]
> Light and dark themes are under **View → Theme**, or follow the system setting.

### Duel mode

For groups of three photos or more. One photo is locked on the left and compared side by side with each of the others in turn.

- `Tab` locks the current photo on the left.
- `W` means the right one wins: the left one is rejected and the right one takes its place.

Keep going until a single photo is left standing.

### Applying decisions

Nothing is deleted while you sort. Press `Ctrl+Enter` to move every rejected photo to the **Recycle Bin**, from which they can be restored.

> [!IMPORTANT]
> Folders on network or removable drives have no Recycle Bin, so Photo Duel will not move photos from them.

Photo Duel writes nothing next to your photos except one `.photoduel/` subfolder:

- `cache.db` holds the analysis (metadata, hashes, sharpness) and makes reopening a folder near-instant. Safe to delete.
- `decisions.db` holds your keep/reject decisions. Deleting it erases them; photos are untouched.

## Development

```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug     # one Qt Test suite per core class
```

To build the portable release package:

```bash
cmake --workflow --preset package   # configure, build, test, then zip
```

It writes `build/release/package/PhotoDuel-<version>-win64.zip`, with the app, the Qt libraries it needs and the license notices. The version comes from `project()` in `CMakeLists.txt`.

`PhotoDuelInspect <folder>` is a command-line tool that analyzes a folder and prints grouping statistics, useful for tuning the rules. Run it with `--help` for its options.

### Releasing

Every push and pull request is built, tested and packaged by GitHub Actions, unless it only changes Markdown files or `docs/`; the ZIP is attached to the run. To publish a release:

1. Set the new version in `project()` of `CMakeLists.txt` and commit.
2. Tag that commit and push the tag:

   ```bash
   git tag v1.1.0
   git push origin v1.1.0
   ```

The workflow then publishes a GitHub release with the ZIP and notes generated from the commits since the previous release. It fails if the tag does not match the version in `CMakeLists.txt`. A tag with a suffix, such as `v1.1.0-rc1`, publishes a pre-release of version 1.1.0.

## Contributing

Contributions are what make the open source community such an amazing place to learn, inspire, and create. Any contributions you make are **greatly appreciated**.

1. Fork the Project
2. Create your Feature Branch (`git checkout -b feature/AmazingFeature`)
3. Commit your Changes (`git commit -m 'Add some AmazingFeature'`)
4. Push to the Branch (`git push origin feature/AmazingFeature`)
5. Open a Pull Request
