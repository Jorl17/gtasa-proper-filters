// Decompiles the functions of ProperShaders.asi that refer to the colour filter, the preset folders or the editor's
// list syntax, and their callers.
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.util.*;
public class DumpPs extends GhidraScript {
    public void run() throws Exception {
        String[] wanted = {"ColorFilter", "ColorFilterPS2", "ColorFilterPC", "(presets)", "presets", "Graphics preset",
                           "Presets for %s", "No preset saved for this file yet.", "Proper Shaders preset"};
        Set<String> want = new HashSet<>(Arrays.asList(wanted));
        DecompInterface dec = new DecompInterface(); dec.openProgram(currentProgram);
        Set<Function> first = new LinkedHashSet<>();
        for (Data d : currentProgram.getListing().getDefinedData(true)) {
            if (!d.hasStringValue()) continue;
            String s = String.valueOf(d.getValue());
            if (!want.contains(s)) continue;
            for (Reference r : getReferencesTo(d.getAddress())) {
                Function f = getFunctionContaining(r.getFromAddress());
                if (f != null) { first.add(f); println("STRING \"" + s + "\" used in " + f.getName() + " at " + r.getFromAddress()); }
            }
        }
        for (Function f : first) {
            println("==== FUNCTION " + f.getName() + " at " + f.getEntryPoint());
            DecompileResults r = dec.decompileFunction(f, 180, monitor);
            if (r.decompileCompleted()) println(r.getDecompiledFunction().getC());
        }
    }
}
