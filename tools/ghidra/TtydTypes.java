// Gives the program the project's own types, for typed drafts (tools/draft.py --typed).
// Args: <types.json> <classes.csv> <vtables.csv>
//
// types.json comes from tools/typelayouts.py: every class, struct, union and enum in include/
// (and AngelScript's headers) with clang's exact layout. Each becomes a data type at the
// category of its namespace (wld::fld::npc::Npc -> /wld/fld/npc/Npc), which is where Ghidra
// keeps the class structures that "this" parameters point to, so those fill in. Types the
// demangler made for parameters (/Demangler/...) are replaced by ours of the same name.
//
// Layout: non-virtual bases are flattened into the class (their fields appear as the class's
// own: this->m_Pos, not this->base_Actor.m_Pos); a secondary base's vtable pointer is
// vtable_<Base>. Virtual bases are embedded as base_<Name>.
// A class with a vtable in classes.csv gets "vtable" at offset 0, a pointer to <Class>_vtbl:
// one function pointer per slot, named after the function in the slot (from vtables.csv and
// the function's name in the program), so virtual calls read (*this->vtable->update)(this).
//@category TTYD

import java.io.BufferedReader;
import java.io.FileReader;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Iterator;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;

import com.google.gson.JsonArray;
import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.*;
import ghidra.program.model.listing.Function;

public class TtydTypes extends GhidraScript {

	private DataTypeManager dtm;
	private JsonObject records;
	private JsonObject enums;
	private final Map<String, DataType> recTypes = new HashMap<>();
	private final Map<String, DataType> enumTypes = new HashMap<>();
	private final Map<String, Structure> vtblTypes = new HashMap<>();
	private FunctionDefinitionDataType anyFn;
	private int placed, failed, flattened;

	@Override
	public void run() throws Exception {
		String[] args = getScriptArgs();
		dtm = currentProgram.getDataTypeManager();
		JsonObject root = JsonParser.parseString(
			new String(Files.readAllBytes(Paths.get(args[0])), StandardCharsets.UTF_8)).getAsJsonObject();
		records = root.getAsJsonObject("records");
		enums = root.getAsJsonObject("enums");
		anyFn = new FunctionDefinitionDataType(new CategoryPath("/_ttyd"), "fn", dtm);
		anyFn.setVarArgs(true);

		// 1. Every record, at its size, so pointers and embedded records resolve.
		for (Map.Entry<String, JsonElement> e : records.entrySet()) {
			monitor.checkCancelled();
			placeholder(e.getKey(), e.getValue().isJsonNull() ? null : e.getValue().getAsJsonObject());
		}
		// Every enum, also those no field uses (parameters do).
		for (String e : enums.keySet()) {
			enumType(e);
		}
		// 2. Their contents.
		int filled = 0;
		for (Map.Entry<String, JsonElement> e : records.entrySet()) {
			monitor.checkCancelled();
			if (e.getValue().isJsonNull()) {
				continue;
			}
			JsonObject r = e.getValue().getAsJsonObject();
			if (r.get("size").getAsInt() < 0) {
				continue;
			}
			try {
				fill(e.getKey(), r);
				filled++;
			}
			catch (Exception ex) {
				println("cannot fill " + e.getKey() + ": " + ex);
			}
		}
		println(String.format("records: %d filled, %d enums; fields %d placed, %d failed, %d flattened",
			filled, enumTypes.size(), placed, failed, flattened));

		// 3. Vtables.
		vtables(args[1], args[2]);

		// 4. Replace other types of the same name (the demangler's, empty class structures).
		replaceDuplicates();
	}

	// --- names ------------------------------------------------------------------------------

	/** Splits a::b<c::d>::e at the top-level "::". */
	static List<String> split(String name) {
		List<String> parts = new ArrayList<>();
		int depth = 0, start = 0;
		for (int i = 0; i < name.length(); i++) {
			char c = name.charAt(i);
			if (c == '<' || c == '(') {
				depth++;
			}
			else if (c == '>' || c == ')') {
				depth--;
			}
			else if (depth == 0 && c == ':' && i + 1 < name.length() && name.charAt(i + 1) == ':') {
				parts.add(name.substring(start, i));
				start = i + 2;
				i++;
			}
		}
		parts.add(name.substring(start));
		return parts;
	}

