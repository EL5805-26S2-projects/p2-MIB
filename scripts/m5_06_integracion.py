#!/usr/bin/env python3
"""Runner de la matriz de integración M5-06.

Generado por: Codex (OpenAI)
Guiado por: Mariano Mora
Razón guía: automatizar corridas de micrófono/archivo y validar la Fs negociada,
  la adquisición y los contadores de pérdida/xrun sin atribuir resultados no
  observados.
"""

from __future__ import annotations

import argparse
import csv
import math
import os
import struct
import subprocess
import sys
import tempfile
import time
import wave
from pathlib import Path


SAMPLE_RATES = (44100, 48000, 96000)
BACKENDS = ("pipewire", "jack")
SOURCES = ("microphone", "file")


def write_tone(path: Path, sample_rate: int, seconds: int) -> None:
    """Create a mono PCM test tone without third-party Python packages."""
    frames = sample_rate * seconds
    with wave.open(str(path), "wb") as output:
        output.setnchannels(1)
        output.setsampwidth(2)
        output.setframerate(sample_rate)
        chunk_size = 65536
        for first in range(0, frames, chunk_size):
            end = min(first + chunk_size, frames)
            samples = bytearray()
            for index in range(first, end):
                phase = 2.0 * math.pi * 1000 * index / sample_rate
                value = int(10000 * math.sin(phase))
                samples.extend(struct.pack("<h", value))
            output.writeframesraw(samples)


def pw_top_errors(client: str) -> list[int]:
    try:
        result = subprocess.run(
            ["pw-top", "--batch-mode", "--iterations", "1"],
            capture_output=True,
            text=True,
            timeout=3,
            check=False,
        )
    except (OSError, subprocess.TimeoutExpired):
        return []
    errors = []
    for line in result.stdout.splitlines():
        columns = line.split()
        if len(columns) >= 10 and (
            client in columns[-1] or columns[-1] == "pds_spec"
        ):
            try:
                errors.append(int(columns[8]))
            except ValueError:
                continue
    return errors


def evaluate_capture(path: Path, expected_rate: int, duration: int) -> dict[str, str]:
    result = {
        "actual_sample_rates": "",
        "block_sizes": "",
        "processed_delta": "",
        "dropped_delta": "",
        "xrun_delta": "n/a",
        "capture_result": "FAIL",
        "capture_reason": "capture CSV missing or empty",
    }
    if not path.exists():
        return result

    with path.open(newline="", encoding="utf-8") as stream:
        rows = list(csv.DictReader(stream))
    if len(rows) < 2:
        result["capture_reason"] = "fewer than two status samples"
        return result

    rates = sorted({int(row["sample_rate"]) for row in rows})
    blocks = sorted({int(row["block_size"]) for row in rows})
    processed = [int(row["processed_frames"]) for row in rows]
    dropped = [int(row["dropped_frames"]) for row in rows]
    result["actual_sample_rates"] = ";".join(map(str, rates))
    result["block_sizes"] = ";".join(map(str, blocks))
    result["processed_delta"] = str(processed[-1] - processed[0])
    result["dropped_delta"] = str(dropped[-1] - dropped[0])

    xrun_rows = [row for row in rows if int(row["counts_xruns"]) != 0]
    if xrun_rows:
        xruns = [int(row["xruns"]) for row in xrun_rows]
        result["xrun_delta"] = str(xruns[-1] - xruns[0])

    reasons = []
    if rates != [expected_rate]:
        reasons.append(f"negotiated Fs {rates}, expected {expected_rate}")
    if len(blocks) != 1 or blocks[0] <= 0:
        reasons.append(f"block size changed or invalid: {blocks}")
    measured_rate = rates[0] if rates else expected_rate
    minimum_frames = measured_rate * duration * 7 // 10
    if processed[-1] - processed[0] < minimum_frames:
        reasons.append("processed-frame delta below 70% of expected duration")
    if dropped[-1] != dropped[0]:
        reasons.append("dropped-frame counter increased")
    if xrun_rows and int(xrun_rows[-1]["xruns"]) != int(xrun_rows[0]["xruns"]):
        reasons.append("xrun counter increased")
    if reasons:
        result["capture_reason"] = "; ".join(reasons)
    else:
        result["capture_result"] = "PASS"
        result["capture_reason"] = "rate, block, progress and counters valid"
    return result


