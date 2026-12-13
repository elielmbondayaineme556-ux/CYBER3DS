# CYBER3DS 0.24.0-dev validation

## Automated checks
- B immediate target calculation.
- BL target calculation and LR return-address storage.
- Negative displacement sign extension.
- Failed conditional branch.
- Invalid condition and unsupported encoding rejection.
- Unsupported CPU target rejection.
- Address underflow and link-address overflow rejection.
- Existing bounded instruction, program-step, and program-runner suites.
- Android armeabi-v7a debug APK build.

## Manual device validation required
Install the development APK alongside the stable app. Confirm that it opens and that existing diagnostics remain responsive. The branch instruction tests are native automated tests; the Android screen does not yet expose a game-running feature.