	static CategoryPath category(List<String> parts) {
		CategoryPath p = CategoryPath.ROOT;
		for (int i = 0; i < parts.size() - 1; i++) {
			p = new CategoryPath(p, parts.get(i));
		}
		return p;
	}

	/** Ghidra writes "a<b,_c>" and "unsigned_int" in names that clang spells with spaces. */
	static String norm(String s) {
		return s.replace(" ", "").replace("_", "");
	}

	// --- records ----------------------------------------------------------------------------

	private void placeholder(String name, JsonObject r) {
		List<String> parts = split(name);
		CategoryPath cat = category(parts);
		String simple = parts.get(parts.size() - 1);
		int size = r == null ? -1 : r.get("size").getAsInt();
		boolean union = r != null && r.has("union") && r.get("union").getAsBoolean();
		DataType existing = dtm.getDataType(cat, simple);
		if (size < 0) {
			recTypes.put(name, existing != null ? existing
					: dtm.addDataType(new StructureDataType(cat, simple, 0, dtm), null));
			return;
		}
		DataType fresh = union ? new UnionDataType(cat, simple, dtm)
				: new StructureDataType(cat, simple, size, dtm);
		DataType db;
		if (union ? existing instanceof Union : existing instanceof Structure) {
			((Composite) existing).replaceWith(fresh);
			db = existing;
		}
		else {
			db = dtm.addDataType(fresh, DataTypeConflictHandler.REPLACE_HANDLER);
		}
		recTypes.put(name, db);
	}

	private DataType type(JsonArray d) {
		String k = d.get(0).getAsString();
		switch (k) {
			case "*": {
				JsonArray inner = d.get(1).getAsJsonArray();
				DataType t = inner.get(0).getAsString().equals("p") &&
					inner.get(1).getAsString().equals("void") ? VoidDataType.dataType : type(inner);
				return new PointerDataType(t == null ? DataType.DEFAULT : t, 8, dtm);
			}
			case "a": {
				int n = d.get(1).getAsInt();
				DataType t = type(d.get(2).getAsJsonArray());
				if (n <= 0 || t == null || t.getLength() <= 0) {
					return null;
				}
				return new ArrayDataType(t, n, t.getLength(), dtm);
			}
			case "r":
				return recTypes.get(d.get(1).getAsString());
			case "e":
				return enumType(d.get(1).getAsString());
			case "f":
				return new PointerDataType(anyFn, 8, dtm);
			case "u": {
				int n = d.get(1).getAsInt();
				return n == 1 ? Undefined1DataType.dataType
						: new ArrayDataType(Undefined1DataType.dataType, n, 1, dtm);
			}
			default:
				return prim(d.get(1).getAsString());
		}
	}

	private static DataType prim(String n) {
		switch (n) {
			case "bool": return BooleanDataType.dataType;
			case "char": return CharDataType.dataType;
			case "schar": return SignedCharDataType.dataType;
			case "uchar": return UnsignedCharDataType.dataType;
			case "short": return ShortDataType.dataType;
			case "ushort": return UnsignedShortDataType.dataType;
			case "int": return IntegerDataType.dataType;
			case "uint": return UnsignedIntegerDataType.dataType;
			case "long": return LongDataType.dataType;
			case "ulong": return UnsignedLongDataType.dataType;
			case "longlong": return LongLongDataType.dataType;
			case "ulonglong": return UnsignedLongLongDataType.dataType;
			case "float": return FloatDataType.dataType;
			case "double": return DoubleDataType.dataType;
			case "longdouble": return LongDoubleDataType.dataType;
			case "wchar_t": return WideCharDataType.dataType;
			case "wchar16": return WideChar16DataType.dataType;
			case "wchar32": return WideChar32DataType.dataType;
			case "int16": return Integer16DataType.dataType;
			case "uint16": return UnsignedInteger16DataType.dataType;
			case "void": return VoidDataType.dataType;
			default: return null;
		}
	}

