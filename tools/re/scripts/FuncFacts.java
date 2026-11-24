// Writes, for every function of the program that has an exported name, what can be compared between two builds
// of the same source by different compilers: its size, the texts it refers to (its own and its catch blocks':
// function names for the error history, assertions, log messages), and the named functions it calls.
// One line per function: <exported name>\t<size>\t<texts, "|"-separated>\t<calls, "|"-separated>
// Argument: the output file. tools/re/facts.py compares two such files.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.Symbol;
import java.io.PrintWriter;
import java.util.TreeSet;

public class FuncFacts extends GhidraScript {
	private void collect(Function f, TreeSet<String> texts, TreeSet<String> calls) {
		for (Address a : f.getBody().getAddresses(true)) {
			for (Reference r : getReferencesFrom(a)) {
				Data d = getDataAt(r.getToAddress());
				if (d != null && d.hasStringValue()) {
					String s = String.valueOf(d.getValue()).replace('\t', ' ').replace('\n', ' ').replace('\r', ' ').replace('|', '/');
					if (s.length() > 1 && s.length() < 200) {
						texts.add(s);
					}
				}
				if (r.getReferenceType().isCall() || r.getReferenceType().isIndirect() || r.getReferenceType().isData()) {
					// A call: directly, or through an import table entry.
					Function g = getFunctionAt(r.getToAddress());
					Symbol sym = getSymbolAt(r.getToAddress());
					String n = null;
					if (g != null && !g.getName().startsWith("FUN_") && !g.getName().startsWith("Catch") && r.getReferenceType().isCall()) {
						n = g.getName(true);
					}
					else if (sym != null && sym.isExternalEntryPoint() == false && sym.getParentNamespace() != null
							&& sym.getSource() == ghidra.program.model.symbol.SourceType.IMPORTED && r.getReferenceType().isIndirect()) {
						n = sym.getName(true);
					}
					if (n != null && n.length() < 160) {
						calls.add(n.replace('\t', ' ').replace('|', '/'));
					}
				}
			}
		}
	}

	@Override
	public void run() throws Exception {
		PrintWriter out = new PrintWriter(getScriptArgs()[0]);
		FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
		int n = 0;
		while (it.hasNext()) {
			Function f = it.next();
			if (f.getName().startsWith("Catch")) {
				continue;
			}
			// The exported names at the entry (several when the linker folded functions).
			TreeSet<String> names = new TreeSet<>();
			for (Symbol s : currentProgram.getSymbolTable().getSymbols(f.getEntryPoint())) {
				if (s.isExternalEntryPoint() || s.getName().startsWith("?")) {
					names.add(s.getName());
				}
			}
			if (names.isEmpty()) {
				continue;
			}
			TreeSet<String> texts = new TreeSet<>();
			TreeSet<String> calls = new TreeSet<>();
			collect(f, texts, calls);
			long size = f.getBody().getNumAddresses();
			FunctionIterator after = currentProgram.getFunctionManager().getFunctions(f.getBody().getMaxAddress().add(1), true);
			int k = 0;
			while (after.hasNext() && k < 6) {
				Function g = after.next();
				if (!g.getName().startsWith("Catch")) {
					break;
				}
				collect(g, texts, calls);
				k++;
			}
			for (String name : names) {
				out.println(name + "\t" + size + "\t" + String.join("|", texts) + "\t" + String.join("|", calls));
				n++;
			}
		}
		out.close();
		System.out.println("//==== " + n + " functions written");
	}
}
