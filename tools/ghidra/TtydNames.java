// Applies names from functions.csv. Used by tools/draft.py at setup and whenever
// functions.csv changes; only functions whose name changed are touched.
// Args: <functions.csv> <classes.csv> [force]   (force: re-apply every name)
//
// Each named function gets:
//   - a global label with the name as written in functions.csv (the mangled name);
//   - the demangled name, namespace and parameter types from Ghidra's GNU demangler;
//   - a plate comment "csv: <name>", which records what was applied.
// Every run also labels the vtables in classes.csv ("<Class>::vtable" at the address point
// that constructors store) and gives imported member functions their "this" parameter.
//@category TTYD

import java.io.BufferedReader;
import java.io.FileReader;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

import ghidra.app.cmd.label.DemanglerCmd;
import ghidra.app.script.GhidraScript;
import ghidra.app.util.NamespaceUtils;
import ghidra.app.util.demangler.DemanglerOptions;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Function.FunctionUpdateType;
import ghidra.program.model.listing.Parameter;
import ghidra.program.model.listing.GhidraClass;
import ghidra.program.model.listing.Library;
import ghidra.program.model.listing.VariableUtilities;
import ghidra.program.model.symbol.Namespace;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SymbolTable;

public class TtydNames extends GhidraScript {

	private static final String MARK = "csv: ";

	@Override
	public void run() throws Exception {
		String csv = getScriptArgs()[0];
		List<List<String>> classRows = readCsv(getScriptArgs()[1]);
		Set<String> classes = new HashSet<>();
		for (List<String> row : classRows) {
			classes.add(row.get(0));
		}
		boolean force = getScriptArgs().length > 2 && getScriptArgs()[2].equals("force");
		SymbolTable st = currentProgram.getSymbolTable();
		DemanglerOptions opts = new DemanglerOptions();
		opts.setDoDisassembly(false);
		opts.setApplySignature(true);
		// The demangler would set "__cdecl", which AArch64 does not define; keep the default.
		opts.setApplyCallingConvention(false);

		int same = 0, changed = 0, cleared = 0, missing = 0, plain = 0;
		try (BufferedReader r = new BufferedReader(new FileReader(csv))) {
			String line = r.readLine(); // header
			while ((line = r.readLine()) != null) {
				monitor.checkCancelled();
				String[] f = line.split(",", -1);
				Address a = toAddr(Long.parseUnsignedLong(f[0].substring(2), 16));
				String name = f[3].trim();
				Function fn = getFunctionAt(a);
				if (fn == null) {
					missing++;
					continue;
				}
				String plate = fn.getComment();
				String applied = plate != null && plate.startsWith(MARK)
						? plate.substring(MARK.length())
						: "";
				if (applied.equals(name) && !force) {
					same++;
					continue;
				}
				// Undo the previous name.
				if (!applied.isEmpty()) {
					for (Symbol s : st.getSymbols(a)) {
						if (!s.isPrimary() && s.getName().equals(applied)) {
							s.delete();
						}
					}
					fn.setName(null, SourceType.DEFAULT);
					fn.setParentNamespace(currentProgram.getGlobalNamespace());
					fn.updateFunction(null, null, new ArrayList<Parameter>(),
						FunctionUpdateType.DYNAMIC_STORAGE_ALL_PARAMS, true, SourceType.DEFAULT);
					fn.setComment(null);
				}
				if (name.isEmpty()) {
					cleared += applied.isEmpty() ? 0 : 1;
					continue;
				}
				boolean ok = false;
				if (name.startsWith("_Z")) {
					Symbol label = st.createLabel(a, name, SourceType.IMPORTED);
					DemanglerCmd cmd = new DemanglerCmd(a, name, opts);
					ok = cmd.applyTo(currentProgram, monitor) && cmd.getResult() != null;
					if (!ok) {
						label.delete();
					}
					else {
						fixConvention(fn, name, classes);
					}
				}
				if (!ok) {
					for (Symbol s : st.getSymbols(a)) {
						if (!s.isPrimary() && s.getName().equals(name)) {
							s.delete();
						}
					}
					try {
						fn.setName(name, SourceType.IMPORTED);
					}
					catch (Exception e) {
						println("cannot name " + a + " " + name + ": " + e.getMessage());
					}
					plain++;
				}
				fn.setComment(MARK + name);
				changed++;
			}
		}
		println(String.format("names: %d unchanged, %d applied (%d not demangled), %d cleared, %d not functions",
			same, changed, plain, cleared, missing));

		// Imports: Ghidra's demangler analyzer named them; fix "this" the same way.
		int imports = 0;
		for (Function fn : currentProgram.getFunctionManager().getExternalFunctions()) {
			String mangled = fn.getExternalLocation().getOriginalImportedName();
			if (mangled == null) {
				mangled = fn.getName();
			}
			if (mangled.startsWith("_Z") && !(fn.getParentNamespace() instanceof Library)) {
				fixConvention(fn, mangled, classes);
				imports++;
			}
		}

		// Vtables, at the address point (after offset-to-top and the typeinfo pointer).
		int vtables = 0;
		for (List<String> row : classRows) {
			String cls = row.get(0);
			if (row.size() < 6 || row.get(5).isEmpty() || cls.contains("<") || cls.contains("(")) {
				continue; // "::" inside template arguments or lambda names would split wrongly
			}
			Namespace ns = NamespaceUtils.createNamespaceHierarchy(cls,
				currentProgram.getGlobalNamespace(), currentProgram, SourceType.IMPORTED);
			for (String vt : row.get(5).split("\\|")) {
				String[] parts = vt.split("@");
				Address ap = toAddr(Long.parseUnsignedLong(parts[0].substring(2), 16) + 16);
				String label = parts[1].equals("0") ? "vtable" : "vtable_" + parts[1];
				if (st.getSymbol(label, ap, ns) == null) {
					st.createLabel(ap, label, ns, SourceType.IMPORTED).setPrimary();
				}
				vtables++;
			}
		}
		println(String.format("imports given a convention: %d, vtables labelled: %d", imports, vtables));
	}