	private DataType enumType(String name) {
		DataType t = enumTypes.get(name);
		if (t != null) {
			return t;
		}
		JsonObject e = enums.getAsJsonObject(name);
		int size = e == null ? 4 : e.get("size").getAsInt();
		List<String> parts = split(name);
		EnumDataType en = new EnumDataType(category(parts), parts.get(parts.size() - 1), size, dtm);
		if (e != null) {
			Set<String> seen = new HashSet<>();
			for (JsonElement v : e.getAsJsonArray("values")) {
				JsonArray a = v.getAsJsonArray();
				String vn = a.get(0).getAsString();
				if (seen.add(vn)) {
					try {
						en.add(vn, a.get(1).getAsLong());
					}
					catch (Exception ex) {
						// out of range for the size: leave it out
					}
				}
			}
		}
		t = dtm.addDataType(en, DataTypeConflictHandler.REPLACE_HANDLER);
		enumTypes.put(name, t);
		return t;
	}

	private void fill(String name, JsonObject r) {
		List<String> parts = split(name);
		DataType db = recTypes.get(name);
		int size = r.get("size").getAsInt();
		if (r.get("union").getAsBoolean()) {
			UnionDataType u = new UnionDataType(db.getCategoryPath(), db.getName(), dtm);
			for (JsonElement fe : r.getAsJsonArray("fields")) {
				JsonObject f = fe.getAsJsonObject();
				DataType t = type(f.getAsJsonArray("desc"));
				if (t != null && t.getLength() > 0) {
					u.add(t, t.getLength(), f.get("name").getAsString(), null);
				}
			}
			if (db instanceof Union) {
				((Union) db).replaceWith(u);
			}
			return;
		}
		StructureDataType s = new StructureDataType(db.getCategoryPath(), db.getName(), size, dtm);
		members(s, r, 0, "", 0, "vtable");
		((Structure) db).replaceWith(s);
	}

	/** Places r's vtable pointer, bases and fields into s at offset base. */
	private void members(Structure s, JsonObject r, int base, String prefix, int depth, String vtName) {
		if (depth > 32) {
			return;
		}
		if (r.has("vptr")) {
			for (JsonElement v : r.getAsJsonArray("vptr")) {
				put(s, base + v.getAsInt(), new PointerDataType(DataType.DEFAULT, 8, dtm),
					prefix + vtName);
			}
		}
		for (JsonElement be : r.getAsJsonArray("bases")) {
			JsonObject b = be.getAsJsonObject();
			String bn = b.get("name").getAsString();
			JsonElement br = records.get(bn);
			int off = b.has("offset") ? b.get("offset").getAsInt() : -1;
			if (off < 0 || br == null || br.isJsonNull()) {
				continue;
			}
			JsonObject bo = br.getAsJsonObject();
			if (bo.get("size").getAsInt() < 0) {
				continue;
			}
			List<String> bp = split(bn);
			String simple = bp.get(bp.size() - 1).replaceAll("[^A-Za-z0-9_]", "_");
			if (!b.get("virtual").getAsBoolean()) {
				// Flatten: the base's fields read as the class's own, as in the source.
				members(s, bo, base + off, prefix, depth + 1, off == 0 ? vtName : "vtable_" + simple);
			}
			else {
				String fname = prefix + "base_" + simple;
				DataType bt = recTypes.get(bn);
				if (bo.get("fields").getAsJsonArray().size() == 0 && bo.getAsJsonArray("bases").size() == 0 &&
					(!bo.has("vptr") || bo.getAsJsonArray("vptr").size() == 0)) {
					// empty base: nothing to show
				}
				else if (!put(s, base + off, bt, fname)) {
					flattened++;
					members(s, bo, base + off, fname + "_", depth + 1, "vtable");
				}
			}
		}
		List<JsonObject> bits = new ArrayList<>();
		for (JsonElement fe : r.getAsJsonArray("fields")) {
			JsonObject f = fe.getAsJsonObject();
			if (f.has("width")) {
				bits.add(f);
				continue;
			}
			long bit = f.get("bit").getAsLong();
			if (bit < 0) {
				continue;
			}
			String fname = prefix + f.get("name").getAsString();
			JsonArray desc = f.getAsJsonArray("desc");
			DataType t = type(desc);
			int off = base + (int) (bit / 8);
			if (t == null || t.getLength() <= 0) {
				continue;
			}
			if (!put(s, off, t, fname)) {
				// A record whose tail padding holds the next fields: spell out its members.
				if (desc.get(0).getAsString().equals("r")) {
					JsonElement fr = records.get(desc.get(1).getAsString());
					if (fr != null && !fr.isJsonNull()) {
						flattened++;
						members(s, fr.getAsJsonObject(), off, fname + "_", depth + 1, "vtable");
						continue;
					}
				}
				failed++;
			}
		}
		for (JsonObject f : bits) {
			long bit = f.get("bit").getAsLong();
			int width = f.get("width").getAsInt();
			DataType t = type(f.getAsJsonArray("desc"));
			if (t == null || width <= 0) {
				continue;
			}
			if (t instanceof TypeDef) {
				t = ((TypeDef) t).getBaseDataType();
			}
			int unit = Math.max(1, t.getLength());
			int byteOff = (int) (bit / 8 / unit) * unit;
			int bitOff = (int) (bit - byteOff * 8L);
			if (bitOff + width > unit * 8) {
				byteOff = (int) (bit / 8);
				bitOff = (int) (bit % 8);
				unit = (bitOff + width + 7) / 8;
			}
			try {
				s.insertBitFieldAt(base + byteOff, unit, bitOff, t, width,
					prefix + f.get("name").getAsString(), null);
				placed++;
			}
			catch (Exception ex) {
				failed++;
			}
		}
	}

