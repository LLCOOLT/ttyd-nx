# Tools

Scripts for setup, building, checking and reporting. Run them from the repository root. Build steps are in [docs/BUILDING.md](../docs/BUILDING.md), which also shows [how to find a function's address](../docs/BUILDING.md#checking-one-function).

| Command | What it does |
|---|---|
| `python tools/setup.py` | Checks your copy of the game's `main` and prepares it for the build |
| `python tools/setup.py --tables` | Makes `build/tables/vtables.csv` and `script_api.csv` from the 1.0.1 executable, for the tools that read them |
| `bash tools/gate.sh` | Builds what has changed and checks every matched function. The line that starts with `GATE` is the result |
| `python tools/refcheck.py` | Compares what the matched functions refer to (variables, tables, callees), not only their instructions. With `--gate`, as `tools/gate.sh` runs it, only the cases in `data/known_reference_issues.csv` are allowed |
| `python tools/check_repo.py` | Checks documents, tables and writing rules without game files. It fails when a count is higher than in `check_repo_baseline.json` |
| `python tools/check_offsets.py` | Compares the offsets and sizes in the comments of `include/` with the compiler's layout. Needs libclang 13.0.0 |
| `python tools/quick.py <address>` | Checks one function in seconds after a change. Needs one finished build |
| `python tools/check.py -f <mangled name or address>` | Side-by-side diff of one function |
| `python tools/check.py --promote` | Marks functions that now match as `O`. Only needed after a function went back to `U` |
| `python tools/disasm.py <mangled name or address>` | Disassembles a function of the original, with callee names, strings and GOT targets |
| `python tools/xref.py <mangled name or address>` | Lists what refers to a function in the original: callers, tail calls, address-takers and vtable slots |
| `python configure.py --cc-cache DIR` | Keeps compiled files in `DIR` and uses them again when nothing they depend on changed. Several checkouts can share one. `--cc-cache ''` turns it off |
| `python tools/draft.py <name or address>` | Prints Ghidra's decompiled C of a function of the original. Needs Ghidra ([docs/BUILDING.md](../docs/BUILDING.md)) |
| `python tools/progress.py` | Prints how much of the code matches, by status |
| `python tools/progress_map.py` | Draws the progress map (`docs/progress.svg`, `build/progress.html`) |
| `python tools/units.py` | Works out which functions share a source file and writes `data/units.csv` |
| `python tools/vermap.py` | Maps the functions of 1.0.0 to those of 1.0.1 |
| `python tools/vershift.py to101 <address>` | Translates a 1.0.0 address to 1.0.1; `to100` goes the other way |
| `python tools/update_readme.py` | Refreshes the README figures and the progress map. `--check` only says whether the README figures are up to date |
