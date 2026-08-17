#!/usr/bin/env python3

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys


TOOL_ROOT = Path(__file__).resolve().parent
TOOL_BUILD_DIR = TOOL_ROOT / "build"
TOOL_INCLUDE_DIR = TOOL_ROOT / "include"
TOOL_COMMON_FLAGS = [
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
TOOL_PROGRAM_SOURCES = [
    TOOL_ROOT / "src" / "kv.c",
    TOOL_ROOT / "src" / "command.c",
    TOOL_ROOT / "src" / "main.c",
]
TOOL_TESTS = {
    "kv_test": [TOOL_ROOT / "tests" / "kv_test.c", TOOL_ROOT / "src" / "kv.c"],
    "command_test": [
        TOOL_ROOT / "tests" / "command_test.c",
        TOOL_ROOT / "src" / "command.c",
    ],
    "process_test": [TOOL_ROOT / "tests" / "process_test.c"],
}


def tool_run_command(arguments, *, environment=None):
    subprocess.run(arguments, cwd=TOOL_ROOT, env=environment, check=True)


def tool_compile(output, sources, *, sanitized=False):
    arguments = ["gcc", *TOOL_COMMON_FLAGS, f"-I{TOOL_INCLUDE_DIR}"]
    if sanitized:
        arguments.extend(
            [
                "-O1",
                "-g",
                "-fno-omit-frame-pointer",
                "-fsanitize=address,undefined",
            ]
        )
    else:
        arguments.extend(["-O2", "-g"])

    arguments.extend(str(source) for source in sources)
    arguments.extend(["-o", str(output)])
    tool_run_command(arguments)


def tool_build(*, sanitized=False):
    TOOL_BUILD_DIR.mkdir(exist_ok=True)
    suffix = "-sanitized" if sanitized else ""
    executable = TOOL_BUILD_DIR / f"kv{suffix}"
    tool_compile(executable, TOOL_PROGRAM_SOURCES, sanitized=sanitized)
    return executable


def tool_test():
    for sanitized in (False, True):
        executable = tool_build(sanitized=sanitized)
        suffix = "-sanitized" if sanitized else ""
        environment = os.environ.copy()
        if sanitized:
            environment["ASAN_OPTIONS"] = "detect_leaks=1:halt_on_error=1"
            environment["UBSAN_OPTIONS"] = "halt_on_error=1"

        for name, sources in TOOL_TESTS.items():
            test_executable = TOOL_BUILD_DIR / f"{name}{suffix}"
            tool_compile(test_executable, sources, sanitized=sanitized)
            arguments = [str(test_executable)]
            if name == "process_test":
                arguments.append(str(executable))
            tool_run_command(arguments, environment=environment)


def tool_read_response(process):
    response = process.stdout.readline()
    if response == "":
        raise RuntimeError("kv exited before sending a response")
    return response.rstrip("\n")


def tool_send(process, command):
    process.stdin.write(f"{command}\n")
    process.stdin.flush()
    return tool_read_response(process)


def tool_stop(process):
    if process.poll() is None:
        process.terminate()
    try:
        process.wait(timeout=2)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()


def tool_seed(process, seed_path):
    with seed_path.open(encoding="utf-8") as seed_file:
        for seed_line in seed_file:
            command = seed_line.rstrip("\r\n")
            if not command.strip():
                continue

            response = tool_send(process, command)
            if response == "OK" or response.startswith("VALUE "):
                continue

            print(response)
            tool_stop(process)
            return False
    return True


def tool_run(seed_path=None):
    executable = tool_build()
    process = subprocess.Popen(
        [str(executable)],
        cwd=TOOL_ROOT,
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        text=True,
        bufsize=1,
    )

    try:
        if seed_path is not None and not tool_seed(process, seed_path):
            return 1

        while process.poll() is None:
            try:
                command = input("kv> ")
            except EOFError:
                process.stdin.close()
                break

            if not command.strip():
                continue

            response = tool_send(process, command)
            print(response)
            if response == "BYE":
                break

        return process.wait()
    except (KeyboardInterrupt, BrokenPipeError, RuntimeError) as error:
        print(f"tool.py: {error}", file=sys.stderr)
        tool_stop(process)
        return 1


def tool_clean():
    shutil.rmtree(TOOL_BUILD_DIR, ignore_errors=True)


def tool_main():
    parser = argparse.ArgumentParser()
    subparsers = parser.add_subparsers(dest="command", required=True)
    subparsers.add_parser("build")
    subparsers.add_parser("test")
    subparsers.add_parser("clean")
    run_parser = subparsers.add_parser("run")
    run_parser.add_argument("--seed", type=Path)
    arguments = parser.parse_args()

    if arguments.command == "build":
        tool_build()
        return 0
    if arguments.command == "test":
        tool_test()
        return 0
    if arguments.command == "run":
        return tool_run(arguments.seed)

    tool_clean()
    return 0


if __name__ == "__main__":
    raise SystemExit(tool_main())
