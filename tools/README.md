# Tools

Scripts for setup, building, checking and reporting. Run them from the repository root. Build steps are in [docs/BUILDING.md](../docs/BUILDING.md).

| Command | What it does |
|---|---|
| `python tools/setup.py` | Checks your copy of the game's `main` and prepares it for the build |
| `python tools/setup.py --tables` | Makes `build/tables/vtables.csv` and `script_api.csv` from the 1.0.1 executable, for the tools that read them |
| `bash tools/gate.sh` | Rebuilds everything and checks every matched function. The last line is the result |
| `python tools/refcheck.py` | Compares what the matched functions refer to (variables, tables, callees), not only their instructions |
| `python tools/check_repo.py` | Checks documents, tables and writing rules without game files. It fails when a count is higher than in `check_repo_baseline.json` |
| `python tools/check_offsets.py` | Compares the offsets and sizes in the comments of `include/` with the compiler's layout. Needs libclang 13.0.0 |
| `python tools/quick.py <address>` | Checks one function in seconds, without a full build |
| `python tools/check.py -f <name or address>` | Side-by-side diff of one function |
| `python tools/check.py --promote` | Marks functions that now match as `O` |
| `python tools/disasm.py <name or address>` | Disassembles a function of the original, with callee names, strings and GOT targets |
| `python tools/xref.py <name or address>` | Lists what refers to a function in the original: callers, tail calls, address-takers and vtable slots |
| `python configure.py --cc-cache DIR` | Shares a compile cache between worktrees, so a rebuild after a rebase skips unchanged units. `--cc-cache ''` turns it off. |
| `python tools/update_readme.py` | Refreshes the README figures and the progress map. `--check` only says whether the README figures are up to date |

The tools for matching work are described in [](../).
