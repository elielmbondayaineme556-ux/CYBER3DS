# CYBER3DS 0.25.0-dev — validation

## Automated checks
- Existing native test suite retained.
- Program runner tests cover sequential execution, invalid limits, stop-on-error, and failed conditions.
- Added branch-aware checks for B, BL/LR, and a branch-to-self bounded by the requested count.
- Android debug APK build remains part of GitHub Actions.

## Device check required
After CI succeeds, install the debug APK alongside the stable app and verify that it opens. Report any installation, startup, or runtime error before the next development step.
