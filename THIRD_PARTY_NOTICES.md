# Third-party notices

The Android app (`io.openloco.android`) bundles the following open-source software. The complete
license texts are in [`android/licenses/`](android/licenses/) and are shipped inside the APK under
`assets/licenses/`.

| Component | Version | License | Use |
|---|---|---|---|
| [OpenLoco](https://github.com/OpenLoco/OpenLoco) | v26.09 + Android port | MIT | Game engine |
| [OpenGraphics](https://github.com/OpenLoco/OpenGraphics) objects | v0.1.13 | MIT | Replacement game objects |
| [SDL](https://libsdl.org) | 3.4.20 | zlib (plus notices in `sdl3.txt`) | Window, input, audio, Android glue (incl. `org.libsdl.app` Java code) |
| [OpenAL Soft](https://openal-soft.org) | 1.25.2 | LGPL-2.1 | Audio |
| [libpng](http://www.libpng.org/pub/png/libpng.html) | 1.6.59 | libpng license | PNG images |
| [zlib](https://zlib.net) | 1.4 | zlib | Compression |
| [yaml-cpp](https://github.com/jbeder/yaml-cpp) | 0.9.0 | MIT | Config and language files |
| [{fmt}](https://fmt.dev) | 12.2.1 | MIT | Text formatting |
| [sfl](https://github.com/slavenf/sfl-library) | 2.2.0 | zlib | Small containers |

## OpenAL Soft (LGPL-2.1)

OpenAL Soft is linked statically into `libmain.so`. As the LGPL requires, the complete source of the
app, including the build scripts, is available in this repository, so you can rebuild the app with a
modified or different version of OpenAL Soft (see [ANDROID.md](ANDROID.md); vcpkg builds OpenAL Soft
from source). The OpenAL Soft source is available at <https://github.com/kcat/openal-soft>.

## Not included

The graphics, sounds, music and scenarios of *Chris Sawyer's Locomotion* are **not** part of this
repository or the app. Users supply them from their own copy of the game.