	/**
	 * Itanium names do not say whether a function is a class member or a namespace function,
	 * and Ghidra's demangler guesses "__thiscall" for anything in a namespace. Decide here:
	 * a member when the scope is a class in classes.csv, the function is a constructor,
	 * destructor or const-qualified (_ZNK), or the innermost scope is not a lower-case
	 * name (the game's namespaces are lower case: wld::fld, math, snd; its classes and
	 * AngelScript's are not: NpcHandle, Vec3, asCString, templates, lambdas). A static
	 * member function is shown with a "this" it does not have.
	 */
	private void fixConvention(Function fn, String mangled, Set<String> classes)
			throws Exception {
		Namespace ns = fn.getParentNamespace();
		if (ns.isGlobal()) {
			if (fn.getCallingConventionName() == null ||
				currentProgram.getCompilerSpec()
						.getCallingConvention(fn.getCallingConventionName()) == null) {
				fn.setCallingConvention(Function.DEFAULT_CALLING_CONVENTION_STRING);
			}
			return;
		}
		String scope = ns.getName(true).replace("<EXTERNAL>::", "");
		String last = ns.getName();
		String name = fn.getName();
		boolean member = classes.contains(scope) || mangled.startsWith("_ZNK") ||
			name.equals(last) || name.equals("~" + last) || !last.matches("[a-z0-9_]+");
		if (member) {
			// A class namespace gives "this" the class's (empty) structure type.
			if (!(ns instanceof GhidraClass)) {
				NamespaceUtils.convertNamespaceToClass(ns);
			}
			VariableUtilities.findOrCreateClassStruct(fn);
		}
		fn.setCallingConvention(member ? "__thiscall" : Function.DEFAULT_CALLING_CONVENTION_STRING);
	}

	/** Rows of a CSV file without its header (fields may be quoted and contain commas). */
	private static List<List<String>> readCsv(String path) throws Exception {
		List<List<String>> rows = new ArrayList<>();
		try (BufferedReader r = new BufferedReader(new FileReader(path))) {
			String line = r.readLine();
			while ((line = r.readLine()) != null) {
				List<String> row = new ArrayList<>();
				StringBuilder sb = new StringBuilder();
				boolean quoted = false;
				for (int i = 0; i < line.length(); i++) {
					char c = line.charAt(i);
					if (quoted && c == '"' && i + 1 < line.length() && line.charAt(i + 1) == '"') {
						sb.append('"');
						i++;
					}
					else if (c == '"') {
						quoted = !quoted;
					}
					else if (c == ',' && !quoted) {
						row.add(sb.toString());
						sb.setLength(0);
					}
					else {
						sb.append(c);
					}
				}
				row.add(sb.toString());
				rows.add(row);
			}
		}
		return rows;
	}
}
