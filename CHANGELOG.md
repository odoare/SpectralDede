# Changelog

All notable changes to Spectral Dédé. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow
[Semantic Versioning](https://semver.org/).

To release: rename `[Unreleased]` to `[X.Y.Z] - YYYY-MM-DD`, start a new empty
`[Unreleased]` above it, commit, then tag `vX.Y.Z`. The version comes from the
tag alone (`cmake/Version.cmake`). The release workflow publishes that section
as the release notes, and stops before building if the tag has no section
here (`.github/changelog-notes.sh`).

## [Unreleased]

## [0.2.1] - 2026-12-19

### Added

- **GUI size.** In the gear's settings, 50 to 200 % in steps of 10: the
  whole window and everything in it. Saved for every instance; open windows
  follow at once.
- **Makefile** (Linux). `make` builds the plugins in Release; `make install`
  also copies them in: VST3 to `~/.vst3`, CLAP to `~/.clap`, the standalone
  app to `~/bin`. `make uninstall` removes them.

## [0.2.0] - 2026-12-11

### Added

- **CLAP** format (id `com.fx-mechanics.SpectralDede`), beside VST3, AU and the
  standalone application, in every release archive and in the macOS installer.
- **FxmeNet support.** Under [FxmeNet](https://github.com/odoare/FxmeNet),
  Spectral Dédé plays on the server while its editor stays in the DAW and works
  as usual: the spectrum, the region and output meters, the gates' openness,
  the live engine's band levels and the tempo and MIDI note behind the delay
  times show what the server plays; the presets reach the server.
- The window shows the exact build: `0.1.0` on a release, `0.1.0-3-gabc1234`
  for a build made three commits after it.

### Changed

- Built with JUCE 9.
- The version comes from the git tag only; the release workflow checks that
  what it built matches the tag. macOS builds run on GitHub's `macos-15`
  runners (still universal, for macOS 10.13 and later).

### Fixed

- The Linux build (the plugin and the standalone) is made on Ubuntu 24.04
  again: built on GitHub's newest Ubuntu, it asked for glibc 2.43 and did
  not load on older systems. It now runs with glibc 2.39 or later
  (Ubuntu 24.04, Debian 13 and later).

## [0.1.0] - 2026-10-10

First release.

[Unreleased]: https://github.com/odoare/SpectralDede/compare/v0.2.1...HEAD
[0.2.1]: https://github.com/odoare/SpectralDede/compare/v0.2.0...v0.2.1
[0.2.0]: https://github.com/odoare/SpectralDede/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/odoare/SpectralDede/releases/tag/v0.1.0
