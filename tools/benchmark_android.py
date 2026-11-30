"""Replay a fixed RAW bracket on Android and compare native timing distributions."""

import argparse
import hashlib
import json
import math
import re
import shlex
import statistics
import subprocess
from pathlib import Path


STAGES = ("unpack", "highlights", "alignment", "warp", "noise", "spatial", "bayer")


def distribution(values):
    return {
        "median": statistics.median(values),
        "p95": sorted(values)[math.ceil(len(values) * 0.95) - 1],
    }


def parse_sample(line):
    tokens = dict(part.split("=", 1) for part in line.split() if "=" in part)
    stages = list(map(float, tokens["stage_ms"].split(",")))
    total = float(tokens.get("total_ms", sum(stages)))
    sample = {"total_ms": total, "peak_rss_kib": int(tokens["peak_rss_kib"])}
    sample.update({f"{name}_ms": value for name, value in zip(STAGES, stages, strict=True)})
    if "cpu_ms" in tokens:
        sample["cpu_ms"] = float(tokens["cpu_ms"])
        sample["cpu_equivalent_cores"] = sample["cpu_ms"] / total
    return sample


def sha256(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("replay", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--adb", default="adb")
    parser.add_argument("--serial")
    parser.add_argument("--variant", nargs=3, metavar=("NAME", "EXECUTABLE", "THREADS"), action="append", required=True)
    parser.add_argument("--variant-env", nargs=2, metavar=("NAME", "KEY=VALUE"), action="append", default=[])
    parser.add_argument("--warmup", type=int, default=3)
    parser.add_argument("--samples", type=int, default=12, help="Measured samples per group")
    parser.add_argument("--groups", type=int, default=2, help="Run variants in reverse order in alternate groups")
    parser.add_argument("--save-bayer", action="store_true")
    args = parser.parse_args()
    if args.warmup < 1 or args.samples < 2 or args.groups < 1:
        parser.error("Specify at least one warmup, two samples and one group")

    inputs = {name: sha256(args.replay / name) for name in ("pair.txt", "0.raw16", "1.raw16")}
    variants = []
    for name, path, threads in args.variant:
        if not re.fullmatch(r"[A-Za-z0-9_-]+", name) or any(v["name"] == name for v in variants):
            parser.error("Give each variant a unique name made of letters, digits, underscores or hyphens")
        candidates = Path(path)
        variants.append({"name": name, "executable": str(candidates.resolve()), "sha256": sha256(candidates),
                         "threads": int(threads), "samples": [], "device": [], "env": []})
    for name, setting in args.variant_env:
        match = next((variant for variant in variants if variant["name"] == name), None)
        if not match or not re.fullmatch(r"[A-Z_][A-Z0-9_]*=.*", setting):
            parser.error("Each environment setting requires a known variant and KEY=VALUE")
        match["env"].append(setting)
    args.output.mkdir(parents=True, exist_ok=True)
    adb = [args.adb] + (["-s", args.serial] if args.serial else [])

    def run(*command):
        return subprocess.run([*adb, *command], text=True, encoding="utf-8", check=True, stdout=subprocess.PIPE).stdout

    def shell(*command):
        return run("shell", shlex.join(map(str, command)))

    def snapshot():
        power = shell("dumpsys", "power")
        return {
            "thermal": shell("dumpsys", "thermalservice"),
            "wakefulness": next((line.strip() for line in power.splitlines() if "mWakefulness=" in line), "unknown"),
            "cpu": shell("sh", "-c", "for p in /sys/devices/system/cpu/cpufreq/policy*; do "
                         "printf '%s ' \"$p\"; cat \"$p/related_cpus\" \"$p/scaling_cur_freq\" \"$p/scaling_max_freq\" "
                         "\"$p/scaling_governor\" 2>/dev/null; done"),
        }

    fixture_key = hashlib.sha256(json.dumps(inputs).encode()).hexdigest()[:16]
    device = "/data/local/tmp/burstmerge-phase3"
    replay = f"{device}/replay-{fixture_key}"
    shell("mkdir", "-p", replay)
    for name in inputs:
        run("push", str(args.replay / name), f"{replay}/{name}")
    for variant in variants:
        variant["remote"] = f"{device}/{variant['name']}-{variant['sha256'][:12]}"
        run("push", variant["executable"], variant["remote"])
        shell("chmod", "755", variant["remote"])

    for group in range(args.groups):
        ordered = variants if group % 2 == 0 else reversed(variants)
        for variant in ordered:
            name = variant["name"]
            print(f"group={group} variant={name}", flush=True)
            before = snapshot()
            remote_bayer = f"{variant['remote']}.f32"
            output = [remote_bayer] if args.save_bayer and group == args.groups - 1 else []
            raw = shell("env", *variant["env"], variant["remote"],
                        replay, args.warmup + args.samples, variant["threads"], *output)
            after = snapshot()
            (args.output / f"{name}-{group}.log").write_text(raw, encoding="utf-8")
            environment = {"group": group, "before": before, "after": after}
            (args.output / f"{name}-{group}.environment.json").write_text(
                json.dumps(environment, indent=2) + "\n", encoding="utf-8")
            samples = [parse_sample(line) for line in raw.splitlines() if line.startswith("run=")]
            if len(samples) != args.warmup + args.samples:
                raise RuntimeError(f"Missing replay rows in {name}, group {group}")
            variant["samples"].extend(samples[args.warmup:])
            variant["device"].append(environment)
            if output:
                run("pull", remote_bayer, str(args.output / f"{name}.f32"))
                shell("rm", remote_bayer)

    for variant in variants:
        samples = variant["samples"]
        variant["summary"] = {
            key: distribution([sample[key] for sample in samples])
            for key in samples[0] if key != "peak_rss_kib"
        }
        variant["summary"]["peak_rss_kib"] = max(sample["peak_rss_kib"] for sample in samples)
    result = {
        "model": shell("getprop", "ro.product.model").strip(),
        "android": shell("getprop", "ro.build.version.release").strip(),
        "raw_inputs": inputs,
        "warmup_per_group": args.warmup,
        "samples_per_group": args.samples,
        "groups": args.groups,
        "variants": variants,
    }
    (args.output / "benchmark.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    for variant in variants:
        print(variant["name"], json.dumps(variant["summary"]))


if __name__ == "__main__":
    main()
