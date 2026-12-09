# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- **Tests** Catch2 wired in Astali
- Minimal desktop application built on [tca-engine](https://github.com/WinterWind33/tca-engine), with the Astali accent color theme.
- Application version generated from the CMake project version, with support for pre-release identifiers. Pre-release builds show the version in the window title.
- vcpkg manifest for third-party dependencies.
- CMake build (C++23) and a CI workflow building on Windows, Linux and macOS.
- Repository setup with a clang-format configuration and CI formatting check.
