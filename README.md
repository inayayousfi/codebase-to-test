# kv

`kv` is a C23 in-memory key-value store with room for 256 entries. State lasts until the process exits. Keys and values are non-empty tokens separated by ASCII whitespace.

## Commands

- `SET KEY VALUE` stores a new key. It returns `ERROR key exists` when the key already exists.
- `GET KEY` returns `VALUE VALUE` or `NOT FOUND`.
- `DELETE KEY` returns `OK` or `NOT FOUND`.
- `RENAME OLD NEW` moves a value to a new key. It returns `NOT FOUND` when the old key is missing and `ERROR key exists` when the new key exists.
- `EXIT` returns `BYE` and stops the process.

Command names are case-insensitive.

Commands may contain at most 4095 bytes before the newline.

Errors use `ERROR REASON`. Possible reasons are `unknown command`, `wrong number of arguments`, `invalid input`, `input too long`, `out of memory`, `key exists`, and `store full`.

## Build and test

```sh
python3 tool.py build
python3 tool.py test
```

The test command runs C store tests and Python CLI tests normally, then repeats them against sanitizer builds.

## Run

```sh
python3 tool.py run
```

The Python runner provides the prompt. The C executable is available at `build/kv`.

A seed file contains one command per line:

```text
SET language C
SET standard C23
```

Start the process with that state:

```sh
python3 tool.py run --seed seed.txt
```

Successful seed responses stay hidden. Any failed seed command prints its response and stops startup.

Remove generated files with:

```sh
python3 tool.py clean
```
