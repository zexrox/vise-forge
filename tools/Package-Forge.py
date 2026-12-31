"""Package an already built, clean Vise Forge checkout. No network or publication."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[1]
UPSTREAM = "331c34c436040ece900668ce9da5e3d89cd6210f"
VERSION = "0.9.10-forge.19"
PROFILES = {
    "1.0.2.1.json": "4716aff968e8541f5920d983673c901961a6a1db96353110e928ff70d6bdfa22",
    "natives.1.0.2.1.json": "2ae5631f14f1c71ba3309ec6371226841128af288c10c6068c3819b2e24e15fd",
}
PRODUCTS = {
    "VehicleForge.dll": "adapters/vehicle_forge/Release/VehicleForge.dll",
    "vise_core.dll": "core/Release/vise_core.dll",
    "xinput1_4.dll": "adapters/xinput1_4/Release/xinput1_4.dll",
    "plugins/vise-menu.asi": "plugins/vise-menu/Release/vise-menu.asi",
    "plugins/vise-vfs.asi": "plugins/vise-vfs/Release/vise-vfs.asi",
}


def git(*args):
    return subprocess.check_output(["git", "-C", str(ROOT), *args], text=True).strip()


def digest(data):
    return hashlib.sha256(data).hexdigest()


def package(build, profiles, output):
    if git("status", "--porcelain"):
        raise ValueError("Commit the intended sources in the isolated local branch first.")
    revision = git("rev-parse", "HEAD")
    git("merge-base", "--is-ancestor", UPSTREAM, revision)
    cache = (build / "CMakeCache.txt").read_text(encoding="utf-8").splitlines()
    if (f"VISE_RELEASE_VERSION:STRING={VERSION}" not in cache or
            f"CMAKE_HOME_DIRECTORY:INTERNAL={ROOT.as_posix()}" not in cache):
        raise ValueError("Wrong checkout or version. Configure and rebuild this branch.")
    # Offline CMake builds can use a verified existing source checkout.
    override = next((line.split("=", 1)[1] for line in cache
                     if line.startswith("FETCHCONTENT_SOURCE_DIR_VISE_IMGUI:") and "=" in line), "")
    imgui = Path(override) if override else build / "_deps/vise_imgui-src"
    notice = imgui / "LICENSE.txt"
    if not imgui.is_absolute() or digest(notice.read_bytes()) != "0ebf8feb061536bdebd7c6a365b64808ae3479048b1c44113e19037680c5f2be":
        raise ValueError("Check the license from the pinned Dear ImGui checkout.")
    files = {}
    manifest = json.loads((ROOT / "tools/native-headers.json").read_bytes())
    for name, pin in manifest["headers"].items():
        if digest((ROOT / name).read_bytes()) != pin:
            raise ValueError(f"Incorrect external input {name}")
    for name, pin in PROFILES.items():
        data = (profiles / name).read_bytes()
        if digest(data) != pin:
            raise ValueError(f"Unexpected profile {name}")
        files["profiles/" + name] = data
    for name, path in PRODUCTS.items():
        data = (build / path).read_bytes()
        offset = int.from_bytes(data[60:64], "little")
        if data[:2] != b"MZ" or data[offset:offset+6] != b"PE\0\0\x64\x86":
            raise ValueError(f"Unexpected x64 product {name}")
        files[name] = data
    metadata = dict(schema=1, version=VERSION, source=revision, upstream=UPSTREAM,
                    components={key: digest(value) for key, value in files.items()})
    for key, source in {"VISE": ROOT / "LICENSE.upstream", "ViseForge": ROOT / "LICENSE",
                        "vicehook": ROOT / "docs/licenses/vicehook.txt",
                        "Kerosene": ROOT / "LICENSE.kerosene",
                        "NativePreview": ROOT / "plugins/vise-menu/PREVIEW_NOTICES.md",
                        "OpenRage": ROOT / "docs/licenses/OpenRage.txt",
                        "ProggyClean": ROOT / "docs/licenses/ProggyClean.txt",
                        "Runtime": ROOT / "docs/licenses/Runtime.txt",
                        "MicrosoftSTL": ROOT / "docs/licenses/MicrosoftSTL.txt",
                        "DearImGui": notice}.items():
        files[f"licenses/{key}.txt"] = source.read_bytes()
    # This local integration also links Vehicle Forge's existing engine model.
    # Preserve the individual licenses and record the precise external input.
    engine_source = next((Path(line.split("=", 1)[1]) for line in cache
                          if line.startswith("VISE_FORGE_ENGINE_SOURCE:FILEPATH=")), None)
    if not engine_source or not engine_source.is_file() or engine_source.name != "enginesynth.cpp":
        raise ValueError("This candidate needs the corresponding local Vehicle Forge engine source.")
    vehicle = engine_source.parents[2]
    files["licenses/VehicleForge.txt"] = (vehicle / "LICENSE").read_bytes()
    files["licenses/EngineModel.txt"] = (
        "Vise Forge 0.9.10-forge.19 for Vehicle Forge Studio.\n"
        "The combined vise-menu.asi is distributed under GPL-3.0-only.\n"
        "Corresponding source accompanying this release: Vise-Forge-0.9.10-forge.19-source.zip.\n"
        "Vehicle Forge engine_sound by Qurt23 and Vehicle Forge contributors, GPL-3.0-only.\n"
        "Original contribution vehicle-forge PR 40. See licenses/VehicleForge.txt.\n"
        f"engine_sound/native/enginesynth.cpp SHA-256 {digest(engine_source.read_bytes())}\n"
    ).encode()
    files["manifest.json"] = json.dumps(metadata, indent=2, sort_keys=True).encode() + b"\n"
    output.mkdir(parents=True, exist_ok=True)
    artifact = output / f"Vise-Forge-{VERSION}-windows-x64.zip"
    with zipfile.ZipFile(artifact, "x") as archive:
        for name, data in sorted(files.items()):
            entry = zipfile.ZipInfo(artifact.stem + "/" + name)
            archive.writestr(entry, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(artifact) as archive:
        if archive.testzip() or any(archive.read(artifact.stem + "/" + n) != v for n, v in files.items()):
            raise ValueError("Archive verification failed.")
    metadata.update(name=artifact.name, bytes=artifact.stat().st_size, sha256=digest(artifact.read_bytes()))
    with artifact.with_suffix(".json").open("x", encoding="utf-8") as file:
        json.dump(metadata, file, indent=2, sort_keys=True)
    print(artifact, metadata["bytes"], metadata["sha256"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("build", "profiles", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    package(args.build.resolve(), args.profiles.resolve(), args.output.resolve())
