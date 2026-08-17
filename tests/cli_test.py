#!/usr/bin/env python3

from pathlib import Path
import subprocess
import sys
import tempfile


def run(executable, commands):
    result = subprocess.run(
        [executable],
        input=commands,
        text=True,
        capture_output=True,
        check=False,
    )
    assert result.returncode == 0, result
    assert result.stderr == "", result.stderr
    return result.stdout.splitlines()


def test_commands(executable):
    output = run(
        executable,
        "SET alpha one\nGET alpha\nSET alpha two\nDELETE alpha\nGET alpha\nEXIT\n",
    )
    assert output == ["OK", "VALUE one", "ERROR key exists", "OK", "NOT FOUND", "BYE"]


def test_case_and_errors(executable):
    output = run(executable, "set alpha one\nUNKNOWN\ngEt alpha\neXiT\n")
    assert output == [
        "OK",
        "ERROR unknown command",
        "VALUE one",
        "BYE",
    ]


def test_stats(executable):
    output = run(
        executable,
        "STATS\nSET a one\nGET a\nGET missing\nDELETE a\nSTATS\nEXIT\n",
    )
    assert output == [
        "STATS entries=0 capacity=256 lookups=0",
        "OK",
        "VALUE one",
        "NOT FOUND",
        "OK",
        "STATS entries=0 capacity=256 lookups=2",
        "BYE",
    ]


def test_arities_and_blank_lines(executable):
    commands = "\nSET key\nSET key value extra\nGET\nGET key extra\nDELETE\nDELETE key extra\nEXIT now\nEXIT\n"
    output = run(executable, commands)
    assert output == ["ERROR wrong number of arguments"] * 7 + ["BYE"]


def test_embedded_nul(executable):
    output = run(executable, "EXIT\0junk\nGET alpha\nEXIT\n")
    assert output == ["ERROR invalid input", "NOT FOUND", "BYE"]


def test_line_limit(executable):
    accepted_key = "a" * 4085
    assert run(executable, f"SET {accepted_key} value\nEXIT\n") == ["OK", "BYE"]

    rejected_key = "a" * 4086
    output = run(executable, f"SET {rejected_key} value\nGET alpha\nEXIT\n")
    assert output == ["ERROR input too long", "NOT FOUND", "BYE"]


def test_eof(executable):
    assert run(executable, "") == []


def test_missing_seed(tool):
    with tempfile.TemporaryDirectory() as directory:
        missing = Path(directory) / "missing"
        result = subprocess.run(
            [sys.executable, tool, "run", "--seed", str(missing)],
            text=True,
            capture_output=True,
            check=False,
        )
    assert result.returncode == 1, result
    assert result.stdout == "", result.stdout
    assert "cannot read seed file" in result.stderr, result.stderr
    assert "Traceback" not in result.stderr, result.stderr


def main():
    if len(sys.argv) != 3:
        raise SystemExit("usage: cli_test.py EXECUTABLE TOOL")

    test_commands(sys.argv[1])
    test_case_and_errors(sys.argv[1])
    test_stats(sys.argv[1])
    test_arities_and_blank_lines(sys.argv[1])
    test_embedded_nul(sys.argv[1])
    test_line_limit(sys.argv[1])
    test_eof(sys.argv[1])
    test_missing_seed(sys.argv[2])


if __name__ == "__main__":
    main()
