# CYBER3DS 0.23.0-dev — Validation

## Automated checks

- [ ] Bounded program runner compiles with C++17 strict warnings.
- [ ] Zero step budget is rejected without changing PC.
- [ ] Step budget above 4,096 is rejected without changing PC.
- [ ] Sequential supported instructions execute up to the requested limit.
- [ ] Conditional skips count as completed sequential steps.
- [ ] Unsupported instructions stop the run and preserve the failing PC.
- [ ] Android debug APK builds successfully.

## Device smoke test

- [ ] APK installs alongside the stable package.
- [ ] App opens on the target Android device.
- [ ] Diagnostic screen loads.
- [ ] GPU test remains on-demand.

## Scope reminder

Passing these checks validates the prototype and its bounded native test harness.
It does not demonstrate full ARM9/ARM11 emulation or Nintendo 3DS game compatibility.
