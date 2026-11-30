"""Package the buildable sources, notices and record of an exact release artifact."""

import argparse
import hashlib
import json
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo


def sha256(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--artifact", type=Path, required=True)
    parser.add_argument("--engine", action="store_true", help="Package the standalone BurstMerge engine")
    args = parser.parse_args()
    if not args.artifact.is_file():
        parser.error("Build the corresponding AAR or APK first")
    root = Path(__file__).resolve().parents[1]
    names = ["gradlew", "gradlew.bat", ".gitignore", ".gitattributes", "LICENSE", "README.md", "README.zh-CN.md",
             "THIRD_PARTY_LICENSES.md", "THIRD_PARTY_LICENSES.en.md", "docs/VALIDATION.md", "docs/VALIDATION.en.md",
             "tools/package_source.py", "tools/benchmark_android.py"]
    names += ["burstmerge-android/" + name for name in (
        "build.gradle", "settings.gradle", "consumer-rules.pro", "README.md", "README.en.md", "THIRD_PARTY_LICENSES.md",
    )]
    folders = ("gradle", "burstmerge-android/src", "src/main/cpp/burstmerge", "src/main/cpp/jni",
               "src/test/cpp", "vendor/burstmerge", "vendor/android-ndk-r28c")
    files = [root / name for name in names]
    for folder in folders:
        files.extend(path for path in (root / folder).rglob("*")
                     if path.is_file() and "__pycache__" not in path.parts)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    manifest = {"artifact": {"file": args.artifact.name, "sha256": sha256(args.artifact)}, "files": {}}
    with ZipFile(args.output, "w", compression=ZIP_DEFLATED) as archive:
        for path in sorted(files):
            name = path.relative_to(root).as_posix()
            data = path.read_bytes()
            manifest["files"][name] = hashlib.sha256(data).hexdigest()
            entry = ZipInfo(name)
            entry.compress_type = ZIP_DEFLATED
            entry.create_system = 3
            entry.external_attr = (0o100755 if name == "gradlew" else 0o100644) << 16
            archive.writestr(entry, data)
        archive.writestr("SOURCE_MANIFEST.json", json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    main()
