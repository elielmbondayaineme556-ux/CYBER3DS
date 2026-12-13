# CYBER3DS 0.32.0-dev validation

## Native test cases
- A32 state is rejected.
- Thumb state reads a 16-bit halfword at an aligned address.
- An odd address is rejected.
- An address outside the bounded memory view is rejected.
- Failed fetches return a zero instruction value and do not write memory.

## Build validation
- Compile all native tests with C++17, -Wall, -Wextra, and -Werror.
- Run memory transfer regression tests.
- Run bounded program runner regression tests.
- Run CPU-state tests.
- Run A32/Thumb state tests.
- Run bounded Thumb fetch tests.
- Build and upload the Android debug APK.

## Scope warning
Passing these tests validates only the isolated bounded fetch helper. It does not validate Thumb decoding/execution or Nintendo 3DS game compatibility.