	private boolean put(Structure s, int off, DataType t, String name) {
		if (t == null || off < 0 || off + t.getLength() > s.getLength()) {
			return false;
		}
		DataTypeComponent c = s.getComponentAt(off);
		if (c != null && c.getDataType() != DataType.DEFAULT && c.getOffset() == off &&
			c.getLength() == t.getLength() && name.contains("vtable")) {
			return true; // a vtable pointer of a flattened base, already there
		}
		for (int i = off; i < off + t.getLength(); i++) {
			DataTypeComponent ci = s.getComponentContaining(i);
			if (ci != null && ci.getDataType() != DataType.DEFAULT) {
				return false;
			}
		}
		try {
			s.replaceAtOffset(off, t, t.getLength(), name, null);
			placed++;
			return true;
		}
		catch (Exception ex) {
			return false;
		}
	}

	// --- vtables ----------------------------------------------------------------------------

	private void vtables(String classesCsv, String vtablesCsv) throws Exception {
		// vtable address -> slot -> function address, for the primary (offset-to-top 0) part
		Map<String, Map<Integer, Long>> slots = new HashMap<>();
		List<List<String>> vrows = readCsv(vtablesCsv);
		for (List<String> row : vrows) {
			if (row.size() < 5 || !row.get(2).equals("0") || row.get(4).isEmpty()) {
				continue;
			}
			slots.computeIfAbsent(row.get(0), k -> new LinkedHashMap<>())
					.put(Integer.parseInt(row.get(3)), Long.parseUnsignedLong(row.get(4).substring(2), 16));
		}
		Map<Long, DataType> fnTypes = new HashMap<>();
		int made = 0, given = 0, grown = 0;
		for (List<String> row : readCsv(classesCsv)) {
			monitor.checkCancelled();
			String cls = row.get(0);
			if (row.size() < 6 || row.get(5).isEmpty() || cls.contains("(")) {
				continue;
			}
			String primary = null;
			for (String vt : row.get(5).split("\\|")) {
				String[] p = vt.split("@");
				if (p.length == 2 && p[1].equals("0")) {
					primary = p[0];
				}
			}
			Map<Integer, Long> sl = primary == null ? null : slots.get(primary);
			if (sl == null || sl.isEmpty()) {
				continue;
			}
			List<String> parts = split(cls);
			CategoryPath cat = category(parts);
			String simple = parts.get(parts.size() - 1);
			int n = 0;
			for (int i : sl.keySet()) {
				n = Math.max(n, i + 1);
			}
			StructureDataType vt = new StructureDataType(new CategoryPath(cat, simple), simple + "_vtbl",
				n * 8, dtm);
			Set<String> used = new HashSet<>();
			for (Map.Entry<Integer, Long> e : sl.entrySet()) {
				Address a = toAddr(e.getValue());
				Function f = getFunctionAt(a);
				String fname = "slot" + e.getKey();
				DataType ft = new PointerDataType(anyFn, 8, dtm);
				if (f != null) {
					String nm = f.getName();
					if (nm.startsWith("~")) {
						nm = "dtor";
					}
					nm = nm.replaceAll("[^A-Za-z0-9_]", "_");
					if (!nm.startsWith("FUN_") && !nm.isEmpty()) {
						fname = nm;
					}
					DataType def = fnTypes.get(e.getValue());
					if (def == null) {
						FunctionDefinitionDataType fd = new FunctionDefinitionDataType(f, false);
						fd.setNameAndCategory(new CategoryPath("/_ttyd/vfuncs"),
							fname + "_" + Long.toHexString(e.getValue()));
						def = dtm.addDataType(fd, DataTypeConflictHandler.REPLACE_HANDLER);
						fnTypes.put(e.getValue(), def);
					}
					ft = new PointerDataType(def, 8, dtm);
				}
				String unique = fname;
				for (int k = 2; !used.add(unique); k++) {
					unique = fname + "_" + k;
				}
				vt.replaceAtOffset(e.getKey() * 8, ft, 8, unique, null);
			}
			DataType vdb = dtm.addDataType(vt, DataTypeConflictHandler.REPLACE_HANDLER);
			made++;
			// The class: our record if there is one, else Ghidra's empty class structure.
			DataType c = recTypes.get(cls);
			if (c == null) {
				c = dtm.getDataType(cat, simple);
			}
			if (!(c instanceof Structure)) {
				continue;
			}
			Structure s = (Structure) c;
			if (s.isZeroLength() || s.getLength() == 0) {
				if (recTypes.containsKey(cls)) {
					continue;
				}
				s.growStructure(8);
				grown++;
			}
			DataTypeComponent c0 = s.getComponentAt(0);
			if (s.getLength() >= 8 && c0 != null &&
				(c0.getDataType() == DataType.DEFAULT || "vtable".equals(c0.getFieldName()))) {
				try {
					s.replaceAtOffset(0, new PointerDataType(vdb, 8, dtm), 8, "vtable", null);
					given++;
				}
				catch (Exception ex) {
					// something else at 0
				}
			}
		}
		println(String.format("vtables: %d made, %d classes given one (%d had no layout), %d slot types",
			made, given, grown, fnTypes.size()));
	}

