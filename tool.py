#!/usr/bin/env python3

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys


ROOT = Path(__file__).resolve().parent
BUILD_DIR = ROOT / "build"
INCLUDE_DIR = ROOT / "include"
COMMON_FLAGS = [
    "-std=c23",
    "-Wall",
    "-Wextra",
    "-Wpedantic",
    "-Werror",
    "-Wconversion",
    "-Wshadow",
    "-Wswitch-enum",
    "-Wstrict-prototypes",
    "-Wmissing-prototypes",
]
PROGRAM_SOURCES = [ROOT / "src" / "kv.c", ROOT / "src" / "main.c"]


def run_command(arguments, *, environment=None):
    subprocess.run(arguments, cwd=ROOT, env=environment, check=True)


def compile_program(output, sources, *, sanitized=False):
    arguments = ["gcc", *COMMON_FLAGS, f"-I{INCLUDE_DIR}"]
    if sanitized:
        arguments.extend(
            ["-O1", "-g", "-fno-omit-frame-pointer", "-fsanitize=address,undefined"]
        )
    else:
        arguments.extend(["-O2", "-g"])

    arguments.extend(str(source) for source in sources)
    arguments.extend(["-o", str(output)])
    run_command(arguments)


def build(*, sanitized=False):
    BUILD_DIR.mkdir(exist_ok=True)
    suffix = "-sanitized" if sanitized else ""
    executable = BUILD_DIR / f"kv{suffix}"
    compile_program(executable, PROGRAM_SOURCES, sanitized=sanitized)
    return executable


def test():
    for sanitized in (False, True):
        executable = build(sanitized=sanitized)
        suffix = "-sanitized" if sanitized else ""
        store_test = BUILD_DIR / f"kv-test{suffix}"
        stress_test = BUILD_DIR / f"stress-test{suffix}"
        compile_program(
            store_test,
            [ROOT / "tests" / "kv_test.c", ROOT / "src" / "kv.c"],
            sanitized=sanitized,
        )
        compile_program(
            stress_test,
            [ROOT / "tests" / "stress_test.c", ROOT / "src" / "kv.c"],
            sanitized=sanitized,
        )

        environment = os.environ.copy()
        if sanitized:
            environment["ASAN_OPTIONS"] = "detect_leaks=1:halt_on_error=1"
            environment["UBSAN_OPTIONS"] = "halt_on_error=1"

        run_command([str(store_test)], environment=environment)
        run_command([str(stress_test)], environment=environment)
        run_command(
            [
                sys.executable,
                str(ROOT / "tests" / "cli_test.py"),
                str(executable),
                str(Path(__file__).resolve()),
            ],
            environment=environment,
        )


def read_response(process):
    response = process.stdout.readline()
    if response == "":
        raise RuntimeError("kv exited before sending a response")
    return response.rstrip("\n")


def send(process, command):
    process.stdin.write(f"{command}\n")
    process.stdin.flush()
    return read_response(process)


def stop(process):
    if process.poll() is None:
        process.terminate()
    try:
        process.wait(timeout=2)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()


def seed(process, commands):
    for command in commands:
        response = send(process, command)
        if response == "OK" or response.startswith("VALUE "):
            continue
        print(response)
        return False
    return True


def run(seed_path=None):
    commands = []
    if seed_path is not None:
        try:
            commands = [
                line for line in seed_path.read_text(encoding="utf-8").splitlines() if line.strip()
            ]
        except (OSError, UnicodeError) as error:
            print(f"tool.py: cannot read seed file: {error}", file=sys.stderr)
            return 1

    executable = build()
    process = subprocess.Popen(
        [str(executable)],
        cwd=ROOT,
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        text=True,
        bufsize=1,
    )

    try:
        if not seed(process, commands):
            return 1

        while process.poll() is None:
            try:
                command = input("kv> ")
            except EOFError:
                process.stdin.close()
                break

            if not command.strip():
                continue

            response = send(process, command)
            print(response)
            if response == "BYE":
                break

        return process.wait()
    except (KeyboardInterrupt, BrokenPipeError, RuntimeError) as error:
        print(f"tool.py: {error}", file=sys.stderr)
        return 1
    finally:
        if process.poll() is None:
            stop(process)


def clean():
    shutil.rmtree(BUILD_DIR, ignore_errors=True)


def main():
    parser = argparse.ArgumentParser()
    subparsers = parser.add_subparsers(dest="command", required=True)
    subparsers.add_parser("build")
    subparsers.add_parser("test")
    subparsers.add_parser("clean")
    run_parser = subparsers.add_parser("run")
    run_parser.add_argument("--seed", type=Path)
    arguments = parser.parse_args()

    if arguments.command == "build":
        build()
        return 0
    if arguments.command == "test":
        test()
        return 0
    if arguments.command == "run":
        return run(arguments.seed)

    clean()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
