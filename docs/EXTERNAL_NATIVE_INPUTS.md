# Local native inputs

Run `./tools/Build.ps1 -CheckOnly` from the source root for a [read-only setup report](BUILD.md#check-the-inputs-first). If it reports an unexpected SHA-256 digest, verify the source revision and the file named in the report before retrying. The preparation tools refuse to replace conflicting inputs.

This source distribution keeps five imported native mapping and catalog headers external. See the [fingerprint manifest](../tools/native-headers.json) for the exact build-compatible inputs. Their data rights are separate from the Vise Forge code.

You need [Git for Windows](https://git-scm.com/install/windows), [Python 3.12 x64](https://www.python.org/downloads/windows/) and the [Visual Studio C++ Build Tools](https://visualstudio.microsoft.com/downloads/). The [official VISE source](https://github.com/letilav0/VISE/tree/764aecefc931fa30550fa62450709a759dd66bb7) has the exact inputs. Obtain a local checkout only if you are authorized to use those inputs. The build performs no download of these headers. For a local clone, use:

~~~powershell
git clone https://github.com/letilav0/VISE.git ../vise-authorized
python tools/Prepare-NativeHeaders.py ../vise-authorized
python tools/import_profiles.py ../vise-authorized
./tools/Build.ps1
~~~

The header helper reads only five blobs at the pinned revision and verifies SHA-256 before writing. The profile helper prepares the two matching JSON files from the same authorized checkout and verifies them before copying to the per-user cache. An independently supplied matching profile directory can be selected with Prepare-Profiles.ps1. The generated inputs stay local. CMake refuses missing or altered headers. Public CI checks the source export and does not compile native targets without the external inputs. After supplying the headers, the normal build enables the original SDK, menu, VFS and tracker. See [test profiles](BUILD.md) and [host pairing](RELEASE.md) for separate prerequisites. A rebuilt module needs its own pairing review before deployment.