def run_case(
    executable: Path,
    output_dir: Path,
    backend: str,
    source: str,
    sample_rate: int,
    duration: int,
    tone_paths: dict[int, Path],
    jack_via_pw: bool,
) -> dict[str, str]:
    case = f"{backend}-{source}-{sample_rate}"
    client = f"m5_50_{backend[:2]}_{source[:2]}_{sample_rate}"
    capture_path = output_dir / f"{case}.capture.csv"
    stdout_path = output_dir / f"{case}.stdout.txt"
    stderr_path = output_dir / f"{case}.stderr.txt"
    command = [str(executable)]
    if backend == "pipewire":
        command.append("--pipewire")
    else:
        command.append("--jack")
        if jack_via_pw:
            command.insert(0, "pw-jack")
    command.extend(
        [
            "--client",
            client,
            "--capture-log",
            str(capture_path),
            "--capture-duration",
            str(duration),
        ]
    )
    if source == "file":
        command.extend(["--files", str(tone_paths[sample_rate])])

    environment = os.environ.copy()
    environment["QT_QPA_PLATFORM"] = "offscreen"
    started = time.monotonic()
    server_error_snapshots: list[int] = []
    return_code = -1
    try:
        with stdout_path.open("w", encoding="utf-8") as stdout, stderr_path.open(
            "w", encoding="utf-8"
        ) as stderr:
            process = subprocess.Popen(
                command,
                stdout=stdout,
                stderr=stderr,
                env=environment,
            )
            while process.poll() is None:
                observed_errors = pw_top_errors(client)
                if observed_errors:
                    server_error_snapshots.append(max(observed_errors))
                time.sleep(1)
            return_code = process.wait(timeout=5)
    except (OSError, subprocess.TimeoutExpired) as error:
        stderr_path.write_text(f"Runner error: {error}\n", encoding="utf-8")

    result = {
        "backend": backend,
        "server_mode": (
            "pw-jack bridge" if backend == "jack" and jack_via_pw else backend
        ),
        "source": source,
        "requested_sample_rate": str(sample_rate),
        "duration_s": str(duration),
        "process_exit": str(return_code),
        "wall_time_s": f"{time.monotonic() - started:.1f}",
        "pw_top_err_start": (
            str(server_error_snapshots[0]) if server_error_snapshots else "n/a"
        ),
        "pw_top_err_end": (
            str(server_error_snapshots[-1]) if server_error_snapshots else "n/a"
        ),
        "pw_top_err_delta": (
            str(server_error_snapshots[-1] - server_error_snapshots[0])
            if server_error_snapshots
            else "n/a"
        ),
        "capture_csv": capture_path.name if capture_path.exists() else "",
        "stdout_log": stdout_path.name,
        "stderr_log": stderr_path.name,
    }
    result.update(evaluate_capture(capture_path, sample_rate, duration))
    if return_code != 0:
        result["capture_result"] = "FAIL"
        log = stderr_path.read_text(encoding="utf-8", errors="replace").strip()
        result["capture_reason"] = f"application exit {return_code}: {log[-300:]}"
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, default=Path("builddir/pds_spec"))
    parser.add_argument(
        "--output-dir", type=Path, default=Path("doc/system_integration/results/m5-06")
    )
    parser.add_argument("--duration", type=int, default=15)
    parser.add_argument("--sample-rates", default="44100,48000,96000")
    parser.add_argument("--backends", default="pipewire,jack")
    parser.add_argument("--jack-via-pw", action="store_true")
    args = parser.parse_args()

    if args.duration < 5:
        parser.error("--duration must be at least 5 seconds for stable counters")
    rates = tuple(int(value) for value in args.sample_rates.split(","))
    backends = tuple(value.strip() for value in args.backends.split(","))
    if not rates or any(rate not in SAMPLE_RATES for rate in rates):
        parser.error(f"sample rates must be selected from {SAMPLE_RATES}")
    if not backends or any(backend not in BACKENDS for backend in backends):
        parser.error(f"backends must be selected from {BACKENDS}")
    executable = args.executable.resolve()
    if not executable.is_file():
        parser.error(f"application executable not found: {executable}")

    args.output_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="m5-06-tones-") as temporary:
        tone_paths = {}
        for rate in rates:
            path = Path(temporary) / f"tone-{rate}.wav"
            write_tone(path, rate, args.duration + 30)
            tone_paths[rate] = path
        results = [
            run_case(
                executable,
                args.output_dir,
                backend,
                source,
                rate,
                args.duration,
                tone_paths,
                args.jack_via_pw,
            )
            for backend in backends
            for rate in rates
            for source in SOURCES
        ]

    summary_path = args.output_dir / "m5-06-summary.csv"
    fields = list(results[0])
    with summary_path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=fields, lineterminator="\n")
        writer.writeheader()
        writer.writerows(results)
    passed = sum(row["capture_result"] == "PASS" for row in results)
    print(f"M5-06: {passed}/{len(results)} cases passed; summary: {summary_path}")
    for row in results:
        print(
            f"{row['backend']} {row['source']} {row['requested_sample_rate']} Hz: "
            f"{row['capture_result']} ({row['capture_reason']})"
        )
    return 0 if passed == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