	// --- duplicates -------------------------------------------------------------------------

	private void replaceDuplicates() throws Exception {
		Map<String, DataType> ours = new HashMap<>();
		for (DataType t : recTypes.values()) {
			ours.put(norm(t.getPathName()), t);
		}
		for (DataType t : enumTypes.values()) {
			ours.put(norm(t.getPathName()), t);
		}
		List<DataType[]> todo = new ArrayList<>();
		Iterator<DataType> it = dtm.getAllDataTypes();
		while (it.hasNext()) {
			DataType t = it.next();
			if (!(t instanceof Composite) && !(t instanceof ghidra.program.model.data.Enum)) {
				continue;
			}
			String p = t.getPathName();
			if (p.startsWith("/Demangler/")) {
				p = p.substring("/Demangler".length());
			}
			DataType o = ours.get(norm(p));
			if (o != null && dtm.getID(o) != dtm.getID(t)) {
				todo.add(new DataType[] { t, o });
			}
		}
		int n = 0;
		for (DataType[] pair : todo) {
			try {
				dtm.replaceDataType(pair[0], pair[1], false);
				n++;
			}
			catch (Exception ex) {
				println("cannot replace " + pair[0].getPathName() + ": " + ex.getMessage());
			}
		}
		println("replaced " + n + " demangler/class types by ours");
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
