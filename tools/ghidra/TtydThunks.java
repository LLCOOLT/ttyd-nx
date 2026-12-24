// Turns the PLT stubs at the end of .text into thunks of the imported functions they jump to.
// main.elf has no section headers for Ghidra (see tools/draft.py), so Ghidra's own PLT
// analyzer does not find them. Each stub is
//     adrp x16, GOT@page ; ldr x17, [x16, GOT@off] ; add x16, x16, GOT@off ; br x17
//@category TTYD

import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.listing.Function;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryAccessException;
import ghidra.program.model.mem.MemoryBlock;
import ghidra.program.model.reloc.Relocation;
import ghidra.program.model.symbol.ExternalLocation;
import ghidra.program.model.symbol.ExternalLocationIterator;
import ghidra.program.model.symbol.SourceType;

public class TtydThunks extends GhidraScript {

	@Override
	public void run() throws Exception {
		Memory mem = currentProgram.getMemory();
		MemoryBlock text = mem.getBlock(currentProgram.getImageBase());
		Function last = getFunctionBefore(text.getEnd());
		Address a = last.getBody().getMaxAddress().add(1);
		a = a.getNewAddress((a.getOffset() + 15) & ~15L);

		int made = 0, unresolved = 0;
		for (; a.add(15).compareTo(text.getEnd()) <= 0; a = a.add(4)) {
			int adrp = mem.getInt(a), ldr = mem.getInt(a.add(4));
			int add = mem.getInt(a.add(8)), br = mem.getInt(a.add(12));
			if ((adrp & 0x9f00001f) != 0x90000010 || (ldr & 0xffc003ff) != 0xf9400211 ||
				(add & 0xffc003ff) != 0x91000210 || br != 0xd61f0220) {
				continue;
			}
			long imm = ((adrp >>> 29) & 3) | (((long) (adrp >>> 5) & 0x7ffff) << 2);
			imm = (imm << 43) >> 43; // sign-extend 21 bits
			long page = (a.getOffset() & ~0xfffL) + (imm << 12);
			Address got = a.getNewAddress(page + ((ldr >>> 10) & 0xfff) * 8L);

			String name = null;
			for (Relocation r : currentProgram.getRelocationTable().getRelocations(got)) {
				if (r.getSymbolName() != null && !r.getSymbolName().isEmpty()) {
					name = r.getSymbolName();
				}
			}
			Function target = null;
			try {
				Address ptr = a.getNewAddress(mem.getLong(got));
				if (mem.contains(ptr)) {
					target = getFunctionAt(ptr);
				}
			}
			catch (MemoryAccessException e) {
				// GOT slot not initialised; fall back to the relocation's symbol
			}
			if (target == null && name != null) {
				ExternalLocationIterator it =
					currentProgram.getExternalManager().getExternalLocations(name);
				// fall through to the first external function with this name
				while (target == null && it.hasNext()) {
					ExternalLocation loc = it.next();
					target = loc.getFunction();
				}
			}

			AddressSet body = new AddressSet(a, a.add(15));
			DisassembleCommand dis = new DisassembleCommand(body, body, true);
			dis.enableCodeAnalysis(false);
			dis.applyTo(currentProgram, monitor);
			Function stub = getFunctionAt(a);
			if (stub == null) {
				stub = currentProgram.getFunctionManager()
						.createFunction(null, a, body, SourceType.DEFAULT);
			}
			if (target != null) {
				stub.setThunkedFunction(target);
				made++;
			}
			else {
				if (name != null) {
					stub.setName(name, SourceType.IMPORTED);
				}
				unresolved++;
			}
			a = a.add(12);
		}
		println("PLT stubs: " + made + " thunks, " + unresolved + " unresolved");
	}
}
