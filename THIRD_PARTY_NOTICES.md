# Third-party notices

This source tree vendors header-only dependencies so the native library can be
built without contacting package registries during the compile step.

| Component | Version / source | License | Vendored files |
| --- | --- | --- | --- |
| Preloader Android public SDK headers | `LiteLDev/preloader-android`, `main` as consulted 2026-12-18 | No separate license file in the consulted snapshot; public SDK headers from the LeviLauncher Android project | `third_party/preloader-android/include/pl/**` |
| fmt | 11.2.0, https://github.com/fmtlib/fmt | MIT | `third_party/fmt/**` |
| Boost.PFR | boost-1.88.0, https://github.com/boostorg/pfr | Boost Software License 1.0 | `third_party/boost/**` |
| magic_enum | v0.9.7, https://github.com/Neargye/magic_enum | MIT | `third_party/magic_enum/**` |
| JSON for Modern C++ (nlohmann/json) | v3.11.3, https://github.com/nlohmann/json | MIT | `third_party/nlohmann/include/nlohmann/json.hpp` |
| Android NDK headers/toolchain | r27d | Apache-2.0 / NDK notices | Not vendored; used from the installed NDK at build time |

The upstream license files are included beside the corresponding vendored
components. Unmodified headers are redistributed under their original licenses.

The native module links no third-party shared library of its own. `libc++_shared.so`,
`libpreloader.so` and Android platform libraries are supplied by the Android
runtime/LeviLauncher. `tools/preloader_import.cpp` is a project-authored link-time
stub for the already-loaded Preloader library and is not packaged.
