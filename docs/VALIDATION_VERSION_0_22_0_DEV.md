# CYBER3DS 0.22.0-dev — validation

## Package identity
- Development package ID: `com.nexora.cyber3ds.dev` (separate from stable `com.nexora.cyber3ds`).

## Automated validation
- [ ] PC-controlled step native regression test passes.
- [ ] Existing native regression tests pass.
- [ ] Android debug APK build succeeds.
- [ ] APK artifact is uploaded.

## Device validation
- [ ] Install the generated debug APK.
- [ ] Confirm the application opens.
- [ ] Report any crash or unexpected behavior.

## Scope reminder
This version adds one bounded sequential A32 step using a caller-supplied test memory buffer. It is not a full CPU, does not implement branches or PC-relative operands, and does not run Nintendo 3DS games.
