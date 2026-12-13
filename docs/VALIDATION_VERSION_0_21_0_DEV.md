# CYBER3DS 0.21.0-dev — validation record

## Automated validation
- [ ] Bounded instruction-fetch native test passes.
- [ ] Existing native regression tests pass.
- [ ] Android armeabi-v7a debug APK builds.
- [ ] APK artifact is uploaded.

## Device validation
- [ ] APK installs on the target Android phone.
- [ ] App opens and the diagnostic screen remains responsive.
- [ ] Report any startup regression or crash.

## Scope reminder
A successful build or app launch does not demonstrate Nintendo 3DS game compatibility. This version only fetches one 32-bit word from a supplied test buffer and dispatches it through the existing limited ARM A32 subset.
