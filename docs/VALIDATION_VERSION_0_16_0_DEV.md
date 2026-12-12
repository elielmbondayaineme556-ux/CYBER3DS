# Validation — CYBER3DS 0.16.0-dev

## Automated validation
- [ ] ARM data-processing native regression test passes.
- [ ] Existing memory, CPU lifecycle, decoder, condition, register-state, CPSR bridge, and ALU tests pass.
- [ ] CMake compiles arm_data_processing.cpp into cyber3ds_core.
- [ ] Android armeabi-v7a native library and debug APK build successfully.
- [ ] APK artifact is uploaded by GitHub Actions.

## Device validation
- [ ] APK installs on the itel A669W.
- [ ] App opens and remains responsive.
- [ ] Native version/status display reports 0.16.0-dev.
- [ ] Report any crash or unexpected diagnostic output.

## Scope reminder
This version integrates a limited native module. It does not provide a complete CPU emulator and does not demonstrate that CYBER3DS can boot or run Nintendo 3DS games.
