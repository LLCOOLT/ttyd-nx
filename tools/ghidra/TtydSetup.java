// Pre-analysis script for tools/draft.py --setup.
// Args: <functions.csv>
// Tunes auto-analysis, then disassembles and creates every function in functions.csv
// with its exact bounds. Names are applied by TtydNames.java, which runs next.
//@category TTYD

import java.io.BufferedReader;
import java.io.FileReader;
import java.util.ArrayList;
import java.util.Iterator;
import java.util.List;

import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.symbol.SourceType;

public class TtydSetup extends GhidraScript {

	// Analyzers that are slow and add nothing once every function start and size is known.
	private static final String[] DISABLE = {
		"Function Start Search",
		"Function Start Search After Code",
		"Function Start Search After Data",
		"Aggressive Instruction Finder",
		"Create Address Tables",
		"Embedded Media",
		"Function ID",
		"Call Convention ID",
		"Stack", // stack variables in the listing; the decompiler finds its own
		"Condense Filler Bytes",
	};

	@Override
	public void run() throws Exception {
		String csv = getScriptArgs()[0];
		for (String name : DISABLE) {
			setAnalysisOption(currentProgram, name, "false");
		}
		// Off by default. It decompiles every function once to recover parameters, so that
		// calls to unnamed functions pass the right arguments in the drafts.
		setAnalysisOption(currentProgram, "Decompiler Parameter ID", "true");

		List<Address> starts = new ArrayList<>();
		List<Long> sizes = new ArrayList<>();
		AddressSet all = new AddressSet();
		try (BufferedReader r = new BufferedReader(new FileReader(csv))) {
			String line = r.readLine(); // header
			while ((line = r.readLine()) != null) {
				String[] f = line.split(",", -1);
				Address a = toAddr(Long.parseUnsignedLong(f[0].substring(2), 16));
				long size = Long.parseLong(f[2]);
				starts.add(a);
				sizes.add(size);
				all.add(a, a.add(size - 1));
			}
		}

		monitor.setMessage("Disassembling");
		DisassembleCommand dis = new DisassembleCommand(all, all, true);
		dis.enableCodeAnalysis(false); // analysis runs once, after all pre-scripts
		dis.applyTo(currentProgram, monitor);

		monitor.setMessage("Creating functions");
		FunctionManager fm = currentProgram.getFunctionManager();
		int created = 0, failed = 0;
		for (int i = 0; i < starts.size(); i++) {
			monitor.checkCancelled();
			Address a = starts.get(i);
			AddressSet body = new AddressSet(a, a.add(sizes.get(i) - 1));
			try {
				Function fn = fm.getFunctionAt(a);
				if (fn == null) {
					for (Iterator<Function> it = fm.getFunctionsOverlapping(body); it.hasNext();) {
						Function other = it.next();
						if (!other.getEntryPoint().equals(a)) {
							fm.removeFunction(other.getEntryPoint());
						}
					}
					fm.createFunction(null, a, body, SourceType.DEFAULT);
				}
				else {
					fn.setBody(body);
				}
				created++;
			}
			catch (Exception e) {
				failed++;
				println("cannot create function at " + a + ": " + e.getMessage());
			}
		}
		println("functions created: " + created + ", failed: " + failed);
	}
}
