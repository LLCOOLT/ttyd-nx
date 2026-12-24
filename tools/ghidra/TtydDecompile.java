// Writes Ghidra's decompiled C for functions, for tools/draft.py.
// Args: list <out_file> <address>...   one file with every requested function
//       all <out_dir>                    <out_dir>/<address>.c for every function
//@category TTYD

import java.io.File;
import java.io.PrintWriter;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Set;
import java.util.TreeSet;
import java.util.concurrent.atomic.AtomicInteger;

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileOptions;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.decompiler.parallel.DecompilerCallback;
import ghidra.app.decompiler.parallel.ParallelDecompiler;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Program;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.util.task.TaskMonitor;

public class TtydDecompile extends GhidraScript {

	private static final int TIMEOUT_SECS = 300;

	private static void configure(DecompInterface d, Program p) {
		DecompileOptions o = new DecompileOptions();
		o.grabFromProgram(p);
		d.setOptions(o);
		d.toggleCCode(true);
		d.toggleSyntaxTree(false);
		d.setSimplificationStyle("decompile");
	}

	private static String csvName(Function f) {
		String c = f.getComment();
		return c != null && c.startsWith("csv: ") ? c.substring(5) : "";
	}

	private static String describe(Function f) {
		String mangled = csvName(f);
		String s = String.format("0x%s  %s", f.getEntryPoint(), f.getName(true));
		if (!mangled.isEmpty() && !mangled.equals(f.getName())) {
			s += "  (" + mangled + ")";
		}
		return s;
	}

	static String render(Function f, DecompileResults res, TaskMonitor monitor) {
		StringBuilder sb = new StringBuilder();
		sb.append("// ").append(describe(f)).append("  size 0x")
				.append(Long.toHexString(f.getBody().getNumAddresses())).append('\n');
		if (res != null && res.decompileCompleted()) {
			sb.append(res.getDecompiledFunction().getC());
		}
		else {
			sb.append("// decompilation failed: ")
					.append(res == null ? "no result" : res.getErrorMessage()).append('\n');
		}
		Set<Function> callees = new TreeSet<>(
			(a, b) -> a.getEntryPoint().compareTo(b.getEntryPoint()));
		callees.addAll(f.getCalledFunctions(monitor));
		if (!callees.isEmpty()) {
			sb.append("// callees:\n");
			for (Function c : callees) {
				Function target = c.isThunk() ? c.getThunkedFunction(true) : null;
				String line;
				if (target != null && target.isExternal()) {
					line = String.format("0x%s  %s  (import via PLT)", c.getEntryPoint(),
						target.getName(true).replace("<EXTERNAL>::", ""));
				}
				else if (c.isExternal()) {
					line = "import  " + c.getName(true).replace("<EXTERNAL>::", "");
				}
				else {
					line = describe(c);
				}
				sb.append("//   ").append(line).append('\n');
			}
		}
		return sb.toString();
	}

	@Override
	public void run() throws Exception {
		String[] args = getScriptArgs();
		if (args[0].equals("list")) {
			DecompInterface d = new DecompInterface();
			configure(d, currentProgram);
			d.openProgram(currentProgram);
			try (PrintWriter w = new PrintWriter(new File(args[1]), StandardCharsets.UTF_8)) {
				for (int i = 2; i < args.length; i++) {
					Function f = getFunctionAt(toAddr(Long.parseUnsignedLong(args[i], 16)));
					if (f == null) {
						w.println("// 0x" + args[i] + ": no function here\n");
						continue;
					}
					w.println(render(f, d.decompileFunction(f, TIMEOUT_SECS, monitor), monitor));
				}
			}
			d.dispose();
			return;
		}

		File outDir = new File(args[1]);
		outDir.mkdirs();
		AtomicInteger done = new AtomicInteger();
		AtomicInteger failed = new AtomicInteger();
		DecompilerCallback<Void> cb = new DecompilerCallback<>(currentProgram,
			d -> configure(d, currentProgram)) {
			@Override
			public Void process(DecompileResults res, TaskMonitor m) throws Exception {
				Function f = res.getFunction();
				if (!res.decompileCompleted()) {
					failed.incrementAndGet();
				}
				File out = new File(outDir, "0x" + f.getEntryPoint() + ".c");
				try (PrintWriter w = new PrintWriter(out, StandardCharsets.UTF_8)) {
					w.print(render(f, res, m));
				}
				int n = done.incrementAndGet();
				if (n % 2000 == 0) {
					println("decompiled " + n);
				}
				return null;
			}
		};
		cb.setTimeout(TIMEOUT_SECS);
		List<Function> fns = new ArrayList<>();
		for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
			MemoryBlock b = getMemoryBlock(f.getEntryPoint());
			if (b != null && b.isExecute()) { // not the placeholders for imports
				fns.add(f);
			}
		}
		try {
			ParallelDecompiler.decompileFunctions(cb, fns, monitor);
		}
		finally {
			cb.dispose();
		}
		println("decompiled " + done.get() + " functions, " + failed.get() + " failed");
	}
}
